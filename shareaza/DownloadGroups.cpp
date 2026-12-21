#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DownloadGroup.h"
#include "DownloadGroups.h"
#include "Downloads.h"
#include "Download.h"
#include "Schema.h"
#include "Transfers.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CDownloadGroups DownloadGroups;


//////////////////////////////////////////////////////////////////////
// CDownloadGroups construction

CDownloadGroups::CDownloadGroups() :
	m_pSuper		( NULL ),
	m_nBaseCookie	( 1 ),
	m_nSaveCookie	( 0 ),
	m_nGroupCookie	( 0 )
{
}

CDownloadGroups::~CDownloadGroups()
{
	Clear();
}

void CDownloadGroups::GetFolders(StringIList& oFolders) const
{
	CQuickLock pLock( m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		const CDownloadGroup* pGroup = GetNext( pos );

		if ( ! pGroup->m_sFolder.empty() && std::find( oFolders.begin(), oFolders.end(), pGroup->m_sFolder ) == oFolders.end() )
			oFolders.push_back( pGroup->m_sFolder );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups supergroup

CDownloadGroup* CDownloadGroups::GetSuperGroup()
{
	CQuickLock pLock( m_pSection );

	std::wstring strCaption;
	LoadString( strCaption, IDS_GENERAL_ALL );

	if ( m_pSuper != NULL )
	{
		if ( m_pSuper->m_sName != strCaption )
			m_pSuper->m_sName = strCaption;
		return m_pSuper;
	}

	return m_pSuper = Add( strCaption.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups add group

CDownloadGroup* CDownloadGroups::Add(const wchar_t* pszName, BOOL bTemporary, BOOL bUseExisting)
{
	CQuickLock pLock( m_pSection );

	if ( bUseExisting )
	{
		for ( POSITION pos = m_pList.GetHeadPosition(); pos; )
		{
			CDownloadGroup* pGroup = m_pList.GetNext( pos );
			if ( ! _wcsicmp( pGroup->m_sName.c_str(), pszName ) )
			{
				return pGroup;
			}
		}
	}

	CDownloadGroup* pGroup = new CDownloadGroup( pszName, bTemporary );
	m_pList.push_back( pGroup );

	m_nBaseCookie ++;
	m_nGroupCookie ++;

	return pGroup;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups remove group

void CDownloadGroups::Remove(CDownloadGroup* pGroup)
{
	CQuickLock pLock( m_pSection );

	if ( std::find( m_pList.begin(), m_pList.end(), pGroup ) != m_pList.end() )
	{
		if ( pGroup == m_pSuper ) return;
		m_pList.remove( pGroup );
		delete pGroup;

		m_nBaseCookie ++;
		m_nGroupCookie ++;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups link a download to the appropriate groups

void CDownloadGroups::Link(CDownload* pDownload)
{
	ASSUME_LOCK( Transfers.m_pSection );
	CQuickLock pLock( m_pSection );

	GetSuperGroup()->Add( pDownload );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownloadGroup* pGroup = GetNext( pos );
		pGroup->Link( pDownload );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups unlink a download from all groups

void CDownloadGroups::Unlink(CDownload* pDownload, BOOL bAndSuper)
{
	ASSUME_LOCK( Transfers.m_pSection );
	CQuickLock pLock( m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownloadGroup* pGroup = GetNext( pos );
		if ( bAndSuper || pGroup != m_pSuper ) pGroup->Remove( pDownload );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups default

void CDownloadGroups::CreateDefault()
{
	CQuickLock pLock( m_pSection );

	CDownloadGroup* pGroup	= GetSuperGroup();

	pGroup = Add( L"Audio" );
	pGroup->SetSchema( CSchema::uriAudio );
	pGroup->SetDefaultFilters();

	pGroup = Add( L"Video" );
	pGroup->SetSchema( CSchema::uriVideo );
	pGroup->SetDefaultFilters();

	pGroup = Add( L"Image" );
	pGroup->SetSchema( CSchema::uriImage );
	pGroup->SetDefaultFilters();

	pGroup = Add( L"BitTorrent" );
	pGroup->SetSchema( CSchema::uriBitTorrent );
	pGroup->SetDefaultFilters();
	pGroup->SetFolder( Settings.Downloads.TorrentPath.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups completed path

std::wstring CDownloadGroups::GetCompletedPath(CDownload* pDownload) const
{
	CQuickLock pLock( m_pSection );

	// Per-download target folder (AddDownload destdir / magnet API)
	if ( pDownload != NULL && ! pDownload->m_sTargetFolder.empty() )
		return pDownload->m_sTargetFolder;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		const CDownloadGroup* pGroup = GetNext( pos );

		if ( pGroup != m_pSuper && pGroup->Contains( pDownload ) )
		{
			if ( ! pGroup->m_sFolder.empty() )
				return pGroup->m_sFolder;
		}
	}

	return Settings.Downloads.CompletePath;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups clear

void CDownloadGroups::Clear()
{
	CQuickLock pLock( m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
		delete GetNext( pos );
	m_pList.clear();

	m_pSuper = NULL;
	m_nBaseCookie ++;
	m_nGroupCookie ++;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups load and save

BOOL CDownloadGroups::Load()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\DownloadGroups.dat";

	if ( PathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( Conv::Utf8( strFile ).c_str() ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			bool bOk = false;
			try
			{
				CQuickLock pTransfersLock( Transfers.m_pSection );
				CQuickLock pLock( m_pSection );

				bOk = FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			// Ignore parse errors (malformed data)
		}
			delete pDoc;

			if ( ! bOk )
				wprintf( L"Failed to load download groups: %s\n", strFile.c_str() );
		}
	}

	m_nSaveCookie = m_nBaseCookie;

	return TRUE;
}

BOOL CDownloadGroups::Save(BOOL bForce)
{
	if ( ! bForce && m_nBaseCookie == m_nSaveCookie )
		return FALSE;

	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\DownloadGroups.tmp";
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\DownloadGroups.dat";

	try
	{
		CQuickLock pTransfersLock( Transfers.m_pSection );
		CQuickLock pLock( m_pSection );

		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "downloadGroups" );
		oDoc.InsertEndChild( pRoot );
		ToXML( pRoot );

		if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CRazaFile pXmlFile; if ( ! pXmlFile.Open( strTemp.c_str(), CRazaFile::modeWrite | CRazaFile::modeCreate | CRazaFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( const CRazaException& ) { pXmlFile.Abort(); return false; } return true; }() ) )
		{
			DeleteFile( strTemp.c_str() );
			wprintf( L"Failed to save download groups: %s\n", strTemp.c_str() );
			return FALSE;
		}

		m_nSaveCookie = m_nBaseCookie;
	}
	catch ( const CRazaException& )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save download groups: %s\n", strTemp.c_str() );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp.c_str(), strFile.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save download groups: %s\n", strFile.c_str() );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups XML serialization

void CDownloadGroups::ToXML(tinyxml2::XMLElement* pNode)
{
	// Downloads order (newest first)
	if ( Downloads.GetCount() > 0 )
	{
		tinyxml2::XMLElement* pDownloads = (pNode)->InsertNewChildElement( "downloads" );
		for ( POSITION pos = Downloads.GetIterator() ; pos ; )
		{
			CDownload* pDownload = Downloads.GetNext( pos );
			((pDownloads)->InsertNewChildElement( "download" ))->SetAttribute( "serial", (uint32_t)pDownload->m_nSerID );
		}
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownloadGroup* pGroup = GetNext( pos );
		tinyxml2::XMLElement* pElem = (pNode)->InsertNewChildElement( "group" );
		if ( pGroup == m_pSuper )
			(pElem)->SetAttribute( "super", true );
		pGroup->ToXML( pElem );
	}
}

bool CDownloadGroups::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || _stricmp( pNode->Name(), "downloadGroups" ) != 0 )
		return false;

	for ( const tinyxml2::XMLElement* pDownloads = pNode->FirstChildElement( "downloads" ) ; pDownloads ; pDownloads = pDownloads->NextSiblingElement( "downloads" ) )
	{
		for ( const tinyxml2::XMLElement* pDownload = pDownloads->FirstChildElement( "download" ) ; pDownload ; pDownload = pDownload->NextSiblingElement( "download" ) )
		{
			const uint32_t nDownload = (uint32_t)(uint32_t)(pDownload)->UnsignedAttribute( "serial" );
			if ( CDownload* pFound = Downloads.FindBySID( nDownload ) )
				Downloads.Reorder( pFound, NULL );
		}
	}

	Clear();

	for ( const tinyxml2::XMLElement* pGroup = pNode->FirstChildElement( "group" ) ; pGroup ; pGroup = pGroup->NextSiblingElement( "group" ) )
	{
		CDownloadGroup* pNew = Add();

		if ( (pGroup)->BoolAttribute( "super", false ) )
			m_pSuper = pNew;

		pNew->FromXML( pGroup );
	}

	GetSuperGroup();

	for ( POSITION pos = Downloads.GetIterator() ; pos ; )
	{
		m_pSuper->Add( Downloads.GetNext( pos ) );
	}

	return true;
}

void CDownloadGroups::CleanTemporary()
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posCurrent = pos;
		CDownloadGroup* pGroup = GetNext( pos );
		if ( pGroup->IsTemporary() )
		{
			assert( pGroup != m_pSuper );

			m_pList.RemoveAt( posCurrent );
			delete pGroup;

			m_nBaseCookie ++;
			m_nGroupCookie ++;

			pos = GetIterator();
		}
	}
}
