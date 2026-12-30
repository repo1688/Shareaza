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

CFileHash::CFileHash(QWORD nFileSize)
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
	m_pSHA1.Finish();
	m_pMD5.Finish();
	m_pTiger.FinishFile();
	m_pED2K.FinishFile();
}

void CFileHash::CopyTo(CLibraryFile* pFile) const
{
	m_pSHA1.GetHash( &pFile->m_oSHA1[ 0 ] );
	pFile->m_oSHA1.validate();
	m_pMD5.GetHash( &pFile->m_oMD5[ 0 ] );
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
	, m_oSkip		( ::CreateEvent( NULL, TRUE, FALSE, NULL ) )
	, m_oThread( &CLibraryBuilder::ThreadEntry, this )
{
	m_nLastCall = uv_hrtime();
}

CLibraryBuilder::~CLibraryBuilder()
{
	if ( m_oSkip != NULL )
		::CloseHandle( m_oSkip );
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
				BeginThread( "LibraryBuilder", m_bPriority ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_IDLE );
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

			::SetEvent( m_oSkip );
		}

		Sleep( 100 );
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

			::SetEvent( m_oSkip );
		}

		Sleep( 100 );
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

		FILETIME ftCurrentTime;
		GetSystemTimeAsFileTime( &ftCurrentTime );
		fi.nNextAccessTime = MakeQword( ftCurrentTime.dwLowDateTime, ftCurrentTime.dwHighDateTime ) + 50000000ULL;	// + 5 sec

		m_pFiles.push_back( fi );
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder get best file to hash

