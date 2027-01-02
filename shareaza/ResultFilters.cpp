#include "stdafx.h"
#include "XML.h"
#include "Shareaza.h"
#include "Settings.h"
#include "ResultFilters.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CResultFilters::CResultFilters()
	: m_pFilters( nullptr )
	, m_nFilters( 0 )
	, m_nDefault( NONE )
{
}

CResultFilters::~CResultFilters()
{
	Clear();
}

void CResultFilters::Clear()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( m_pFilters )
	{
		for ( uint32_t i = 0; i < m_nFilters; i++ )
		{
			delete m_pFilters[ i ];
			m_pFilters[ i ] = nullptr;
		}
	}

	delete [] ( m_pFilters );
	m_pFilters = nullptr;
	m_nFilters = 0;
	m_nDefault = NONE;
}

void CResultFilters::Add(CFilterOptions *pOptions)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	CFilterOptions **pFilters = new CFilterOptions * [m_nFilters + 1];

	std::memcpy(pFilters, m_pFilters, sizeof(CFilterOptions *) * m_nFilters);

	pFilters[m_nFilters++] = pOptions;

	delete [] m_pFilters;

	m_pFilters = pFilters;
}

// Search for (first) filter with name strName, return index if found, -1 (NONE) otherwise
int32_t CResultFilters::Search(const std::wstring& strName) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( uint32_t index = 0; index < m_nFilters; index++ )
	{
		if ( wcscmp( strName.c_str(), m_pFilters[index]->m_sName.c_str() ) == 0 )
		{
			return index;
		}
	}
	return NONE;
 }

void CResultFilters::Remove(uint32_t index)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( index < m_nFilters )
	{
		delete m_pFilters[index];
		std::memcpy(&m_pFilters[index], &m_pFilters[index + 1], sizeof(CFilterOptions *) * (m_nFilters - index));
		m_nFilters--;

		if ( index == m_nDefault ) m_nDefault = NONE;
		else if ( ( m_nDefault != NONE ) && ( index < m_nDefault ) ) m_nDefault--;

		if ( m_nFilters == 0 ) m_nDefault = NONE;
	}
}

bool CResultFilters::Load()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// Delete old content first
	Clear();

	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Filters.dat";

	// New format: semantic XML document
	if ( RazaPathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strFile );
		if ( pDoc != nullptr )
		{
			bool bLoaded = false;
			try
			{
				bLoaded = FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			// Ignore parse errors (malformed data)
		}
			delete pDoc;
		pDoc = nullptr;

			if ( ! bLoaded )
			{
				return false;
			}
			return true;
		}
	}

	// File missing or not valid XML
	return false;
}

bool CResultFilters::Save()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\Filters.tmp";
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Filters.dat";

	if ( m_nFilters == 0 )
	{
		{ uv_fs_t oFs72 = {}; if ( strFile.c_str() ) { uv_fs_unlink( nullptr, &oFs72, RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs72 ); } }
		return true;
	}

	tinyxml2::XMLDocument oDoc;
	oDoc.Clear();
	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "resultFilters" );
	oDoc.InsertEndChild( pRoot );

	try
	{
		ToXML( pRoot );
	}
	catch ( const CRazaException& )
	{
		{ uv_fs_t oFs73 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs73, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs73 ); } }
		return false;
	}

	if ( ! SaveXMLDocument( oDoc, strTemp ) )
	{
		{ uv_fs_t oFs74 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs74, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs74 ); } }
		return false;
	}

	uv_fs_t oFsM20 = {}; const int nResM20 = uv_fs_rename( nullptr, &oFsM20, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM20 ); if ( nResM20 != 0 )
	{
		{ uv_fs_t oFs75 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs75, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs75 ); } }
		return false;
	}

	return true;
}

void CResultFilters::ToXML(tinyxml2::XMLElement* pNode)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	(pNode)->SetAttribute( "default", (uint32_t)m_nDefault );

	for ( uint32_t i = 0 ; i < m_nFilters ; i++ )
	{
		if ( m_pFilters[ i ] != nullptr )
			m_pFilters[ i ]->ToXML( (pNode)->InsertNewChildElement( "filter" ) );
	}
}

bool CResultFilters::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr || strcmp( pNode->Name(), "resultFilters" ) != 0 )
		return false;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	Clear();

	for ( const tinyxml2::XMLElement* pFilterElem = pNode->FirstChildElement( "filter" ) ;
		pFilterElem != nullptr ; pFilterElem = pFilterElem->NextSiblingElement( "filter" ) )
	{
		CFilterOptions* pFilter = new CFilterOptions();
		pFilter->FromXML( pFilterElem );
		Add( pFilter );
	}

	m_nDefault = (uint32_t)(pNode)->UnsignedAttribute( "default", NONE );

	return true;
}

