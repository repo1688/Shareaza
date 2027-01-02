#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "SharedFile.h"
#include "Library.h"
#include "LibraryBuilder.h"
#include "LibraryHistory.h"
#include "HashDatabase.h"
#include "Security.h"
#include "Downloads.h"
#include "Transfers.h"
#include "XML.h"
#include "Schema.h"
#include "SchemaCache.h"

CLibraryBuilder LibraryBuilder;

CFileHash::CFileHash(uint64_t nFileSize)
{
	m_pTiger.BeginFile( Settings.Library.TigerHeight, nFileSize );
	m_pED2K.BeginFile( nFileSize );
}

void CFileHash::Add(const void* pBuffer, uint32_t nBlock)
{
	m_pSHA1.Add( pBuffer, nBlock );
	m_pMD5.Add( pBuffer, nBlock );
	m_pTiger.AddToFile( pBuffer, nBlock );
	m_pED2K.AddToFile( pBuffer, nBlock );
}

void CFileHash::Finish()
{
	m_pSHA1.Finish( m_aSHA1.data() );
	m_pMD5.Finish( m_aMD5.data() );
	m_pTiger.FinishFile();
	m_pED2K.FinishFile();
}

void CFileHash::CopyTo(CLibraryFile* pFile) const
{
	std::memcpy( &pFile->m_oSHA1[ 0 ], m_aSHA1.data(), m_aSHA1.size() );
	pFile->m_oSHA1.validate();
	std::memcpy( &pFile->m_oMD5[ 0 ], m_aMD5.data(), m_aMD5.size() );
	pFile->m_oMD5.validate();
	m_pTiger.GetRoot( &pFile->m_oTiger[ 0 ] );
	pFile->m_oTiger.validate();
	m_pED2K.GetRoot( &pFile->m_oED2K[ 0 ] );
	pFile->m_oED2K.validate();

	LibraryHashDB.StoreTiger( pFile->m_nIndex, const_cast< CTigerTree* >( &m_pTiger ) );
	LibraryHashDB.StoreED2K( pFile->m_nIndex, const_cast< CED2K* >( &m_pED2K ) );
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder construction

CLibraryBuilder::CLibraryBuilder()
	: m_bPriority	( false )
	, m_nReaded		( 0 )
	, m_nElapsed	( 0 )
	, m_nProgress	( 0 )
	, m_oThread( &CLibraryBuilder::ThreadEntry, this )
{
	m_nLastCall = uv_hrtime();
}

CLibraryBuilder::~CLibraryBuilder()
{
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder add and remove

bool CLibraryBuilder::Add(const CLibraryFile* pFile)
{
	const uint32_t nIndex = pFile->m_nIndex;
	const std::wstring sPath = pFile->GetPath();

	if ( pFile->IsReadable() )
	{
		std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

		// Check queue
		if ( FindFileInfo( nIndex ) == m_pFiles.end() )
		{
			// Check current file
			if ( RazaStrICmp( m_sPath.c_str(), sPath.c_str() ) != 0 )
			{
				m_pFiles.push_back( nIndex );
				BeginThread( "LibraryBuilder", m_bPriority ? RazaThreadPriorityBelowNormal : RazaThreadPriorityIdle );
				return true;
			}
		}
	}
	return false;
}

void CLibraryBuilder::Remove(uint32_t nIndex)
{
	if ( nIndex )
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		CFileInfoList::iterator i = FindFileInfo( nIndex );
		if ( i != m_pFiles.end() )
		{
			m_pFiles.erase( i );
		}
	}
}

void CLibraryBuilder::Remove(const CLibraryFile* pFile)
{
	const std::wstring sPath = pFile->GetPath();

	// Remove file from queue
	Remove( pFile->m_nIndex );

	// Remove currently hashing file
	for (;;)
	{
		{
			std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

			if ( m_nProgress == 100 || RazaStrICmp( m_sPath.c_str(), sPath.c_str() ) != 0 || theApp.m_bClosing )
				break;

			m_bSkip.store( true, std::memory_order_release );
		}

		RazaSleep( 100 );
	}
}

void CLibraryBuilder::Remove(const wchar_t* szPath)
{
	uint32_t nIndex = 0;

	{
		std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
		if ( oLibraryLock.try_lock_for( std::chrono::milliseconds(100) ) )
		{
			if ( const CLibraryFile* pFile = LibraryMaps.LookupFileByPath( szPath ) )
			{
				nIndex = pFile->m_nIndex;
			}
		}
	}

	// Remove file from queue
	Remove( nIndex );

	// Remove currently hashing file
	for (;;)
	{
		{
			std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

			if ( m_nProgress == 100 || RazaStrICmp( m_sPath.c_str(), szPath ) != 0 )
				break;

			m_bSkip.store( true, std::memory_order_release );
		}

		RazaSleep( 100 );
	}
}

std::wstring CLibraryBuilder::GetCurrent() const
{
	uint32_t nIndex = 0;

	// Return currently hashing file
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		if ( ! m_sPath.empty()  )
			return m_sPath;
		else if ( m_pFiles.size() )
			nIndex = m_pFiles.front().nIndex;
		else
			return std::wstring();
	}

	// else first file from queue
	{
		std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
		if ( oLibraryLock.try_lock_for( std::chrono::milliseconds(100) ) )
		{
			if ( const CLibraryFile* pFile = LibraryMaps.LookupFile( nIndex ) )
			{
				return pFile->GetPath();
			}
		}
	}

	return std::wstring();
}

