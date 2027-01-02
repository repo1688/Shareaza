#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Library.h"
#include "LibraryMaps.h"
#include "LibraryFolders.h"
#include "LibraryDictionary.h"
#include "LibraryBuilder.h"
#include "LibraryHistory.h"
#include "HashDatabase.h"
#include "SharedFolder.h"
#include "SharedFile.h"

#include "QueryHit.h"
#include "QuerySearch.h"

#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"
#include "Schema.h"
#include "SchemaCache.h"

CLibrary Library;

//////////////////////////////////////////////////////////////////////
// CLibrary construction

CLibrary::CLibrary()
	:	m_nUpdateCookie	( 0 )
	,	m_nForcedUpdate	( false )
	,	m_nScanCount	( 0 )
	,	m_nScanCookie	( 1 )
	,	m_nScanTime		( 0 )
	,	m_nSaveCookie	( 0 )
	,	m_nSaveTime		( 0 )
	,	m_nFileSwitch	( 0 )
	,	m_oThread( &CLibrary::ThreadEntry, this )
{
}

CLibrary::~CLibrary()
{
}

//////////////////////////////////////////////////////////////////////
// CLibrary file and folder operations

CLibraryFile* CLibrary::LookupFile(uint32_t nIndex, bool bSharedOnly, bool bAvailableOnly) const
{
	return LibraryMaps.LookupFile( nIndex, bSharedOnly, bAvailableOnly );
}

void CLibrary::AddFile(CLibraryFile* pFile)
{
	LibraryMaps.OnFileAdd( pFile );

	if ( pFile->HasHash() )
	{
		LibraryDictionary.AddFile( pFile );
	}

	if ( pFile->IsAvailable() )
	{
		if ( pFile->IsHashed() )
		{
			LibraryHistory.Submit( pFile );

			if ( pFile->IsNewFile() ) // the new file was hashed
			{
				pFile->m_bNewFile = false;

				// TODO: May be some security and anti-virus checks?
			}
		}
		else
		{
			// Hash files added at runtime (downloads, etc.). During startup
			// (before theApp.m_bLive) only hash if -hash/-starthash was given,
			// so a plain launch does not begin hashing automatically.
			if ( theApp.m_bLive || theApp.m_bHashing )
				LibraryBuilder.Add( pFile ); // hash the file and add it again
		}
	}
}

void CLibrary::RemoveFile(CLibraryFile* pFile)
{
	LibraryMaps.OnFileRemove( pFile );

	LibraryBuilder.Remove( pFile );

	if ( pFile->m_nIndex )
	{
		LibraryDictionary.RemoveFile( pFile );
	}
}

