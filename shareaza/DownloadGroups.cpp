#include "StdAfx.h"
#include "XML.h"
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
	m_pSuper		( nullptr ),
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
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	for ( CDownloadGroup* pGroup : m_pList )
	{

		if ( ! pGroup->m_sFolder.empty() && std::find( oFolders.begin(), oFolders.end(), pGroup->m_sFolder ) == oFolders.end() )
			oFolders.push_back( pGroup->m_sFolder );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups supergroup

CDownloadGroup* CDownloadGroups::GetSuperGroup()
{
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	std::wstring strCaption;
	strCaption = L"All";

	if ( m_pSuper != nullptr )
	{
		if ( m_pSuper->m_sName != strCaption )
			m_pSuper->m_sName = strCaption;
		return m_pSuper;
	}

	return m_pSuper = Add( strCaption.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups add group

CDownloadGroup* CDownloadGroups::Add(const wchar_t* pszName, bool bTemporary, bool bUseExisting)
{
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	if ( bUseExisting )
	{
		for ( CDownloadGroup* pGroup : m_pList )
		{
			if ( ! RazaStrICmp( pGroup->m_sName.c_str(), pszName ) )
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
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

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
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	GetSuperGroup()->Add( pDownload );

	for ( CDownloadGroup* pGroup : m_pList )
	{
		pGroup->Link( pDownload );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups unlink a download from all groups

void CDownloadGroups::Unlink(CDownload* pDownload, bool bAndSuper)
{
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	for ( CDownloadGroup* pGroup : m_pList )
	{
		if ( bAndSuper || pGroup != m_pSuper ) pGroup->Remove( pDownload );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups default

void CDownloadGroups::CreateDefault()
{
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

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
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	// Per-download target folder (AddDownload destdir / magnet API)
	if ( pDownload != nullptr && ! pDownload->m_sTargetFolder.empty() )
		return pDownload->m_sTargetFolder;

	for ( CDownloadGroup* pGroup : m_pList )
	{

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
	std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

	for ( CDownloadGroup* pGroup : m_pList )
		delete pGroup;
	m_pList.clear();

	m_pSuper = nullptr;
	m_nBaseCookie ++;
	m_nGroupCookie ++;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups load and save

bool CDownloadGroups::Load()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\DownloadGroups.dat";

	if ( RazaPathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strFile );
		if ( pDoc != nullptr )
		{
			bool bOk = false;
			try
			{
				std::lock_guard< decltype(Transfers.m_pSection) > pTransfersLock( Transfers.m_pSection );
				std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

				bOk = FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			// Ignore parse errors (malformed data)
		}
			delete pDoc;
		pDoc = nullptr;

		}
	}

	m_nSaveCookie = m_nBaseCookie;

	return true;
}

bool CDownloadGroups::Save(bool bForce)
{
	if ( ! bForce && m_nBaseCookie == m_nSaveCookie )
		return false;

	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\DownloadGroups.tmp";
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\DownloadGroups.dat";

	try
	{
		std::lock_guard< decltype(Transfers.m_pSection) > pTransfersLock( Transfers.m_pSection );
		std::lock_guard< decltype(m_pSection) > pLock( m_pSection );

		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "downloadGroups" );
		oDoc.InsertEndChild( pRoot );
		ToXML( pRoot );

		if ( ! SaveXMLDocument( oDoc, strTemp ) )
		{
			{ uv_fs_t oFs21 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs21, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs21 ); } }
			return false;
		}

		m_nSaveCookie = m_nBaseCookie;
	}
	catch ( const CRazaException& )
	{
		{ uv_fs_t oFs22 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs22, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs22 ); } }
		return false;
	}

	uv_fs_t oFsM16 = {}; const int nResM16 = uv_fs_rename( nullptr, &oFsM16, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM16 ); if ( nResM16 != 0 )
	{
		{ uv_fs_t oFs23 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs23, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs23 ); } }
		return false;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroups XML serialization

void CDownloadGroups::ToXML(tinyxml2::XMLElement* pNode)
{
	// Downloads order (newest first)
	if ( Downloads.GetCount() > 0 )
	{
		tinyxml2::XMLElement* pDownloads = (pNode)->InsertNewChildElement( "downloads" );
		for ( CDownload* pDownload : Downloads.GetList() )
		{
			((pDownloads)->InsertNewChildElement( "download" ))->SetAttribute( "serial", (uint32_t)pDownload->m_nSerID );
		}
	}

	for ( CDownloadGroup* pGroup : m_pList )
	{
		tinyxml2::XMLElement* pElem = (pNode)->InsertNewChildElement( "group" );
		if ( pGroup == m_pSuper )
			(pElem)->SetAttribute( "super", true );
		pGroup->ToXML( pElem );
	}
}

bool CDownloadGroups::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr || RazaStrICmp( pNode->Name(), "downloadGroups" ) != 0 )
		return false;

	for ( const tinyxml2::XMLElement* pDownloads = pNode->FirstChildElement( "downloads" ) ; pDownloads ; pDownloads = pDownloads->NextSiblingElement( "downloads" ) )
	{
		for ( const tinyxml2::XMLElement* pDownload = pDownloads->FirstChildElement( "download" ) ; pDownload ; pDownload = pDownload->NextSiblingElement( "download" ) )
		{
			const uint32_t nDownload = (uint32_t)(uint32_t)(pDownload)->UnsignedAttribute( "serial" );
			if ( CDownload* pFound = Downloads.FindBySID( nDownload ) )
				Downloads.Reorder( pFound, nullptr );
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

	for ( CDownload* pDownload : Downloads.GetList() )
		m_pSuper->Add( pDownload );

	return true;
}

