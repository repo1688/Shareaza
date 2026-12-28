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
	,	m_nForcedUpdate	( FALSE )
	,	m_nScanCount	( 0 )
	,	m_nScanCookie	( 1 )
	,	m_nScanTime		( 0 )
	,	m_nSaveCookie	( 0 )
	,	m_nSaveTime		( 0 )
	,	m_nFileSwitch	( 0 )
{
}

CLibrary::~CLibrary()
{
}

//////////////////////////////////////////////////////////////////////
// CLibrary file and folder operations

CLibraryFile* CLibrary::LookupFile(uint32_t nIndex, BOOL bSharedOnly, BOOL bAvailableOnly) const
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
				pFile->m_bNewFile = FALSE;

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
	CRazaSingleLock oLock( &m_pSection );
	if ( ! oLock.Lock( 250 ) )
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
	ASSUME_LOCK( m_pSection );

	if ( pSearch == NULL )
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
	CRazaSingleLock pLock( &m_pSection, TRUE );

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

BOOL CLibrary::Load()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

#ifdef _DEBUG
	int64_t nStart = (int64_t)( uv_hrtime() / 1000ull );
#endif

	BOOL bLoaded = FALSE;
	std::wstring strBase;

	strBase = Settings.General.UserPath + L"\\Data\\Library";

	// Library is stored in two alternating files (Library1.dat / Library2.dat);
	// Library.dat is the legacy single-file location. Both XML and legacy
	// binary files are accepted, newest file first.
	std::wstring astrCandidates[2];
	FILETIME aftCandidates[2] = { { 0, 0 }, { 0, 0 } };
	int32_t nCandidateCount = 0;

	for ( int32_t nSlot = 1 ; nSlot <= 2 ; nSlot++ )
	{
		std::wstring strPath;
		strPath = std::format( L"{}{}.dat",  strBase.c_str(),  nSlot  );

		WIN32_FILE_ATTRIBUTE_DATA oInfo;
		if ( GetFileAttributesEx( strPath.c_str(), GetFileExInfoStandard, &oInfo ) )
		{
			astrCandidates[ nCandidateCount ] = strPath;
			aftCandidates[ nCandidateCount ] = oInfo.ftLastWriteTime;
			nCandidateCount++;
		}
	}

	if ( nCandidateCount == 0 )
	{
		std::wstring strPath = strBase + L".dat";

		WIN32_FILE_ATTRIBUTE_DATA oInfo;
		if ( GetFileAttributesEx( strPath.c_str(), GetFileExInfoStandard, &oInfo ) )
		{
			astrCandidates[0] = strPath;
			aftCandidates[0] = oInfo.ftLastWriteTime;
			nCandidateCount = 1;
		}
	}

	if ( nCandidateCount == 2 && CompareFileTime( &aftCandidates[0], &aftCandidates[1] ) < 0 )
	{
		std::wstring strSwap = astrCandidates[0];
		astrCandidates[0] = astrCandidates[1];
		astrCandidates[1] = strSwap;

		FILETIME ftSwap = aftCandidates[0];
		aftCandidates[0] = aftCandidates[1];
		aftCandidates[1] = ftSwap;
	}

	for ( int32_t nCandidate = 0 ; nCandidate < nCandidateCount && ! bLoaded ; nCandidate++ )
	{
		const std::wstring& strPath = astrCandidates[ nCandidate ];

		if ( PathFileExists( strPath.c_str() ) )
		{
			tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( Conv::Utf8( strPath ).c_str() ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
			if ( pDoc != NULL )
			{
				try
				{
					bLoaded = FromXML( pDoc->RootElement() ) ? TRUE : FALSE;
				}
				catch ( const CRazaException& )
				{
					bLoaded = FALSE;
				}
				delete pDoc;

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

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CLibrary save to disk

BOOL CLibrary::Save()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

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

		if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CRazaFile pXmlFile; if ( ! pXmlFile.Open( strFile.c_str(), CRazaFile::modeWrite | CRazaFile::modeCreate | CRazaFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( const CRazaException& ) { pXmlFile.Abort(); return false; } return true; }() ) )
		{
			wprintf( L"Library save error to: %s\n", strFile.c_str() );
			return FALSE;
		}
	}
	catch ( const CRazaException& )
	{
		wprintf( L"Library save error to: %s\n", strFile.c_str() );
		return FALSE;
	}

	m_nSaveCookie = m_nUpdateCookie;
	wprintf( L"Library successfully saved to: %s\n", strFile.c_str() );
	return TRUE;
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
	if ( pRoot == NULL || _stricmp( pRoot->Name(), "library" ) != 0 )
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
			Sleep( 0 );
			continue;
		}

		ThreadScan();
	}
}

