#include "stdafx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "ResultFilters.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CResultFilters::CResultFilters()
	: m_pFilters( NULL )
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
	CQuickLock oLock( m_pSection );

	if ( m_pFilters )
	{
		for ( uint32_t i = 0; i < m_nFilters; i++ )
		{
			delete m_pFilters[ i ];
			m_pFilters[ i ] = NULL;
		}
	}

	delete [] ( m_pFilters );
	m_pFilters = NULL;
	m_nFilters = 0;
	m_nDefault = NONE;
}

void CResultFilters::Add(CFilterOptions *pOptions)
{
	CQuickLock oLock( m_pSection );

	CFilterOptions **pFilters = new CFilterOptions * [m_nFilters + 1];

	CopyMemory(pFilters, m_pFilters, sizeof(CFilterOptions *) * m_nFilters);

	pFilters[m_nFilters++] = pOptions;

	delete [] m_pFilters;

	m_pFilters = pFilters;
}

// Search for (first) filter with name strName, return index if found, -1 (NONE) otherwise
int32_t CResultFilters::Search(const CString& strName) const
{
	CQuickLock oLock( m_pSection );

	for ( uint32_t index = 0; index < m_nFilters; index++ )
	{
		if ( strName.Compare( m_pFilters[index]->m_sName ) == 0 )
		{
			return index;
		}
	}
	return NONE;
 }

void CResultFilters::Remove(uint32_t index)
{
	CQuickLock oLock( m_pSection );

	if ( index < m_nFilters )
	{
		delete m_pFilters[index];
		CopyMemory(&m_pFilters[index], &m_pFilters[index + 1], sizeof(CFilterOptions *) * (m_nFilters - index));
		m_nFilters--;

		if ( index == m_nDefault ) m_nDefault = NONE;
		else if ( ( m_nDefault != NONE ) && ( index < m_nDefault ) ) m_nDefault--;

		if ( m_nFilters == 0 ) m_nDefault = NONE;
	}
}

