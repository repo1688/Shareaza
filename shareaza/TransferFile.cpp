#include "StdAfx.h"
#if defined(_WIN32)
#include <winioctl.h>
#endif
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
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	auto it = m_pMap.find( pszFile );
	CTransferFile* pFile = ( it != m_pMap.end() ) ? it->second : NULL;
	if ( pFile )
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
#if defined(_WIN32)
			uint32_t dwError = GetLastError();
			pFile->Release();
			SetLastError( dwError );
#else
			int nError = errno;
			pFile->Release();
			errno = nError;
#endif
			return NULL;
		}

		m_pMap[  pFile->m_sPath ] =  pFile ;

		TRACE( "Transfer Files : Opened \"%s\" [%s]\n", AnsiEncode(pszFile).c_str(), ( bWrite ? "write" : "read" ) );
	}

	return pFile;
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles commit deferred writes

void CTransferFiles::CommitDeferred()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	for ( CTransferFile* pFile : m_pDeferred )
	{
		pFile->DeferredWrite( TRUE );
	}

	m_pDeferred.clear();
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles queue for deferred write

void CTransferFiles::QueueDeferred(CTransferFile* pFile)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	if ( std::find( m_pDeferred.begin(), m_pDeferred.end(), pFile ) == m_pDeferred.end() )
		m_pDeferred.push_back( pFile );
}

//////////////////////////////////////////////////////////////////////
// CTransferFiles remove a single file

void CTransferFiles::Remove(CTransferFile* pFile)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	TRACE( "Transfer Files : Closed \"%s\"\n", AnsiEncode(pFile->m_sPath.c_str()).c_str() );

	m_pMap.erase( pFile->m_sPath );

	if ( auto it = std::find( m_pDeferred.begin(), m_pDeferred.end(), pFile ); it != m_pDeferred.end() )
		m_pDeferred.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CTransferFile construction

CTransferFile::CTransferFile(const wchar_t* pszPath) :
	m_sPath( pszPath )
,	m_hFile( RazaInvalidFile )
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

	if ( m_hFile != RazaInvalidFile )
	{
#if defined(_WIN32)
		CloseHandle( m_hFile );
#else
		::close( m_hFile );
#endif
		m_hFile = RazaInvalidFile;
	}
}

//////////////////////////////////////////////////////////////////////
// CTransferFile reference counts

uint32_t CTransferFile::AddRef()
{
	return (uint32_t)( m_nRefCount.fetch_add( 1, std::memory_order_relaxed ) + 1 );
}

uint32_t CTransferFile::Release()
{
	uint32_t ref_count = (uint32_t)( m_nRefCount.fetch_sub( 1, std::memory_order_acq_rel ) - 1 );
	if ( ref_count )
		return ref_count;

	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );
	TransferFiles.Remove( this );
	delete this;
	return 0;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile handle

RazaFileHandle CTransferFile::GetHandle(BOOL bWrite)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	if ( bWrite && ! m_bWrite ) return RazaInvalidFile;
	if ( m_nDeferred > 0 ) DeferredWrite();

	return m_hFile;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile open

BOOL CTransferFile::Open(BOOL bWrite)
{
	if ( m_hFile != RazaInvalidFile ) return FALSE;

#if defined(_WIN32)
	m_bExists = ( GetFileAttributes( ( std::wstring( RazaLongPathPrefix ) + m_sPath ).c_str() ) != INVALID_FILE_ATTRIBUTES );
	if ( IsFolder() )
	{
		m_bWrite = bWrite;
		return TRUE;
	}
	m_hFile = CreateFile( ( std::wstring( RazaLongPathPrefix ) + m_sPath ).c_str(),
		GENERIC_READ | ( bWrite ? GENERIC_WRITE : 0 ),
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, ( bWrite ? OPEN_ALWAYS : OPEN_EXISTING ), FILE_FLAG_RANDOM_ACCESS, NULL );
	if ( m_hFile != INVALID_HANDLE_VALUE )
	{
		if ( bWrite )
		{
			uint32_t dwOut = 0;
			DeviceIoControl( m_hFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, (LPDWORD)&dwOut, NULL );
		}
		m_bWrite = bWrite;
		return TRUE;
	}
#else
	const std::string sUtf8Path = RazaUtf16ToUtf8( m_sPath.c_str() );
	struct stat st = {};
	m_bExists = ( stat( sUtf8Path.c_str(), &st ) == 0 );
	if ( IsFolder() )
	{
		m_bWrite = bWrite;
		return TRUE;
	}
	const int nFlags = bWrite ? ( O_RDWR | O_CREAT ) : O_RDONLY;
	m_hFile = ::open( sUtf8Path.c_str(), nFlags | O_CLOEXEC, 0644 );
	if ( m_hFile >= 0 )
	{
		m_bWrite = bWrite;
		return TRUE;
	}
#endif

	return FALSE;
}

QWORD CTransferFile::GetSize() const
{
	if ( IsFolder() )
		return 0;

#if defined(_WIN32)
	LARGE_INTEGER nSize;
	if ( m_hFile != INVALID_HANDLE_VALUE && GetFileSizeEx( m_hFile, &nSize ) )
		return nSize.QuadPart;
#else
	struct stat st = {};
	if ( m_hFile >= 0 && fstat( m_hFile, &st ) == 0 )
		return static_cast< QWORD >( st.st_size );
#endif
	return SIZE_UNKNOWN;
}