////////////////////////////////////////////////////
// FilterOptions
// The filter settings
CFilterOptions::CFilterOptions()
{
	m_bFilterBusy		= ( Settings.Search.FilterMask & ( 1 << 0 ) ) > 0;
	m_bFilterPush		= ( Settings.Search.FilterMask & ( 1 << 1 ) ) > 0;
	m_bFilterUnstable	= ( Settings.Search.FilterMask & ( 1 << 2 ) ) > 0;
	m_bFilterReject		= ( Settings.Search.FilterMask & ( 1 << 3 ) ) > 0;
	m_bFilterLocal		= ( Settings.Search.FilterMask & ( 1 << 4 ) ) > 0;
	m_bFilterBogus		= ( Settings.Search.FilterMask & ( 1 << 5 ) ) > 0;
	m_bFilterDRM		= ( Settings.Search.FilterMask & ( 1 << 6 ) ) > 0;
	m_bFilterSuspicious = ( Settings.Search.FilterMask & ( 1 << 8 ) ) > 0;
	m_bRegExp			= ( Settings.Search.FilterMask & ( 1 << 9 ) ) > 0;
	m_bFilterComments	= ( Settings.Search.FilterMask & ( 1 << 10 ) ) > 0;
	m_bFilterPartial	= ( Settings.Search.FilterMask & ( 1 << 11 ) ) > 0;
	m_nFilterMinSize	= 1;
	m_nFilterMaxSize	= 0;
	m_nFilterSources	= 1;
}

void CFilterOptions::ToXML(tinyxml2::XMLElement* pNode) const
{
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sFilter ); if ( !strVal.empty() ) (pNode)->SetAttribute( "pattern", strVal.c_str() ); };
	(pNode)->SetAttribute( "busy", m_bFilterBusy != false );
	(pNode)->SetAttribute( "push", m_bFilterPush != false );
	(pNode)->SetAttribute( "unstable", m_bFilterUnstable != false );
	(pNode)->SetAttribute( "reject", m_bFilterReject != false );
	(pNode)->SetAttribute( "local", m_bFilterLocal != false );
	(pNode)->SetAttribute( "bogus", m_bFilterBogus != false );
	(pNode)->SetAttribute( "drm", m_bFilterDRM != false );
	(pNode)->SetAttribute( "suspicious", m_bFilterSuspicious != false );
	(pNode)->SetAttribute( "regexp", m_bRegExp != false );
	(pNode)->SetAttribute( "comments", m_bFilterComments != false );
	(pNode)->SetAttribute( "partial", m_bFilterPartial != false );
	(pNode)->SetAttribute( "minSize", (uint64_t)(m_nFilterMinSize) );
	(pNode)->SetAttribute( "maxSize", (uint64_t)(m_nFilterMaxSize) );
	(pNode)->SetAttribute( "sources", (uint32_t)m_nFilterSources );
}

void CFilterOptions::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return;

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_sFilter = Conv::Wide( (pNode)->Attribute( "pattern" ) );
	m_bFilterBusy = (pNode)->BoolAttribute( "busy", false ) ? true : false;
	m_bFilterPush = (pNode)->BoolAttribute( "push", false ) ? true : false;
	m_bFilterUnstable = (pNode)->BoolAttribute( "unstable", false ) ? true : false;
	m_bFilterReject = (pNode)->BoolAttribute( "reject", false ) ? true : false;
	m_bFilterLocal = (pNode)->BoolAttribute( "local", false ) ? true : false;
	m_bFilterBogus = (pNode)->BoolAttribute( "bogus", false ) ? true : false;
	m_bFilterDRM = (pNode)->BoolAttribute( "drm", false ) ? true : false;
	m_bFilterSuspicious = (pNode)->BoolAttribute( "suspicious", false ) ? true : false;
	m_bRegExp = (pNode)->BoolAttribute( "regexp", false ) ? true : false;
	m_bFilterComments = (pNode)->BoolAttribute( "comments", false ) ? true : false;
	m_bFilterPartial = (pNode)->BoolAttribute( "partial", false ) ? true : false;
	m_nFilterMinSize = (pNode)->Unsigned64Attribute( "minSize", 1 );
	m_nFilterMaxSize = (pNode)->Unsigned64Attribute( "maxSize", 0 );
	m_nFilterSources = (uint32_t)(pNode)->UnsignedAttribute( "sources", 1 );

	if ( m_sFilter.empty() )
		m_bRegExp = false;
}
