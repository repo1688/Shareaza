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
			const int nError = uv_translate_sys_error( errno );
			pFile->Release();
			errno = -nError;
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
	std::memset( m_pDeferred, 0,  sizeof( m_pDeferred ) );
}

CTransferFile::~CTransferFile()
{
	assert( m_nRefCount == 0 );

	DeferredWrite();

	if ( m_hFile != RazaInvalidFile )
	{
		RazaCloseFile( m_hFile );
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

	m_bExists = RazaPathFileExists( m_sPath.c_str() );
	if ( IsFolder() )
	{
		m_bWrite = bWrite;
		return TRUE;
	}

	const int nFlags = bWrite
		? ( UV_FS_O_RDWR | UV_FS_O_CREAT )
		: UV_FS_O_RDONLY;
	m_hFile = RazaOpenFile( m_sPath.c_str(), nFlags, 0644 );
	if ( m_hFile != RazaInvalidFile )
	{
		m_bWrite = bWrite;
		return TRUE;
	}

	return FALSE;
}

QWORD CTransferFile::GetSize() const
{
	if ( IsFolder() ) return 0;
	const int64_t nSize = RazaGetFileSizeHandle( m_hFile );
	return nSize < 0 ? SIZE_UNKNOWN : static_cast< QWORD >( nSize );
}

void CTransferFile::ExtendSize(QWORD nSize)
{
	if ( m_hFile == RazaInvalidFile || nSize <= GetSize() )
		return;
	RazaTruncateFile( m_hFile, static_cast< int64_t >( nSize ) );
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write access management

BOOL CTransferFile::EnsureWrite()
{
	if ( m_hFile == RazaInvalidFile && ! IsFolder() ) return FALSE;
	if ( m_bWrite ) return TRUE;

	if ( m_hFile != RazaInvalidFile )
	{
		RazaCloseFile( m_hFile );
		m_hFile = RazaInvalidFile;
	}

	if ( Open( TRUE ) )
		return TRUE;

	const int nError = uv_translate_sys_error( errno );
	Open( FALSE );
	errno = -nError;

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

	const int64_t nResult = RazaReadFile( m_hFile, pBuffer,
		static_cast< size_t >( nBuffer ), static_cast< int64_t >( nOffset ) );
	if ( nResult < 0 ) return FALSE;
	*pnRead = static_cast< QWORD >( nResult );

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
		const int64_t nCurrent = RazaGetFileSizeHandle( m_hFile );
		if ( nCurrent < 0 ) return FALSE;
		const QWORD nSize = static_cast< QWORD >( nCurrent );

		if ( nOffset > nSize && nOffset - nSize > DEFERRED_THRESHOLD )
		{
			TransferFiles.QueueDeferred( this );

			if ( m_nDeferred >= DEFERRED_MAX ) DeferredWrite();

			DefWrite* pWrite = &m_pDeferred[ m_nDeferred++ ];

			pWrite->m_nOffset	= nOffset;
			pWrite->m_nLength	= (uint32_t)nBuffer;
			pWrite->m_pBuffer	= new uint8_t[ (uint32_t)nBuffer ];
			std::memcpy( pWrite->m_pBuffer, pBuffer, (uint32_t)nBuffer );
			*pnWritten = nBuffer;

			return TRUE;
		}
	}

	const int64_t nResult = RazaWriteFile( m_hFile, pBuffer,
		static_cast< size_t >( nBuffer ), static_cast< int64_t >( nOffset ) );
	if ( nResult < 0 ) return FALSE;
	*pnWritten = static_cast< QWORD >( nResult );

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
		RazaWriteFile( m_hFile, pWrite->m_pBuffer, pWrite->m_nLength,
			static_cast< int64_t >( pWrite->m_nOffset ) );
		delete [] pWrite->m_pBuffer;
	}

	m_nDeferred = 0;
}