size_t CLibraryBuilder::GetRemaining() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	return m_pFiles.size();
}

uint32_t CLibraryBuilder::GetProgress() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	return m_nProgress;
}

void CLibraryBuilder::RequestPriority(const wchar_t* pszPath)
{
	assert( pszPath );

	uint32_t nIndex = 0;

	{
		std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
		if ( oLibraryLock.try_lock_for( std::chrono::milliseconds(100) ) )
		{
			if ( const CLibraryFile* pFile = LibraryMaps.LookupFileByPath( pszPath ) )
			{
				nIndex = pFile->m_nIndex;
			}
		}
	}

	if ( nIndex )
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		CFileInfoList::iterator i = FindFileInfo( nIndex );
		if ( i != m_pFiles.end() )
		{
			m_pFiles.erase( i );

			m_pFiles.push_front( nIndex );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder rotate queue

void CLibraryBuilder::Skip(uint32_t nIndex)
{
	assert( nIndex );

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	CFileInfoList::iterator i = FindFileInfo( nIndex );
	if ( i != m_pFiles.end() )
	{
		CFileInfo fi( *i );

		m_pFiles.erase( i );

		const auto nNow100ns = std::chrono::duration_cast< std::chrono::duration< uint64_t, std::ratio< 1, 10000000 > > >(
			std::chrono::system_clock::now().time_since_epoch() ).count();
		fi.nNextAccessTime = nNow100ns + 50000000ULL;	// + 5 sec

		m_pFiles.push_back( fi );
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder get best file to hash

uint32_t CLibraryBuilder::GetNextFileToHash()
{
	uint32_t nIndex = 0;
	std::wstring sPath;

	const uint64_t nCurrentTime = std::chrono::duration_cast< std::chrono::duration< uint64_t, std::ratio< 1, 10000000 > > >(
		std::chrono::system_clock::now().time_since_epoch() ).count();

	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		if ( m_pFiles.empty() )
		{
			// No files left
			Exit();
		}
		else
		{
			// Get next candidate
			nIndex = m_pFiles.front().nIndex;
			for ( CFileInfoList::iterator i = m_pFiles.begin(); i != m_pFiles.end(); ++i )
			{
				if ( (*i).nNextAccessTime < nCurrentTime )
				{
					nIndex = (*i).nIndex;
					break;
				}
			}
		}
	}

	if ( nIndex )
	{
		std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
		if ( oLibraryLock.try_lock_for( std::chrono::milliseconds(100) ) )
		{
			const CLibraryFile* pFile = LibraryMaps.LookupFile( nIndex );
			if ( pFile )
			{
				sPath = pFile->GetPath();
			}
			oLibraryLock.unlock();

			if ( ! pFile )
			{
				// Unknown file
				Remove( nIndex );
				nIndex = 0;
			}
		}
		else
			// Library locked
			nIndex = 0;

		if ( nIndex )
		{
			uv_fs_t oStat = {};
			const int nStat = uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( sPath.c_str() ).c_str(), nullptr );
			if ( nStat == 0 )
			{
				const size_t nSlash = RazaFindPathSep( sPath );
				if ( CLibrary::IsBadFile( ( sPath.substr( std::min( size_t(  nSlash + 1  ), sPath.size() ) ) ).c_str(), ( sPath.substr( 0,  nSlash  ) ).c_str(), static_cast< uint32_t >( oStat.statbuf.st_mode ) ) )
				{
					// Remove bad file
					Remove( nIndex );
					nIndex = 0;
				}
				else
				{
					const auto nStat100ns = []( const uv_timespec_t& ts ) -> uint64_t {
						return static_cast< uint64_t >( ts.tv_sec ) * 10000000ULL
							+ static_cast< uint64_t >( ts.tv_nsec / 100 );
					};
					const uint64_t nLastWriteTime = nStat100ns( oStat.statbuf.st_mtim );
					const uint64_t nCreationTime = nStat100ns( oStat.statbuf.st_ctim );
					if ( ( nLastWriteTime < nCurrentTime && nCurrentTime - nLastWriteTime < 50000000ULL ) ||
						 ( nCreationTime  < nCurrentTime && nCurrentTime - nCreationTime  < 50000000ULL ) )	// 5 seconds
					{
						// Skip too fresh file
						Skip( nIndex );
						nIndex = 0;
					}
				}
			}
			uv_fs_req_cleanup( &oStat );
			if ( nStat != 0 )
			{
				const int err = -nStat;
				if ( err == ENOENT || err == ENOTDIR )
				{
					// Remove if error is fatal
					Remove( nIndex );
					nIndex = 0;
				}
				else
				{
					// Ignore if error is not fatal (for example access violation)
					Skip( nIndex );
					nIndex = 0;
				}
			}
		}
	}

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	if ( nIndex )
		m_sPath = sPath;
	else
		m_sPath.clear();

	return nIndex;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder thread control

void CLibraryBuilder::StopThread()
{
	Exit();
	Wakeup();
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder priority control

void CLibraryBuilder::BoostPriority(bool bPriority)
{
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	if ( m_bPriority == bPriority )
		return;

	m_bPriority = bPriority;

	SetThreadPriority( m_bPriority ? RazaThreadPriorityBelowNormal : RazaThreadPriorityIdle );
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder thread run (threaded)

void CLibraryBuilder::OnRun()
{
	int32_t nAttempts = 0;

	while ( IsThreadEnabled() )
	{
		RazaSleep( 100 );	// Max 10 files per second

		if ( ! theApp.m_bLive )
		{
			RazaSleep( 0 );
			continue;
		}

		if ( uint32_t nIndex = GetNextFileToHash() )
		{
			uv_file hFile;
			{ uv_fs_t oFs65 = {}; hFile = uv_fs_open( nullptr, &oFs65, RazaUtf16ToUtf8( m_sPath.c_str() ).c_str(), UV_FS_O_RDONLY, 0644, nullptr ); uv_fs_req_cleanup( &oFs65 ); }
			VerifyFileAccess( hFile, m_sPath.c_str() );
			if ( hFile != -1 )
			{
				// ToDo: We need MD5 hash of the audio file without tags...
				if ( HashFile( m_sPath.c_str(), hFile ) )
				{
					nAttempts = 0;
					Remove( nIndex );
				}
				else
				{
					if ( ++nAttempts > 5 || IsSkipped() )
					{
						Remove( nIndex );
						nAttempts = 0;
					}
					else
						Skip( nIndex );
				}

				{ uv_fs_t oFs66 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs66, hFile, nullptr ); uv_fs_req_cleanup( &oFs66 ); } }
			}
			else
			{
				const int nUvErr = -uv_translate_sys_error( errno );
				if ( nUvErr == UV_ENOENT || nUvErr == UV_ENOTDIR )
					// Fatal error
					Remove( nIndex );
				else
				{
					if ( ++nAttempts > 5 || IsSkipped() )
					{
						Remove( nIndex );
						nAttempts = 0;
					}
					else
						Skip( nIndex );
				}
			}

			{
				std::lock_guard< decltype(m_pSection) > pLock( m_pSection );
				m_sPath.clear();
				m_nProgress = 0;
				m_bSkip.store( false, std::memory_order_release );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder file hashing (threaded)

#define MAX_HASH_BUFFER_SIZE	1024ul*256ul	// 256 Kb

bool CLibraryBuilder::HashFile(const wchar_t* szPath, uv_file hFile)
{
	int64_t nSizeRaw;
	{ uv_fs_t oFs67 = {}; const int nRes67 = uv_fs_fstat( nullptr, &oFs67, hFile, nullptr ); nSizeRaw = nRes67 < 0 ? -1 : static_cast< int64_t >( oFs67.statbuf.st_size ); uv_fs_req_cleanup( &oFs67 ); }
	if ( nSizeRaw < 0 ) return false;
	uint64_t nFileSize = static_cast< uint64_t >( nSizeRaw );
	uint64_t nFileBase = 0;

	bool bVirtual = false;
	if ( Settings.Library.VirtualFiles )
		bVirtual = DetectVirtualFile( szPath, hFile, nFileBase, nFileSize );

	CFileHash oFileHash( nFileSize );

	// Reset statistics if passed more than 10 seconds
	uint64_t nCurrent = uv_hrtime();
	if ( ( nCurrent - m_nLastCall ) / 1000000ull > 10000 )
	{
		m_nLastCall = nCurrent;
		m_nElapsed = 0;
		m_nReaded = 0;
	}

	std::vector< uint8_t > pBuffer( MAX_HASH_BUFFER_SIZE );

	uint32_t nBlock;
	uint64_t nLength = nFileSize;
	while ( nLength )
	{
		nBlock = (uint32_t)std::min( nLength, (uint64_t)MAX_HASH_BUFFER_SIZE );

		{
			// Calculate % done (nResult = 0 -> 100)
			std::lock_guard< decltype(m_pSection) > pLock( m_pSection );
			uint64_t nResult = ( ( nFileSize - nLength ) * 100ull ) / nFileSize;
			m_nProgress = static_cast< uint32_t >( nResult );
		}

		if ( ! IsThreadEnabled() || IsSkipped() )
			break;

		// Exit loop on read error
		const int64_t nOffset = static_cast< int64_t >( nFileBase + ( nFileSize - nLength ) );
		int64_t nRead;
		{ uv_fs_t oFs68 = {}; uv_buf_t oBuf68 = uv_buf_init( reinterpret_cast< char* >( pBuffer.data() ), static_cast< unsigned int >( nBlock ) ); nRead = ( (hFile) < 0 || (nBlock) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs68, hFile, &oBuf68, 1, nOffset, nullptr ); uv_fs_req_cleanup( &oFs68 ); }
		if ( nRead <= 0 )
			break;
		nBlock = static_cast< uint32_t >( nRead );
		nCurrent = uv_hrtime();
		m_nElapsed += (int64_t)( ( nCurrent - m_nLastCall ) / 1000ull );	// mks
		m_nLastCall = nCurrent;
		m_nReaded += nBlock;

		if ( m_nElapsed > 0 && m_nReaded > 0 )
		{
			// Calculation of compensation delay
			uint64_t nSpeed = ( m_nReaded * 1000000ull ) / m_nElapsed;	// B/s
			uint64_t nMaxSpeed = 1024 * 1024 * (  m_bPriority ?
				Settings.Library.HighPriorityHashing :
				Settings.Library.LowPriorityHashing );				// B/s
			if ( nMaxSpeed && nSpeed > nMaxSpeed )
			{
				uint32_t nDelay = (uint32_t) ( ( ( ( nSpeed * m_nElapsed ) / nMaxSpeed ) -
					m_nElapsed ) / 1000ull );	// ms
				if ( nDelay > 1000 )
					nDelay = 1000;	// 1 s
				else if ( nDelay < 1 )
					nDelay = 1;		// 1 ms

				// Compensation
				RazaSleep( nDelay );
			}

			m_nElapsed = 0;	// mks
			m_nReaded = 0;
		}

		// Exit loop on EOF
		if ( !nBlock )
			break;

		oFileHash.Add( pBuffer.data(), nBlock );

		nLength -= nBlock;
	}

	{
		std::lock_guard< decltype(m_pSection) > pLock( m_pSection );
		m_nProgress = 100ul;
	}

	if ( nLength )
		return false;

	oFileHash.Finish();

	// Get associated download (if any)
	std::unique_lock< decltype(Transfers.m_pSection) > oTransfersLock( Transfers.m_pSection, std::defer_lock );
	for ( int32_t i = 0; ! oTransfersLock.try_lock_for( std::chrono::milliseconds(100) ); ++i )
	{
		if ( i > 10 || IsSkipped() )
			return false;
	}
	const CDownload* pDownload = Downloads.FindByPath( szPath );
	if ( ! pDownload )
		oTransfersLock.unlock();

	std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
	for ( int32_t i = 0; ! oLibraryLock.try_lock_for( std::chrono::milliseconds(100) ); ++i )
	{
		if ( i > 10 || IsSkipped() )
			return false;
	}

	CLibraryFile* pFile = LibraryMaps.LookupFileByPath( szPath );
	if ( ! pFile )
		return false;

	Library.RemoveFile( pFile );

	pFile->m_bNewFile		= true;
	pFile->m_nVirtualBase	= bVirtual ? nFileBase : 0;
	pFile->m_nVirtualSize	= bVirtual ? nFileSize : 0;

	oFileHash.CopyTo( pFile );

	if ( pDownload )
		pFile->UpdateMetadata( pDownload );

	LibraryMaps.CullDeletedFiles( pFile );
	LibraryHistory.Add( szPath, pDownload );

	Library.AddFile( pFile );

	oLibraryLock.unlock();

	if ( pDownload )
		oTransfersLock.unlock();

	Library.Update();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder virtual file detection (threaded)

bool CLibraryBuilder::DetectVirtualFile(const wchar_t* szPath, uv_file hFile, uint64_t& nOffset, uint64_t& nLength)
{
	bool bVirtual = false;

	if ( StrIStr( szPath, L".mp3" ) != nullptr )
	{
//		bVirtual |= DetectVirtualLyrics( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualAPEHeader( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualAPEFooter( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualLAME( hFile, nOffset, nLength );
	}

	return bVirtual;
}