void CTransferFile::ExtendSize(QWORD nSize)
{
	if ( m_hFile == RazaInvalidFile || nSize <= GetSize() )
		return;

#if defined(_WIN32)
	LARGE_INTEGER nOffset;
	nOffset.QuadPart = nSize;
	SetFilePointerEx( m_hFile, nOffset, NULL, FILE_BEGIN );
	SetEndOfFile( m_hFile );
#else
	// POSIX ftruncate extends the file to the requested 64-bit size directly.
	::ftruncate( m_hFile, static_cast< off_t >( nSize ) );
#endif
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write access management

BOOL CTransferFile::EnsureWrite()
{
	if ( m_hFile == RazaInvalidFile && ! IsFolder() ) return FALSE;
	if ( m_bWrite ) return TRUE;

	if ( m_hFile != RazaInvalidFile )
	{
#if defined(_WIN32)
		CloseHandle( m_hFile );
#else
		::close( m_hFile );
#endif
		m_hFile = RazaInvalidFile;
	}

	if ( Open( TRUE ) )
		return TRUE;

#if defined(_WIN32)
	const uint32_t dwError = GetLastError();
	Open( FALSE );
	SetLastError( dwError );
#else
	const int nError = errno;
	Open( FALSE );
	errno = nError;
#endif

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile read

BOOL CTransferFile::Read(QWORD nOffset, LPVOID pBuffer, QWORD nBuffer, QWORD* pnRead)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	*pnRead = 0;
	if ( m_hFile == RazaInvalidFile ) return IsFolder();
	if ( m_nDeferred > 0 ) DeferredWrite();

#if defined(_WIN32)
	LARGE_INTEGER nPosition;
	nPosition.QuadPart = nOffset;
	SetFilePointerEx( m_hFile, nPosition, NULL, FILE_BEGIN );

	if ( ! ReadFile( m_hFile, pBuffer, (uint32_t)nBuffer, (LPDWORD)pnRead, NULL ) )
		return FALSE;
#else
	const ssize_t nResult = ::pread( m_hFile, pBuffer, static_cast< size_t >( nBuffer ),
		static_cast< off_t >( nOffset ) );
	if ( nResult < 0 )
		return FALSE;
	*pnRead = static_cast< QWORD >( nResult );
#endif

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write (with deferred extension)

#define DEFERRED_THRESHOLD		(20*1024*1024)

BOOL CTransferFile::Write(QWORD nOffset, LPCVOID pBuffer, QWORD nBuffer, QWORD* pnWritten)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	*pnWritten = 0;
	if ( m_hFile == RazaInvalidFile ) return IsFolder();
	if ( ! m_bWrite ) return FALSE;

	if ( nOffset > DEFERRED_THRESHOLD )
	{
#if defined(_WIN32)
		LARGE_INTEGER nCurrentSize = {};
		if ( ! GetFileSizeEx( m_hFile, &nCurrentSize ) ) return FALSE;
		QWORD nSize = static_cast< QWORD >( nCurrentSize.QuadPart );
#else
		struct stat st = {};
		if ( fstat( m_hFile, &st ) != 0 ) return FALSE;
		QWORD nSize = static_cast< QWORD >( st.st_size );
#endif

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

#if defined(_WIN32)
	LARGE_INTEGER nPosition;
	nPosition.QuadPart = nOffset;
	SetFilePointerEx( m_hFile, nPosition, NULL, FILE_BEGIN );

	if ( ! WriteFile( m_hFile, pBuffer, (uint32_t)nBuffer, (LPDWORD)pnWritten, NULL ) )
		return FALSE;
#else
	const ssize_t nResult = ::pwrite( m_hFile, pBuffer, static_cast< size_t >( nBuffer ),
		static_cast< off_t >( nOffset ) );
	if ( nResult < 0 )
		return FALSE;
	*pnWritten = static_cast< QWORD >( nResult );
#endif

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile deferred writes

void CTransferFile::DeferredWrite(BOOL /*bOffline*/)
{
	if ( m_nDeferred == 0 ) return;
	if ( m_hFile == RazaInvalidFile ) return;
	if ( ! m_bWrite ) return;

	DefWrite* pWrite = m_pDeferred;

	for ( int32_t nDeferred = 0 ; nDeferred < m_nDeferred ; nDeferred++, pWrite++ )
	{
#if defined(_WIN32)
		LARGE_INTEGER nPosition;
		nPosition.QuadPart = pWrite->m_nOffset;
		SetFilePointerEx( m_hFile, nPosition, NULL, FILE_BEGIN );

		uint32_t nWritten = 0;
		WriteFile( m_hFile, pWrite->m_pBuffer, pWrite->m_nLength, (LPDWORD)&nWritten, NULL );
#else
		::pwrite( m_hFile, pWrite->m_pBuffer, pWrite->m_nLength,
			static_cast< off_t >( pWrite->m_nOffset ) );
#endif

		delete [] pWrite->m_pBuffer;
	}

	m_nDeferred = 0;
}