//////////////////////////////////////////////////////////////////////
// CLibrary threaded scan

BOOL CLibrary::ThreadScan()
{
	// Do not start scanning until app is loaded
	if ( ! theApp.m_bLive || theApp.m_bClosing ) return FALSE;

	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 100 ) )
	{
		Wakeup();	// skip default delay
		return FALSE;
	}

	// Scan was requested by Library.Update( true ) call
	BOOL bForcedScan = InterlockedCompareExchange( &m_nForcedUpdate, FALSE, TRUE );

	// If folders not watched then scan them at periodic basis
	// (default is one time per 5 seconds)
	const uint64_t nNow = uv_hrtime();
	BOOL bPeriodicScan = ! Settings.Library.WatchFolders &&
		( nNow < m_nScanTime || nNow - m_nScanTime > (uint64_t)Settings.Library.WatchFoldersTimeout * 1000000000ull );

	BOOL bChanged = LibraryFolders.ThreadScan( bPeriodicScan || bForcedScan );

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
		LibraryFolders.ClearGhosts( FALSE );
		Save();
	}

	return bChanged;
}

BOOL CLibrary::IsBadFile(const wchar_t* pszFilenameOnly, const wchar_t* pszPathOnly, uint32_t dwFileAttributes)
{
	// Ignore error files (probably access denied)
	if ( dwFileAttributes == INVALID_FILE_ATTRIBUTES ) return TRUE;

	// Ignore files or folders begins from dot
	if ( pszFilenameOnly && pszFilenameOnly[ 0 ] == L'.' ) return TRUE;

	// Ignore hidden or system files or folders
	if ( dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM) ) return TRUE;

	// Ignore metadata file or folder
	if ( pszFilenameOnly && (
		_wcsicmp( pszFilenameOnly, L"Metadata" ) == 0 ) ) return TRUE;

	if ( ! ( dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) )
	{
		// Ignore encrypted files
		if ( ( dwFileAttributes & FILE_ATTRIBUTE_ENCRYPTED ) ) return TRUE;

		if ( pszFilenameOnly && (
		// Ignore our thumbnail database
			_wcsicmp( pszFilenameOnly, L"SThumbs.dat" ) == 0 ||
		// Ignore windows thumbnail database
			_wcsicmp( pszFilenameOnly, L"Thumbs.db" ) == 0 ||
		// Ignore video tag-file
			_wcsicmp( pszFilenameOnly, L"dxva_sig.txt" ) == 0 ||
		// Ignore uTorrent part files
			_wcsnicmp( pszFilenameOnly, L"~uTorrentPartFile_", 18 ) == 0 ||
		// Ignore Ares Galaxy partials
			_wcsnicmp( pszFilenameOnly, L"___ARESTRA___", 13 ) == 0 ||
		// Ignore Opera password storage
			_wcsicmp( pszFilenameOnly, L"wand.dat" ) == 0 ||
		// Ignore Thunderbird, Sunbird, and Firefox < v1.5 password storage
			_wcsicmp( pszFilenameOnly, L"signons.txt" ) == 0 ||
		// Ignore Firefox >= v1.5 < v.3.0 password storage
			_wcsicmp( pszFilenameOnly, L"signons2.txt" ) == 0 ||
		// Ignore Firefox >= v.3.0 < v.3.1 password storage
			_wcsicmp( pszFilenameOnly, L"signons3.txt" ) == 0 ||
		// Ignore Firefox >= v.3.1 password storage
			_wcsicmp( pszFilenameOnly, L"signons.sqlite" ) == 0 ||
		// Ignore Firefox key storage
			_wcsicmp( pszFilenameOnly, L"key3.db" ) == 0 ) ) return TRUE;

		if ( pszFilenameOnly )
		{
			if ( const wchar_t* pszExt = wcsrchr( pszFilenameOnly, L'.' ) )
			{
				pszExt++;

				// Ignore private type files
				if ( IsIn( Settings.Library.PrivateTypes, pszExt ) )
					return TRUE;

				if ( pszPathOnly && (
				// Ignore .dat files in Kazaa folder
					StrIStr( pszPathOnly, L"kazaa" ) && _wcsicmp( pszExt, L"dat" ) == 0 ) ) return TRUE;
			}
		}
	}

	if ( pszPathOnly && (
	// Ignore Firefox profile
		StrIStr( pszPathOnly, L"\\mozilla\\firefox\\profiles" ) ||
	// Ignore Windows Mail folder
		StrIStr( pszPathOnly, L"\\microsoft\\windows mail" ) ||
	// Ignore Internet Explorer folder
		StrIStr( pszPathOnly, L"\\Temporary Internet Files" ) ) ) return TRUE;

	return FALSE;
}