uint32_t CLibraryBuilder::GetNextFileToHash()
{
	uint32_t nIndex = 0;
	std::wstring sPath;

	FILETIME ftCurrentTime;
	GetSystemTimeAsFileTime( &ftCurrentTime );
	const QWORD nCurrentTime = MakeQword( ftCurrentTime.dwLowDateTime, ftCurrentTime.dwHighDateTime );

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
			WIN32_FILE_ATTRIBUTE_DATA wfad;
			if ( GetFileAttributesEx( sPath.c_str(), GetFileExInfoStandard, &wfad ) )
			{
				int32_t nSlash = sPath.rfind(  RazaPathSep  );
				if ( CLibrary::IsBadFile( ( sPath.substr( std::min( size_t(  nSlash + 1  ), sPath.size() ) ) ).c_str(), ( sPath.substr( 0,  nSlash  ) ).c_str(), wfad.dwFileAttributes ) )
				{
					// Remove bad file
					Remove( nIndex );
					nIndex = 0;
				}
				else
				{
					const QWORD nLastWriteTime = MakeQword( wfad.ftLastWriteTime.dwLowDateTime, wfad.ftLastWriteTime.dwHighDateTime );
					const QWORD nCreationTime = MakeQword( wfad.ftCreationTime.dwLowDateTime, wfad.ftCreationTime.dwHighDateTime );
					if ( ( nLastWriteTime < nCurrentTime && nCurrentTime - nLastWriteTime < 50000000ULL ) ||
						 ( nCreationTime  < nCurrentTime && nCurrentTime - nCreationTime  < 50000000ULL ) )	// 5 seconds
					{
						// Skip too fresh file
						Skip( nIndex );
						nIndex = 0;
					}
				}
			}
			else
			{
				uint32_t err = GetLastError();
				if ( err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND )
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

	SetThreadPriority( m_bPriority ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_IDLE );
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder thread run (threaded)

void CLibraryBuilder::OnRun()
{
	int32_t nAttempts = 0;

	while ( IsThreadEnabled() )
	{
		Sleep( 100 );	// Max 10 files per second

		if ( ! theApp.m_bLive )
		{
			Sleep( 0 );
			continue;
		}

		if ( uint32_t nIndex = GetNextFileToHash() )
		{
#if defined(_WIN32)
			HANDLE hFile = CreateFile( ( std::wstring( RazaLongPathPrefix ) + m_sPath ).c_str(), GENERIC_READ,
				FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
			VerifyFileAccess( hFile, m_sPath.c_str() );
			const bool bOpened = ( hFile != INVALID_HANDLE_VALUE );
#else
			RazaFileHandle hFile = ::open( RazaUtf16ToUtf8( m_sPath.c_str() ).c_str(), O_RDONLY | O_CLOEXEC );
			const bool bOpened = ( hFile >= 0 );
#endif
			if ( bOpened )
			{

				// ToDo: We need MD5 hash of the audio file without tags...
				if ( HashFile( m_sPath.c_str(), hFile ) )
				{
					nAttempts = 0;

					// Done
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

#if defined(_WIN32)
				CloseHandle( hFile );
#else
				::close( hFile );
#endif
			}
			else
			{
#if defined(_WIN32)
				uint32_t err = GetLastError();
				if ( err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND )
#else
				int err = errno;
				if ( err == ENOENT || err == ENOTDIR )
#endif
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
				::ResetEvent( m_oSkip );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilder file hashing (threaded)

#define MAX_HASH_BUFFER_SIZE	1024ul*256ul	// 256 Kb

bool CLibraryBuilder::HashFile(const wchar_t* szPath, RazaFileHandle hFile)
{
#if defined(_WIN32)
	uint32_t nSizeHigh	= 0;
	uint32_t nSizeLow	= GetFileSize( hFile, (LPDWORD)&nSizeHigh );
	QWORD nFileSize	= (QWORD)nSizeLow | ( (QWORD)nSizeHigh << 32 );
#else
	struct stat st = {};
	if ( fstat( hFile, &st ) != 0 ) return false;
	QWORD nFileSize = static_cast< QWORD >( st.st_size );
#endif
	QWORD nFileBase	= 0;

	bool bVirtual = false;

	if ( Settings.Library.VirtualFiles )
		bVirtual = DetectVirtualFile( szPath, hFile, nFileBase, nFileSize );

#if defined(_WIN32)
	nSizeLow	= (uint32_t)( nFileBase & 0xFFFFFFFF );
	nSizeHigh	= (uint32_t)( nFileBase >> 32 );
	SetFilePointer( hFile, nSizeLow, (PLONG)&nSizeHigh, FILE_BEGIN );
#else
	if ( nFileBase > 0 )
		::lseek( hFile, static_cast< off_t >( nFileBase ), SEEK_SET );
#endif

	CFileHash oFileHash( nFileSize );

	// Reset statistics if passed more than 10 seconds
	uint64_t nCurrent = uv_hrtime();
	if ( ( nCurrent - m_nLastCall ) / 1000000ull > 10000 )
	{
		m_nLastCall = nCurrent;
		m_nElapsed = 0;
		m_nReaded = 0;
	}

#if defined(_WIN32)
	void* pBuffer = VirtualAlloc( NULL, MAX_HASH_BUFFER_SIZE, MEM_COMMIT, PAGE_READWRITE );

	if ( theApp.m_bIsVistaOrNewer && ! m_bPriority )
		::SetThreadPriority( GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN );
#else
	void* pBuffer = nullptr;
	if ( ::posix_memalign( &pBuffer, 4096, MAX_HASH_BUFFER_SIZE ) != 0 )
		return false;
#endif

	uint32_t nBlock;
	QWORD nLength = nFileSize;
	while ( nLength )
	{
		nBlock	= (uint32_t)std::min( nLength, (QWORD)MAX_HASH_BUFFER_SIZE );

		{
			// Calculate % done (nResult = 0 -> 100)
			std::lock_guard< decltype(m_pSection) > pLock( m_pSection );
			QWORD nResult = ( ( nFileSize - nLength ) * 100ull ) / nFileSize;
			m_nProgress = static_cast< uint32_t >( nResult );
		}

		if ( ! IsThreadEnabled() || IsSkipped() )
			break;

		// Exit loop on read error
#if defined(_WIN32)
		if( !::ReadFile( hFile, pBuffer, nBlock, (LPDWORD)&nBlock, NULL ) )
			break;
#else
		const ssize_t nRead = ::read( hFile, pBuffer, nBlock );
		if ( nRead <= 0 )
			break;
		nBlock = static_cast< uint32_t >( nRead );
#endif

		nCurrent = uv_hrtime();
		m_nElapsed += (int64_t)( ( nCurrent - m_nLastCall ) / 1000ull );	// mks
		m_nLastCall = nCurrent;
		m_nReaded += nBlock;

		if ( m_nElapsed > 0 && m_nReaded > 0 )
		{
			// Calculation of compensation delay
			QWORD nSpeed = ( m_nReaded * 1000000ull ) / m_nElapsed;	// B/s
			QWORD nMaxSpeed = 1024 * 1024 * (  m_bPriority ?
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
				Sleep( nDelay );
			}

			m_nElapsed = 0;	// mks
			m_nReaded = 0;
		}

		// Exit loop on EOF
		if ( !nBlock )
			break;

		oFileHash.Add( pBuffer, nBlock );

		nLength -= nBlock;
	}

#if defined(_WIN32)
	if ( theApp.m_bIsVistaOrNewer )
		::SetThreadPriority( GetCurrentThread(), THREAD_MODE_BACKGROUND_END );
#endif

	{
		std::lock_guard< decltype(m_pSection) > pLock( m_pSection );
		m_nProgress = 100ul;
	}

#if defined(_WIN32)
	VirtualFree( pBuffer, 0, MEM_RELEASE );
#else
	free( pBuffer );
#endif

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

	pFile->m_bNewFile		= TRUE;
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

bool CLibraryBuilder::DetectVirtualFile(const wchar_t* szPath, HANDLE hFile, QWORD& nOffset, QWORD& nLength)
{
	bool bVirtual = false;

	if ( StrIStr( szPath, L".mp3" ) != NULL )
	{
//		bVirtual |= DetectVirtualLyrics( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualAPEHeader( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualAPEFooter( hFile, nOffset, nLength );
//		bVirtual |= DetectVirtualLAME( hFile, nOffset, nLength );
	}

	return bVirtual;
}

