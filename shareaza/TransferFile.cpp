#include "StdAfx.h"
#include "Shareaza.h"
#include "TransferFile.h"
#include "Download.h"
#include "Downloads.h"
#include "Transfers.h"

CTransferFiles TransferFiles;


//////////////////////////////////////////////////////////////////////
// CTransferFiles construction

CTransferFiles::CTransferFiles()
{
}

CTransferFiles::~CTransferFiles()
{
	assert( m_pMap.empty() );
	assert( m_pDeferred.empty() );
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles open a file

CTransferFile* CTransferFiles::Open(const wchar_t* pszFile, BOOL bWrite)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	CTransferFile* pFile = NULL;
	if ( m_pMap.Lookup( pszFile, pFile ) )
	{
		if ( bWrite && ! pFile->EnsureWrite() )
			return NULL;

		pFile->AddRef();
	}
	else
	{
		pFile = new CTransferFile( pszFile );
		if ( ! pFile->Open( bWrite ) )
		{
			uint32_t dwError = GetLastError();
			pFile->Release();
			SetLastError( dwError );
			return NULL;
		}

		m_pMap[  pFile->m_sPath ] =  pFile ;

		TRACE( "Transfer Files : Opened \"%s\" [%s]\n", (const char*)CT2A( pszFile ), ( bWrite ? "write" : "read" ) );
	}

	return pFile;
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles commit deferred writes

void CTransferFiles::CommitDeferred()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	for ( POSITION pos = m_pDeferred.GetHeadPosition() ; pos ; )
	{
		CTransferFile* pFile = m_pDeferred.GetNext( pos );
		pFile->DeferredWrite( TRUE );
	}

	m_pDeferred.clear();
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles queue for deferred write

void CTransferFiles::QueueDeferred(CTransferFile* pFile)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	if ( std::find( m_pDeferred.begin(), m_pDeferred.end(), pFile ) == m_pDeferred.end() )
		m_pDeferred.push_back( pFile );
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles remove a single file

void CTransferFiles::Remove(CTransferFile* pFile)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	TRACE( "Transfer Files : Closed \"%s\"\n", (const char*)CT2A( pFile->m_sPath.c_str() ) );

	m_pMap.RemoveKey( pFile->m_sPath );

	if ( auto it = std::find( m_pDeferred.begin(), m_pDeferred.end(), pFile ); it != m_pDeferred.end() )
		m_pDeferred.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CTransferFile construction

CTransferFile::CTransferFile(const wchar_t* pszPath) :
	m_sPath( pszPath )
,	m_hFile( INVALID_HANDLE_VALUE )
,	m_bExists( FALSE )
,	m_bWrite( FALSE )
,	m_nRefCount( 1 )
,	m_nDeferred( 0 )
{
	ZeroMemory( m_pDeferred, sizeof( m_pDeferred ) );
}

CTransferFile::~CTransferFile()
{
	assert( m_nRefCount == 0 );

	DeferredWrite();

	if ( m_hFile != INVALID_HANDLE_VALUE )
	{
		CloseHandle( m_hFile );
		m_hFile = INVALID_HANDLE_VALUE;
	}
}

//////////////////////////////////////////////////////////////////////
// CTransferFile reference counts

ULONG CTransferFile::AddRef()
{
	return (ULONG)InterlockedIncrement( &m_nRefCount );
}

ULONG CTransferFile::Release()
{
	ULONG ref_count = (ULONG)InterlockedDecrement( &m_nRefCount );
	if ( ref_count )
		return ref_count;

	CRazaSingleLock pLock( &TransferFiles.m_pSection, TRUE );
	TransferFiles.Remove( this );
	delete this;
	return 0;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile handle

HANDLE CTransferFile::GetHandle(BOOL bWrite)
{
	CRazaSingleLock pLock( &TransferFiles.m_pSection, TRUE );

	if ( bWrite && ! m_bWrite ) return INVALID_HANDLE_VALUE;
	if ( m_nDeferred > 0 ) DeferredWrite();

	return m_hFile;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile open

BOOL CTransferFile::Open(BOOL bWrite)
{
	if ( m_hFile != INVALID_HANDLE_VALUE ) return FALSE;

	m_bExists = ( GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + m_sPath ).c_str() ) != INVALID_FILE_ATTRIBUTES );
	if ( IsFolder() )
	{
		m_bWrite = bWrite;
		return TRUE;
	}
	m_hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + m_sPath ).c_str(),
		GENERIC_READ | ( bWrite ? GENERIC_WRITE : 0 ),
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, ( bWrite ? OPEN_ALWAYS : OPEN_EXISTING ), FILE_FLAG_RANDOM_ACCESS, NULL );
	if ( m_hFile != INVALID_HANDLE_VALUE )
	{

		if ( bWrite )
		{
			uint32_t dwOut = 0;
			if ( ! DeviceIoControl( m_hFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, (LPDWORD)&dwOut, NULL ) )
			{
				uint32_t nError = GetLastError();
				wprintf( L"Unable to set sparse file: \"%s\", Win32 error %x.\n", m_sPath.c_str(), nError );
			}
		}
		m_bWrite = bWrite;
		return TRUE;
	}

	return FALSE;
}