BOOL CResultFilters::Load()
{
	CQuickLock oLock( m_pSection );

	// Delete old content first
	Clear();

	CString strFile = Settings.General.UserPath + _T("\\Data\\Filters.dat");

	// New format: semantic XML document
	if ( PathFileExists( strFile ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( CStringA( CString( strFile ) ) ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			bool bLoaded = false;
			try
			{
				bLoaded = FromXML( pDoc->RootElement() );
			}
			catch ( CRazaException* pException )
			{
				pException->Delete();
			}
			delete pDoc;

			if ( ! bLoaded )
			{
				theApp.Message( MSG_ERROR, _T("Failed to load result filters: %s"), (LPCTSTR)strFile );
				return FALSE;
			}
			return TRUE;
		}
	}

	// File missing or not valid XML
	theApp.Message( MSG_ERROR, _T("Failed to load result filters: %s"), (LPCTSTR)strFile );
	return FALSE;
}

BOOL CResultFilters::Save()
{
	CQuickLock oLock( m_pSection );

	CString strTemp = Settings.General.UserPath + _T("\\Data\\Filters.tmp");
	CString strFile = Settings.General.UserPath + _T("\\Data\\Filters.dat");

	if ( m_nFilters == 0 )
	{
		DeleteFile( strFile );
		return TRUE;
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
	catch ( CRazaException* pException )
	{
		pException->Delete();
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save result filters: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CFile pXmlFile; if ( ! pXmlFile.Open( strTemp, CFile::modeWrite | CFile::modeCreate | CFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( CRazaException* pException ) { pXmlFile.Abort(); pException->Delete(); return false; } return true; }() ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save result filters: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp, strFile, MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save result filters: %s"), (LPCTSTR)strFile );
		return FALSE;
	}

	return TRUE;
}

void CResultFilters::ToXML(tinyxml2::XMLElement* pNode)
{
	CQuickLock oLock( m_pSection );

	(pNode)->SetAttribute( "default", (uint32_t)m_nDefault );

	for ( uint32_t i = 0 ; i < m_nFilters ; i++ )
	{
		if ( m_pFilters[ i ] != NULL )
			m_pFilters[ i ]->ToXML( (pNode)->InsertNewChildElement( "filter" ) );
	}
}

bool CResultFilters::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || strcmp( pNode->Name(), "resultFilters" ) != 0 )
		return false;

	CQuickLock oLock( m_pSection );

	Clear();

	for ( const tinyxml2::XMLElement* pFilterElem = pNode->FirstChildElement( "filter" ) ;
		pFilterElem != NULL ; pFilterElem = pFilterElem->NextSiblingElement( "filter" ) )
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
	m_bFilterAdult		= ( Settings.Search.FilterMask & ( 1 << 7 ) ) > 0;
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
	(pNode)->SetAttribute( "busy", m_bFilterBusy != FALSE );
	(pNode)->SetAttribute( "push", m_bFilterPush != FALSE );
	(pNode)->SetAttribute( "unstable", m_bFilterUnstable != FALSE );
	(pNode)->SetAttribute( "reject", m_bFilterReject != FALSE );
	(pNode)->SetAttribute( "local", m_bFilterLocal != FALSE );
	(pNode)->SetAttribute( "bogus", m_bFilterBogus != FALSE );
	(pNode)->SetAttribute( "drm", m_bFilterDRM != FALSE );
	(pNode)->SetAttribute( "adult", m_bFilterAdult != FALSE );
	(pNode)->SetAttribute( "suspicious", m_bFilterSuspicious != FALSE );
	(pNode)->SetAttribute( "regexp", m_bRegExp != FALSE );
	(pNode)->SetAttribute( "comments", m_bFilterComments != FALSE );
	(pNode)->SetAttribute( "partial", m_bFilterPartial != FALSE );
	(pNode)->SetAttribute( "minSize", (uint64_t)(m_nFilterMinSize) );
	(pNode)->SetAttribute( "maxSize", (uint64_t)(m_nFilterMaxSize) );
	(pNode)->SetAttribute( "sources", (uint32_t)m_nFilterSources );
}

void CFilterOptions::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return;

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_sFilter = Conv::Wide( (pNode)->Attribute( "pattern" ) );
	m_bFilterBusy = (pNode)->BoolAttribute( "busy", false ) ? TRUE : FALSE;
	m_bFilterPush = (pNode)->BoolAttribute( "push", false ) ? TRUE : FALSE;
	m_bFilterUnstable = (pNode)->BoolAttribute( "unstable", false ) ? TRUE : FALSE;
	m_bFilterReject = (pNode)->BoolAttribute( "reject", false ) ? TRUE : FALSE;
	m_bFilterLocal = (pNode)->BoolAttribute( "local", false ) ? TRUE : FALSE;
	m_bFilterBogus = (pNode)->BoolAttribute( "bogus", false ) ? TRUE : FALSE;
	m_bFilterDRM = (pNode)->BoolAttribute( "drm", false ) ? TRUE : FALSE;
	m_bFilterAdult = (pNode)->BoolAttribute( "adult", false ) ? TRUE : FALSE;
	m_bFilterSuspicious = (pNode)->BoolAttribute( "suspicious", false ) ? TRUE : FALSE;
	m_bRegExp = (pNode)->BoolAttribute( "regexp", false ) ? TRUE : FALSE;
	m_bFilterComments = (pNode)->BoolAttribute( "comments", false ) ? TRUE : FALSE;
	m_bFilterPartial = (pNode)->BoolAttribute( "partial", false ) ? TRUE : FALSE;
	m_nFilterMinSize = (pNode)->Unsigned64Attribute( "minSize", 1 );
	m_nFilterMaxSize = (pNode)->Unsigned64Attribute( "maxSize", 0 );
	m_nFilterSources = (uint32_t)(pNode)->UnsignedAttribute( "sources", 1 );

	if ( m_sFilter.IsEmpty() )
		m_bRegExp = FALSE;
}
