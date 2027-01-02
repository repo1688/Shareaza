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

CTransferFile* CTransferFiles::Open(const wchar_t* pszFile, bool bWrite)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	auto it = m_pMap.find( pszFile );
	CTransferFile* pFile = ( it != m_pMap.end() ) ? it->second : nullptr;
	if ( pFile )
	{
		if ( bWrite && ! pFile->EnsureWrite() )
			return nullptr;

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
			return nullptr;
		}

		m_pMap[  pFile->m_sPath ] =  pFile ;

		#ifndef NDEBUG
		fprintf( stderr, "Transfer Files : Opened \"%s\" [%s]\n", AnsiEncode(pszFile).c_str(), ( bWrite ? "write" : "read" ) );
		#else
		;
		#endif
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
		pFile->DeferredWrite( true );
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

	#ifndef NDEBUG
	fprintf( stderr, "Transfer Files : Closed \"%s\"\n", AnsiEncode(pFile->m_sPath.c_str()).c_str() );
	#else
	;
	#endif

	m_pMap.erase( pFile->m_sPath );

	if ( auto it = std::find( m_pDeferred.begin(), m_pDeferred.end(), pFile ); it != m_pDeferred.end() )
		m_pDeferred.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CTransferFile construction

CTransferFile::CTransferFile(const wchar_t* pszPath) :
	m_sPath( pszPath )
,	m_hFile( -1 )
,	m_bExists( false )
,	m_bWrite( false )
,	m_nRefCount( 1 )
,	m_nDeferred( 0 )
{
	std::memset( m_pDeferred, 0,  sizeof( m_pDeferred ) );
}