bool CLibrary::OnQueryHits(const CQueryHit* pHits)
{
	std::unique_lock< decltype(m_pSection) > oLock( m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	for ( const CQueryHit* pHit = pHits ; pHit; pHit = pHit->m_pNext )
	{
		if ( ! pHit->m_sURL.empty() )
		{
			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByHash( pHit ) )
			{
				pFile->AddAlternateSources( pHit->m_sURL.c_str() );
			}
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibrary search

CFileList* CLibrary::Search(const CQuerySearch* pSearch, int32_t nMaximum, bool bLocal, bool bAvailableOnly)
{
	if ( pSearch == nullptr )
	{
		// Host browsing
		assert( ! bLocal );
		return LibraryMaps.Browse( nMaximum );
	}
	else if ( pSearch->m_bWhatsNew )
	{
		// "Whats New" search
		assert( ! bLocal );
		return LibraryMaps.WhatsNew( pSearch, nMaximum );
	}
	else
	{
		// Hash or exactly filename+size search
		if ( CFileList* pHits = LibraryMaps.LookupFilesByHash( pSearch, ! bLocal, bAvailableOnly, nMaximum ) )
		{
			return pHits;
		}

		// Regular keywords search
		return LibraryDictionary.Search( pSearch, nMaximum, bLocal, bAvailableOnly );
	}
}

//////////////////////////////////////////////////////////////////////
// CLibrary clear

void CLibrary::Clear()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	LibraryHistory.Clear();
	LibraryDictionary.Clear();
	LibraryFolders.Clear();
	LibraryMaps.Clear();
}

void CLibrary::StopThread()
{
	Exit();
	Wakeup();
}

//////////////////////////////////////////////////////////////////////
// CLibrary load from disk

bool CLibrary::Load()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

#ifdef _DEBUG
	int64_t nStart = (int64_t)( uv_hrtime() / 1000ull );
#endif

	bool bLoaded = false;
	std::wstring strBase;

	strBase = Settings.General.UserPath + L"\\Data\\Library";

	// Library is stored in two alternating files (Library1.dat / Library2.dat);
	// Library.dat is the legacy single-file location. Both XML and legacy
	// binary files are accepted, newest file first.
	std::wstring astrCandidates[2];
	std::chrono::system_clock::time_point aftCandidates[2] = {};
	int32_t nCandidateCount = 0;

	for ( int32_t nSlot = 1 ; nSlot <= 2 ; nSlot++ )
	{
		std::wstring strPath;
		strPath = std::format( L"{}{}.dat",  strBase.c_str(),  nSlot  );

		uv_fs_t oStat = {};
		if ( uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( strPath.c_str() ).c_str(), nullptr ) == 0 )
		{
			astrCandidates[ nCandidateCount ] = strPath;
			aftCandidates[ nCandidateCount ] = std::chrono::system_clock::from_time_t(
				static_cast< std::time_t >( oStat.statbuf.st_mtim.tv_sec ) )
				+ std::chrono::duration_cast< std::chrono::system_clock::duration >(
				std::chrono::nanoseconds( oStat.statbuf.st_mtim.tv_nsec ) );
			nCandidateCount++;
		}
		uv_fs_req_cleanup( &oStat );
	}

	if ( nCandidateCount == 0 )
	{
		std::wstring strPath = strBase + L".dat";

		uv_fs_t oStat = {};
		if ( uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( strPath.c_str() ).c_str(), nullptr ) == 0 )
		{
			astrCandidates[0] = strPath;
			aftCandidates[0] = std::chrono::system_clock::from_time_t(
				static_cast< std::time_t >( oStat.statbuf.st_mtim.tv_sec ) )
				+ std::chrono::duration_cast< std::chrono::system_clock::duration >(
				std::chrono::nanoseconds( oStat.statbuf.st_mtim.tv_nsec ) );
			nCandidateCount = 1;
		}
		uv_fs_req_cleanup( &oStat );
	}

	if ( nCandidateCount == 2 && aftCandidates[0] < aftCandidates[1] )
	{
		std::wstring strSwap = astrCandidates[0];
		astrCandidates[0] = astrCandidates[1];
		astrCandidates[1] = strSwap;

		std::chrono::system_clock::time_point ftSwap = aftCandidates[0];
		aftCandidates[0] = aftCandidates[1];
		aftCandidates[1] = ftSwap;
	}

	for ( int32_t nCandidate = 0 ; nCandidate < nCandidateCount && ! bLoaded ; nCandidate++ )
	{
		const std::wstring& strPath = astrCandidates[ nCandidate ];

		if ( RazaPathFileExists( strPath.c_str() ) )
		{
			tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strPath );
			if ( pDoc != nullptr )
			{
				try
				{
					bLoaded = FromXML( pDoc->RootElement() ) ? true : false;
				}
				catch ( const CRazaException& )
				{
					bLoaded = false;
				}
				delete pDoc;
		pDoc = nullptr;

				if ( ! bLoaded )
					Clear();
			}
		}
	}

	if ( nCandidateCount == 0 )
	{
		CreateDirectory( Settings.Downloads.CompletePath.c_str() );
		LibraryFolders.AddFolder( Settings.Downloads.CompletePath.c_str() );

		CreateDirectory( Settings.Downloads.TorrentPath.c_str() );
		LibraryFolders.AddFolder( Settings.Downloads.TorrentPath.c_str() );
	}

	LibraryFolders.Maintain();

	LibraryHashDB.Create();
	LibraryBuilder.BoostPriority( Settings.Library.HighPriorityHash );

	Update();

	m_nSaveCookie = m_nUpdateCookie;
	m_nSaveTime = uv_hrtime();

	BeginThread( "Library" );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibrary save to disk