QWORD CTransferFile::GetSize() const
{
	if ( IsFolder() )
		return 0;

	LARGE_INTEGER nSize;
	if ( m_hFile != INVALID_HANDLE_VALUE && GetFileSizeEx( m_hFile, &nSize ) )
		return nSize.QuadPart;
	else
		return SIZE_UNKNOWN;
}

void CTransferFile::ExtendSize(QWORD nSize)
{
	if ( m_hFile != INVALID_HANDLE_VALUE && nSize > GetSize() )
	{
		uint32_t nOffsetLow	= (uint32_t)( nSize & 0x00000000FFFFFFFF );
		uint32_t nOffsetHigh	= (uint32_t)( ( nSize & 0xFFFFFFFF00000000 ) >> 32 );
		SetFilePointer( m_hFile, nOffsetLow, (PLONG)&nOffsetHigh, FILE_BEGIN );
		SetEndOfFile( m_hFile );
	}
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write access management

BOOL CTransferFile::EnsureWrite()
{
	if ( m_hFile == INVALID_HANDLE_VALUE && ! IsFolder() ) return FALSE;
	if ( m_bWrite ) return TRUE;

	if ( m_hFile != INVALID_HANDLE_VALUE )
	{
		CloseHandle( m_hFile );
		m_hFile = INVALID_HANDLE_VALUE;
	}

	if ( Open( TRUE ) )
		return TRUE;

	const uint32_t dwError = GetLastError();
	Open( FALSE );
	SetLastError( dwError );

	return FALSE;
}

BOOL CTransferFile::CloseWrite()
{
	if ( m_hFile == INVALID_HANDLE_VALUE && ! IsFolder() ) return FALSE;
	if ( ! m_bWrite ) return TRUE;

	DeferredWrite();

	if ( m_hFile != INVALID_HANDLE_VALUE )
	{
		CloseHandle( m_hFile );
		m_hFile = INVALID_HANDLE_VALUE;
	}

	return Open( FALSE );
}

//////////////////////////////////////////////////////////////////////
// CTransferFile read

BOOL CTransferFile::Read(QWORD nOffset, LPVOID pBuffer, QWORD nBuffer, QWORD* pnRead)
{
	CRazaSingleLock pLock( &TransferFiles.m_pSection, TRUE );

	*pnRead = 0;
	if ( m_hFile == INVALID_HANDLE_VALUE ) return IsFolder();
	if ( m_nDeferred > 0 ) DeferredWrite();

	uint32_t nOffsetLow	= (uint32_t)( nOffset & 0x00000000FFFFFFFF );
	uint32_t nOffsetHigh	= (uint32_t)( ( nOffset & 0xFFFFFFFF00000000 ) >> 32 );
	SetFilePointer( m_hFile, nOffsetLow, (PLONG)&nOffsetHigh, FILE_BEGIN );

	if ( ! ReadFile( m_hFile, pBuffer, (uint32_t)nBuffer, (LPDWORD)pnRead, NULL ) )
	{
		wprintf( L"Can't read from file \"%s\". %s\n", m_sPath.c_str(), GetErrorString().c_str() );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write (with deferred extension)

#define DEFERRED_THRESHOLD		(20*1024*1024)

BOOL CTransferFile::Write(QWORD nOffset, LPCVOID pBuffer, QWORD nBuffer, QWORD* pnWritten)
{
	CRazaSingleLock pLock( &TransferFiles.m_pSection, TRUE );

	*pnWritten = 0;
	if ( m_hFile == INVALID_HANDLE_VALUE ) return IsFolder();
	if ( ! m_bWrite ) return FALSE;

	if ( nOffset > DEFERRED_THRESHOLD )
	{
		uint32_t nSizeHigh = 0;
		QWORD nSize = (QWORD)GetFileSize( m_hFile, (LPDWORD)&nSizeHigh );
		nSize |= ( (QWORD)nSizeHigh << 32 );

		if ( nOffset > nSize && nOffset - nSize > DEFERRED_THRESHOLD )
		{
			TransferFiles.QueueDeferred( this );

			if ( m_nDeferred >= DEFERRED_MAX ) DeferredWrite();

			DefWrite* pWrite = &m_pDeferred[ m_nDeferred++ ];

			pWrite->m_nOffset	= nOffset;
			pWrite->m_nLength	= (uint32_t)nBuffer;
			pWrite->m_pBuffer	= new uint8_t[ (uint32_t)nBuffer ];
			CopyMemory( pWrite->m_pBuffer, pBuffer, (uint32_t)nBuffer );
			*pnWritten = nBuffer;

			return TRUE;
		}
	}

	uint32_t nOffsetLow	= (uint32_t)( nOffset & 0x00000000FFFFFFFF );
	uint32_t nOffsetHigh	= (uint32_t)( ( nOffset & 0xFFFFFFFF00000000 ) >> 32 );
	SetFilePointer( m_hFile, nOffsetLow, (PLONG)&nOffsetHigh, FILE_BEGIN );

	if ( ! WriteFile( m_hFile, pBuffer, (uint32_t)nBuffer, (LPDWORD)pnWritten, NULL ) )
	{
		wprintf( L"Can't write to file \"%s\". %s\n", m_sPath.c_str(), GetErrorString().c_str() );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile deferred writes

void CTransferFile::DeferredWrite(BOOL /*bOffline*/)
{
	if ( m_nDeferred == 0 ) return;
	if ( m_hFile == INVALID_HANDLE_VALUE ) return;
	if ( ! m_bWrite ) return;

	DefWrite* pWrite = m_pDeferred;

	for ( int32_t nDeferred = 0 ; nDeferred < m_nDeferred ; nDeferred++, pWrite++ )
	{
		uint32_t nOffsetLow	= (uint32_t)( pWrite->m_nOffset & 0x00000000FFFFFFFF );
		uint32_t nOffsetHigh	= (uint32_t)( ( pWrite->m_nOffset & 0xFFFFFFFF00000000 ) >> 32 );
		SetFilePointer( m_hFile, nOffsetLow, (PLONG)&nOffsetHigh, FILE_BEGIN );

		uint32_t nWritten = 0;
		WriteFile( m_hFile, pWrite->m_pBuffer, pWrite->m_nLength, (LPDWORD)&nWritten, NULL );

		delete [] pWrite->m_pBuffer;
	}

	m_nDeferred = 0;
}