CTransferFile::~CTransferFile()
{
	assert( m_nRefCount == 0 );

	DeferredWrite();

	if ( m_hFile != -1 )
	{
		{ uv_fs_t oFs110 = {}; if ( (m_hFile) >= 0 ) { uv_fs_close( nullptr, &oFs110, m_hFile, nullptr ); uv_fs_req_cleanup( &oFs110 ); } }
		m_hFile = -1;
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

uv_file CTransferFile::GetHandle(bool bWrite)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	if ( bWrite && ! m_bWrite ) return -1;
	if ( m_nDeferred > 0 ) DeferredWrite();

	return m_hFile;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile open

bool CTransferFile::Open(bool bWrite)
{
	if ( m_hFile != -1 ) return false;

	m_bExists = RazaPathFileExists( m_sPath.c_str() );
	if ( IsFolder() )
	{
		m_bWrite = bWrite;
		return true;
	}

	const int nFlags = bWrite
		? ( UV_FS_O_RDWR | UV_FS_O_CREAT )
		: UV_FS_O_RDONLY;
	{ uv_fs_t oFs111 = {}; m_hFile = uv_fs_open( nullptr, &oFs111, RazaUtf16ToUtf8( m_sPath.c_str() ).c_str(), nFlags, 0644, nullptr ); uv_fs_req_cleanup( &oFs111 ); }
	if ( m_hFile != -1 )
	{
		m_bWrite = bWrite;
		return true;
	}

	return false;
}

uint64_t CTransferFile::GetSize() const
{
	if ( IsFolder() ) return 0;
	int64_t nSize;
	{ uv_fs_t oFs112 = {}; const int nRes112 = uv_fs_fstat( nullptr, &oFs112, m_hFile, nullptr ); nSize = nRes112 < 0 ? -1 : static_cast< int64_t >( oFs112.statbuf.st_size ); uv_fs_req_cleanup( &oFs112 ); }
	return nSize < 0 ? SIZE_UNKNOWN : static_cast< uint64_t >( nSize );
}

void CTransferFile::ExtendSize(uint64_t nSize)
{
	if ( m_hFile == -1 || nSize <= GetSize() )
		return;
	{ uv_fs_t oFs113 = {}; if ( (m_hFile) >= 0 ) { uv_fs_ftruncate( nullptr, &oFs113, m_hFile, static_cast< int64_t >( nSize ), nullptr ); uv_fs_req_cleanup( &oFs113 ); } }
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write access management

bool CTransferFile::EnsureWrite()
{
	if ( m_hFile == -1 && ! IsFolder() ) return false;
	if ( m_bWrite ) return true;

	if ( m_hFile != -1 )
	{
		{ uv_fs_t oFs114 = {}; if ( (m_hFile) >= 0 ) { uv_fs_close( nullptr, &oFs114, m_hFile, nullptr ); uv_fs_req_cleanup( &oFs114 ); } }
		m_hFile = -1;
	}

	if ( Open( true ) )
		return true;

	const int nError = uv_translate_sys_error( errno );
	Open( false );
	errno = -nError;

	return false;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile read

bool CTransferFile::Read(uint64_t nOffset, void * pBuffer, uint64_t nBuffer, uint64_t* pnRead)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	*pnRead = 0;
	if ( m_hFile == -1 ) return IsFolder();
	if ( m_nDeferred > 0 ) DeferredWrite();

	int64_t nResult;
	{ uv_fs_t oFsM11 = {}; uv_buf_t oBufM11 = uv_buf_init( reinterpret_cast< char* >( pBuffer ), static_cast< unsigned int >( nBuffer ) ); nResult = ( m_hFile < 0 || nBuffer == 0 ) ? -1 : uv_fs_read( nullptr, &oFsM11, m_hFile, &oBufM11, 1, static_cast< int64_t >( nOffset ), nullptr ); uv_fs_req_cleanup( &oFsM11 ); }
	if ( nResult < 0 ) return false;
	*pnRead = static_cast< uint64_t >( nResult );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile write (with deferred extension)

#define DEFERRED_THRESHOLD		(20*1024*1024)

bool CTransferFile::Write(uint64_t nOffset, const void * pBuffer, uint64_t nBuffer, uint64_t* pnWritten)
{
	std::unique_lock< decltype(TransferFiles.m_pSection) > pLock( TransferFiles.m_pSection );

	*pnWritten = 0;
	if ( m_hFile == -1 ) return IsFolder();
	if ( ! m_bWrite ) return false;

	if ( nOffset > DEFERRED_THRESHOLD )
	{
		int64_t nCurrent;
		{ uv_fs_t oFs115 = {}; const int nRes115 = uv_fs_fstat( nullptr, &oFs115, m_hFile, nullptr ); nCurrent = nRes115 < 0 ? -1 : static_cast< int64_t >( oFs115.statbuf.st_size ); uv_fs_req_cleanup( &oFs115 ); }
		if ( nCurrent < 0 ) return false;
		const uint64_t nSize = static_cast< uint64_t >( nCurrent );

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

			return true;
		}
	}

	int64_t nResult;
	{ uv_fs_t oFsM12 = {}; uv_buf_t oBufM12 = uv_buf_init( const_cast< char* >( static_cast< const char* >( pBuffer ) ), static_cast< unsigned int >( nBuffer ) ); nResult = ( m_hFile < 0 || nBuffer == 0 ) ? -1 : uv_fs_write( nullptr, &oFsM12, m_hFile, &oBufM12, 1, static_cast< int64_t >( nOffset ), nullptr ); uv_fs_req_cleanup( &oFsM12 ); }
	if ( nResult < 0 ) return false;
	*pnWritten = static_cast< uint64_t >( nResult );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CTransferFile deferred writes

void CTransferFile::DeferredWrite(bool /*bOffline*/)
{
	if ( m_nDeferred == 0 ) return;
	if ( m_hFile == -1 ) return;
	if ( ! m_bWrite ) return;

	DefWrite* pWrite = m_pDeferred;

	for ( int32_t nDeferred = 0 ; nDeferred < m_nDeferred ; nDeferred++, pWrite++ )
	{
		{ uv_fs_t oFsM13 = {}; uv_buf_t oBufM13 = uv_buf_init( reinterpret_cast< char* >( pWrite->m_pBuffer ), static_cast< unsigned int >( pWrite->m_nLength ) ); if ( m_hFile >= 0 && pWrite->m_nLength ) uv_fs_write( nullptr, &oFsM13, m_hFile, &oBufM13, 1, static_cast< int64_t >( pWrite->m_nOffset ), nullptr ); uv_fs_req_cleanup( &oFsM13 ); }
		delete [] pWrite->m_pBuffer;
	}

	m_nDeferred = 0;
}