bool CLibrary::Save()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	std::wstring strFile;
	strFile = std::format( L"{}\\Data\\Library{}.dat", 
		Settings.General.UserPath.c_str(),  m_nFileSwitch + 1  );

	m_nFileSwitch = ( m_nFileSwitch == 0 ) ? 1 : 0;
	m_nSaveTime = uv_hrtime();

	try
	{
		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "library" );
		oDoc.InsertEndChild( pRoot );
		ToXML( pRoot );

		if ( ! SaveXMLDocument( oDoc, strFile ) )
		{
			return false;
		}
	}
	catch ( const CRazaException& )
	{
		return false;
	}

	m_nSaveCookie = m_nUpdateCookie;
	wprintf( L"Library successfully saved to: %s\n", strFile.c_str() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibrary XML serialization

void CLibrary::ToXML(tinyxml2::XMLElement* pRoot)
{
	{ std::string strVal = Conv::Utf8( L"shareaza-library" ); if ( !strVal.empty() ) (pRoot)->SetAttribute( "format", strVal.c_str() ); };
	(pRoot)->SetAttribute( "nextIndex", (uint32_t)LibraryMaps.m_nNextIndex );

	tinyxml2::XMLElement* pFolders = (pRoot)->InsertNewChildElement( "folders" );
	LibraryFolders.ToXML( pFolders );

	tinyxml2::XMLElement* pHistory = (pRoot)->InsertNewChildElement( "history" );
	LibraryHistory.ToXML( pHistory );

	LibraryMaps.ToXML( pRoot );
}

bool CLibrary::FromXML(const tinyxml2::XMLElement* pRoot)
{
	if ( pRoot == nullptr || RazaStrICmp( pRoot->Name(), "library" ) != 0 )
		return false;

	LibraryMaps.m_nNextIndex = (uint32_t)(pRoot)->UnsignedAttribute( "nextIndex" );

	if ( const tinyxml2::XMLElement* pFolders = pRoot->FirstChildElement( "folders" ) )
		LibraryFolders.FromXML( pFolders );

	if ( const tinyxml2::XMLElement* pHistory = pRoot->FirstChildElement( "history" ) )
		LibraryHistory.FromXML( pHistory );

	LibraryMaps.FromXML( pRoot );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibrary thread run

void CLibrary::OnRun()
{
	while ( IsThreadEnabled() )
	{
		Doze( 1000 );

		if ( ! theApp.m_bLive )
		{
			RazaSleep( 0 );
			continue;
		}

		ThreadScan();
	}
}

//////////////////////////////////////////////////////////////////////
// CLibrary threaded scan

bool CLibrary::ThreadScan()
{
	// Do not start scanning until app is loaded
	if ( ! theApp.m_bLive || theApp.m_bClosing ) return false;

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(100) ) )
	{
		Wakeup();	// skip default delay
		return false;
	}

	// Scan was requested by Library.Update( true ) call
	bool bForcedScan = m_nForcedUpdate.exchange( false, std::memory_order_acq_rel );

	// If folders not watched then scan them at periodic basis
	// (default is one time per 5 seconds)
	const uint64_t nNow = uv_hrtime();
	bool bPeriodicScan = ! Settings.Library.WatchFolders &&
		( nNow < m_nScanTime || nNow - m_nScanTime > (uint64_t)Settings.Library.WatchFoldersTimeout * 1000000000ull );

	bool bChanged = LibraryFolders.ThreadScan( bPeriodicScan || bForcedScan );

	if ( bPeriodicScan || bForcedScan || bChanged )
	{
		m_nScanTime =  nNow;

		// Mark library as changed
		if ( bChanged )
			Update();
	}

	m_nScanCount++;

	// Save library changes but not frequently
	// (one time per 30 seconds)
	if ( m_nUpdateCookie != m_nSaveCookie && ( nNow < m_nSaveTime || nNow - m_nSaveTime > 30000ull * 1000000ull ) )
	{
		LibraryFolders.ClearGhosts( false );
		Save();
	}

	return bChanged;
}

