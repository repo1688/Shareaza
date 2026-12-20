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
		if ( ! pHit->m_sURL.IsEmpty() )
		{
			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByHash( pHit ) )
			{
				pFile->AddAlternateSources( pHit->m_sURL );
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
	int64_t nStart = GetMicroCount();
#endif

	BOOL bLoaded = FALSE;
	CString strBase;

	strBase = Settings.General.UserPath + _T("\\Data\\Library");

	// Library is stored in two alternating files (Library1.dat / Library2.dat);
	// Library.dat is the legacy single-file location. Both XML and legacy
	// binary files are accepted, newest file first.
	CString astrCandidates[2];
	FILETIME aftCandidates[2] = { { 0, 0 }, { 0, 0 } };
	int32_t nCandidateCount = 0;

	for ( int32_t nSlot = 1 ; nSlot <= 2 ; nSlot++ )
	{
		CString strPath;
		strPath.Format( _T("%s%i.dat"), (LPCTSTR)strBase, nSlot );

		WIN32_FILE_ATTRIBUTE_DATA oInfo;
		if ( GetFileAttributesEx( strPath, GetFileExInfoStandard, &oInfo ) )
		{
			astrCandidates[ nCandidateCount ] = strPath;
			aftCandidates[ nCandidateCount ] = oInfo.ftLastWriteTime;
			nCandidateCount++;
		}
	}

	if ( nCandidateCount == 0 )
	{
		CString strPath = strBase + _T(".dat");

		WIN32_FILE_ATTRIBUTE_DATA oInfo;
		if ( GetFileAttributesEx( strPath, GetFileExInfoStandard, &oInfo ) )
		{
			astrCandidates[0] = strPath;
			aftCandidates[0] = oInfo.ftLastWriteTime;
			nCandidateCount = 1;
		}
	}

	if ( nCandidateCount == 2 && CompareFileTime( &aftCandidates[0], &aftCandidates[1] ) < 0 )
	{
		CString strSwap = astrCandidates[0];
		astrCandidates[0] = astrCandidates[1];
		astrCandidates[1] = strSwap;

		FILETIME ftSwap = aftCandidates[0];
		aftCandidates[0] = aftCandidates[1];
		aftCandidates[1] = ftSwap;
	}

	for ( int32_t nCandidate = 0 ; nCandidate < nCandidateCount && ! bLoaded ; nCandidate++ )
	{
		const CString& strPath = astrCandidates[ nCandidate ];

		if ( PathFileExists( strPath ) )
		{
			tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( CStringA( CString( strPath ) ) ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
			if ( pDoc != NULL )
			{
				try
				{
					bLoaded = FromXML( pDoc->RootElement() ) ? TRUE : FALSE;
				}
				catch ( CRazaException* pException )
				{
					pException->Delete();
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
		CreateDirectory( Settings.Downloads.CompletePath );
		LibraryFolders.AddFolder( Settings.Downloads.CompletePath );

		CreateDirectory( Settings.Downloads.TorrentPath );
		LibraryFolders.AddFolder( Settings.Downloads.TorrentPath );
	}

	LibraryFolders.Maintain();

	LibraryHashDB.Create();
	LibraryBuilder.BoostPriority( Settings.Library.HighPriorityHash );



	Update();

	m_nSaveCookie = m_nUpdateCookie;
	m_nSaveTime = GetTickCount();

	BeginThread( "Library" );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CLibrary save to disk

BOOL CLibrary::Save()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	CString strFile;
	strFile.Format( _T("%s\\Data\\Library%i.dat"),
		(LPCTSTR)Settings.General.UserPath, m_nFileSwitch + 1 );

	m_nFileSwitch = ( m_nFileSwitch == 0 ) ? 1 : 0;
	m_nSaveTime = GetTickCount();

	try
	{
		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "library" );
		oDoc.InsertEndChild( pRoot );
		ToXML( pRoot );

		if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CFile pXmlFile; if ( ! pXmlFile.Open( strFile, CFile::modeWrite | CFile::modeCreate | CFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( CRazaException* pException ) { pXmlFile.Abort(); pException->Delete(); return false; } return true; }() ) )
		{
			theApp.Message( MSG_ERROR, _T("Library save error to: %s"), (LPCTSTR)strFile );
			return FALSE;
		}
	}
	catch ( CRazaException* pException )
	{
		pException->Delete();
		theApp.Message( MSG_ERROR, _T("Library save error to: %s"), (LPCTSTR)strFile );
		return FALSE;
	}

	m_nSaveCookie = m_nUpdateCookie;
	theApp.Message( MSG_DEBUG, _T("Library successfully saved to: %s"), (LPCTSTR)strFile );
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CLibrary XML serialization

void CLibrary::ToXML(tinyxml2::XMLElement* pRoot)
{
	{ std::string strVal = Conv::Utf8( _T("shareaza-library") ); if ( !strVal.empty() ) (pRoot)->SetAttribute( "format", strVal.c_str() ); };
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
	const uint32_t nNow = GetTickCount();
	BOOL bPeriodicScan = ! Settings.Library.WatchFolders &&
		( nNow < m_nScanTime || nNow - m_nScanTime > Settings.Library.WatchFoldersTimeout * 1000 );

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
	if ( m_nUpdateCookie != m_nSaveCookie && ( nNow < m_nSaveTime || nNow - m_nSaveTime > 30000 ) )
	{
		LibraryFolders.ClearGhosts( FALSE );
		Save();
	}

	return bChanged;
}

BOOL CLibrary::IsBadFile(LPCTSTR pszFilenameOnly, LPCTSTR pszPathOnly, uint32_t dwFileAttributes)
{
	// Ignore error files (probably access denied)
	if ( dwFileAttributes == INVALID_FILE_ATTRIBUTES ) return TRUE;

	// Ignore files or folders begins from dot
	if ( pszFilenameOnly && pszFilenameOnly[ 0 ] == _T('.') ) return TRUE;

	// Ignore hidden or system files or folders
	if ( dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM) ) return TRUE;

	// Ignore metadata file or folder
	if ( pszFilenameOnly && (
		_tcsicmp( pszFilenameOnly, _T("Metadata") ) == 0 ) ) return TRUE;

	if ( ! ( dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) )
	{
		// Ignore encrypted files
		if ( ( dwFileAttributes & FILE_ATTRIBUTE_ENCRYPTED ) ) return TRUE;

		if ( pszFilenameOnly && (
		// Ignore our thumbnail database
			_tcsicmp( pszFilenameOnly, _T("SThumbs.dat") ) == 0 ||
		// Ignore windows thumbnail database
			_tcsicmp( pszFilenameOnly, _T("Thumbs.db") ) == 0 ||
		// Ignore video tag-file
			_tcsicmp( pszFilenameOnly, _T("dxva_sig.txt") ) == 0 ||
		// Ignore uTorrent part files
			_tcsnicmp( pszFilenameOnly, _T("~uTorrentPartFile_"), 18 ) == 0 ||
		// Ignore Ares Galaxy partials
			_tcsnicmp( pszFilenameOnly, _T("___ARESTRA___"), 13 ) == 0 ||
		// Ignore Opera password storage
			_tcsicmp( pszFilenameOnly, _T("wand.dat") ) == 0 ||
		// Ignore Thunderbird, Sunbird, and Firefox < v1.5 password storage
			_tcsicmp( pszFilenameOnly, _T("signons.txt") ) == 0 ||
		// Ignore Firefox >= v1.5 < v.3.0 password storage
			_tcsicmp( pszFilenameOnly, _T("signons2.txt") ) == 0 ||
		// Ignore Firefox >= v.3.0 < v.3.1 password storage
			_tcsicmp( pszFilenameOnly, _T("signons3.txt") ) == 0 ||
		// Ignore Firefox >= v.3.1 password storage
			_tcsicmp( pszFilenameOnly, _T("signons.sqlite") ) == 0 ||
		// Ignore Firefox key storage
			_tcsicmp( pszFilenameOnly, _T("key3.db") ) == 0 ) ) return TRUE;

		if ( pszFilenameOnly )
		{
			if ( LPCTSTR pszExt = _tcsrchr( pszFilenameOnly, _T('.') ) )
			{
				pszExt++;

				// Ignore private type files
				if ( IsIn( Settings.Library.PrivateTypes, pszExt ) )
					return TRUE;

				if ( pszPathOnly && (
				// Ignore .dat files in Kazaa folder
					_tcsistr( pszPathOnly, _T("kazaa") ) && _tcsicmp( pszExt, _T("dat") ) == 0 ) ) return TRUE;
			}
		}
	}

	if ( pszPathOnly && (
	// Ignore Firefox profile
		_tcsistr( pszPathOnly, _T("\\mozilla\\firefox\\profiles") ) ||
	// Ignore Windows Mail folder
		_tcsistr( pszPathOnly, _T("\\microsoft\\windows mail") ) ||
	// Ignore Internet Explorer folder
		_tcsistr( pszPathOnly, _T("\\Temporary Internet Files") ) ) ) return TRUE;

	return FALSE;
}