bool CLibrary::IsBadFile(const wchar_t* pszFilenameOnly, const wchar_t* pszPathOnly, uint32_t nStatMode)
{
	// Ignore error files (probably access denied)
	if ( nStatMode == 0 ) return true;

	// Ignore files or folders begins from dot
	if ( pszFilenameOnly && pszFilenameOnly[ 0 ] == L'.' ) return true;

	// Ignore metadata file or folder
	if ( pszFilenameOnly && (
		RazaStrICmp( pszFilenameOnly, L"Metadata" ) == 0 ) ) return true;

	if ( ( nStatMode & 0x4000 ) == 0 )
	{
		if ( pszFilenameOnly && (
		// Ignore our thumbnail database
			RazaStrICmp( pszFilenameOnly, L"SThumbs.dat" ) == 0 ||
		// Ignore windows thumbnail database
			RazaStrICmp( pszFilenameOnly, L"Thumbs.db" ) == 0 ||
		// Ignore video tag-file
			RazaStrICmp( pszFilenameOnly, L"dxva_sig.txt" ) == 0 ||
		// Ignore uTorrent part files
			RazaStrNICmp( pszFilenameOnly, L"~uTorrentPartFile_", 18 ) == 0 ||
		// Ignore Ares Galaxy partials
			RazaStrNICmp( pszFilenameOnly, L"___ARESTRA___", 13 ) == 0 ||
		// Ignore Opera password storage
			RazaStrICmp( pszFilenameOnly, L"wand.dat" ) == 0 ||
		// Ignore Thunderbird, Sunbird, and Firefox < v1.5 password storage
			RazaStrICmp( pszFilenameOnly, L"signons.txt" ) == 0 ||
		// Ignore Firefox >= v1.5 < v.3.0 password storage
			RazaStrICmp( pszFilenameOnly, L"signons2.txt" ) == 0 ||
		// Ignore Firefox >= v.3.0 < v.3.1 password storage
			RazaStrICmp( pszFilenameOnly, L"signons3.txt" ) == 0 ||
		// Ignore Firefox >= v.3.1 password storage
			RazaStrICmp( pszFilenameOnly, L"signons.sqlite" ) == 0 ||
		// Ignore Firefox key storage
			RazaStrICmp( pszFilenameOnly, L"key3.db" ) == 0 ) ) return true;

		if ( pszFilenameOnly )
		{
			if ( const wchar_t* pszExt = wcsrchr( pszFilenameOnly, L'.' ) )
			{
				pszExt++;

				// Ignore private type files
				if ( IsIn( Settings.Library.PrivateTypes, pszExt ) )
					return true;

				if ( pszPathOnly && (
				// Ignore .dat files in Kazaa folder
					StrIStr( pszPathOnly, L"kazaa" ) && RazaStrICmp( pszExt, L"dat" ) == 0 ) ) return true;
			}
		}
	}

	if ( pszPathOnly && (
	// Ignore Firefox profile
		StrIStr( pszPathOnly, L"\\mozilla\\firefox\\profiles" ) ||
	// Ignore Windows Mail folder
		StrIStr( pszPathOnly, L"\\microsoft\\windows mail" ) ||
	// Ignore Internet Explorer folder
		StrIStr( pszPathOnly, L"\\Temporary Internet Files" ) ) ) return true;

	return false;
}
