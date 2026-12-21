#include "StdAfx.h"
#include "Shareaza.h"
#include "Library.h"
#include "MatchObjects.h"
#include "SharedFile.h"
#include "RelatedSearch.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "Schema.h"
#include "SchemaCache.h"
#include "XML.h"

#define MIN_LENGTH		4


//////////////////////////////////////////////////////////////////////
// CRelatedSearch construction

CRelatedSearch::CRelatedSearch(CMatchFile* pFile)
{
	if ( pFile != NULL )
	{
		m_oSHA1		= pFile->m_oSHA1;
		m_oTiger	= pFile->m_oTiger;
		m_oED2K		= pFile->m_oED2K;
		m_oBTH		= pFile->m_oBTH;
		m_oMD5		= pFile->m_oMD5;
		m_sName		= pFile->m_sName;

		m_pSchema	= pFile->GetBestSchema();
		m_pXML		= NULL;
		m_bXML		= FALSE;

		if ( m_pSchema != NULL )
		{
			m_pXML = new CXMLElement( NULL, m_pSchema->m_sSingular.c_str() );
			m_bXML = TRUE;

			pFile->AddHitsToXML( m_pXML );
		}
	}
	else
	{
		m_bXML = FALSE;
		m_oSHA1.clear();
		m_oTiger.clear();
		m_oED2K.clear();
		m_oBTH.clear();
		m_oMD5.clear();
		m_pSchema = NULL;
		m_pXML = NULL;
	}
}

CRelatedSearch::CRelatedSearch(CLibraryFile* pFile)
{
	if ( pFile != NULL )
	{
		m_oSHA1		= pFile->m_oSHA1;
		m_oTiger	= pFile->m_oTiger;
		m_oED2K		= pFile->m_oED2K;
		m_oBTH		= pFile->m_oBTH;
		m_oMD5		= pFile->m_oMD5;
		m_sName		= pFile->m_sName;
		m_pSchema	= pFile->m_pSchema;
		m_bXML		= ( pFile->m_pMetadata != NULL );
		m_pXML		= m_bXML ? pFile->m_pMetadata->Clone() : NULL;
	}
	else
	{
		m_bXML = FALSE;
		m_oSHA1.clear();
		m_oTiger.clear();
		m_oED2K.clear();
		m_oBTH.clear();
		m_oMD5.clear();
		m_pSchema = NULL;
		m_pXML = NULL;
	}
}

CRelatedSearch::~CRelatedSearch()
{
	if ( m_bXML ) delete m_pXML;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch search for this

BOOL CRelatedSearch::CanSearchForThis()
{
	return HasHash();
}

BOOL CRelatedSearch::RunSearchForThis()
{
	if ( ! CanSearchForThis() ) return FALSE;
	CQuerySearchPtr pSearch = new CQuerySearch();
	pSearch->m_oSHA1	= m_oSHA1;
	pSearch->m_oTiger	= m_oTiger;
	pSearch->m_oED2K	= m_oED2K;
	pSearch->m_oBTH		= m_oBTH;
	pSearch->m_oMD5		= m_oMD5;
	// 界面已剥离：没有搜索窗口。
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch search for similar

BOOL CRelatedSearch::CanSearchForSimilar()
{
	return m_sName.length() >= MIN_LENGTH;
}

BOOL CRelatedSearch::RunSearchForSimilar()
{
	if ( ! CanSearchForSimilar() ) return FALSE;
	CQuerySearchPtr pSearch = new CQuerySearch();
	pSearch->m_sSearch = Tokenise( m_sName.c_str() );

	// Support "Related Search" in ed2k
	pSearch->m_oSimilarED2K	= m_oED2K;

	// 界面已剥离：没有搜索窗口。
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch search for artist

BOOL CRelatedSearch::CanSearchForArtist()
{
	if ( m_pSchema == NULL || m_pXML == NULL ) return FALSE;
	std::wstring str = m_pXML->GetAttributeValue( L"artist" );
	return str.length() >= MIN_LENGTH;
}

BOOL CRelatedSearch::RunSearchForArtist()
{
	if ( ! CanSearchForArtist() ) return FALSE;
	CQuerySearchPtr pSearch = new CQuerySearch();
	pSearch->m_pSchema	= m_pSchema ? m_pSchema : SchemaCache.Get( CSchema::uriAudio );
	pSearch->m_pXML		= pSearch->m_pSchema->Instantiate();
	CXMLElement* pXML	= pSearch->m_pXML->AddElement( pSearch->m_pSchema->m_sSingular.c_str() );
	pXML->AddAttribute( L"artist", Tokenise( m_pXML->GetAttributeValue( L"artist" ).c_str() ).c_str() );
	// 界面已剥离：没有搜索窗口。
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch search for album

BOOL CRelatedSearch::CanSearchForAlbum()
{
	if ( m_pSchema == NULL || m_pXML == NULL ) return FALSE;
	std::wstring str = m_pXML->GetAttributeValue( L"album" );
	return str.length() >= MIN_LENGTH;
}

BOOL CRelatedSearch::RunSearchForAlbum()
{
	if ( ! CanSearchForAlbum() ) return FALSE;
	CQuerySearchPtr pSearch = new CQuerySearch();
	pSearch->m_pSchema	= m_pSchema ? m_pSchema : SchemaCache.Get( CSchema::uriAudio );
	pSearch->m_pXML		= pSearch->m_pSchema->Instantiate();
	CXMLElement* pXML	= pSearch->m_pXML->AddElement( pSearch->m_pSchema->m_sSingular.c_str() );
	pXML->AddAttribute( L"album", Tokenise( m_pXML->GetAttributeValue( L"album" ).c_str() ).c_str() );
	// 界面已剥离：没有搜索窗口。
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch search for series

BOOL CRelatedSearch::CanSearchForSeries()
{
	if ( m_pSchema == NULL || m_pXML == NULL ) return FALSE;
	std::wstring str = m_pXML->GetAttributeValue( L"series" );
	return str.length() >= MIN_LENGTH;
}

BOOL CRelatedSearch::RunSearchForSeries()
{
	if ( ! CanSearchForSeries() ) return FALSE;
	CQuerySearchPtr pSearch = new CQuerySearch();
	pSearch->m_pSchema	= m_pSchema ? m_pSchema : SchemaCache.Get( CSchema::uriVideo );
	pSearch->m_pXML		= pSearch->m_pSchema->Instantiate();
	CXMLElement* pXML	= pSearch->m_pXML->AddElement( pSearch->m_pSchema->m_sSingular.c_str() );
	pXML->AddAttribute( L"series", Tokenise( m_pXML->GetAttributeValue( L"series" ).c_str() ).c_str() );
	// 界面已剥离：没有搜索窗口。
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CRelatedSearch string token processing

std::wstring CRelatedSearch::Tokenise(const wchar_t* psz)
{
	int32_t nChars = 0;
	std::wstring str, strTemp(psz);

	// remove diacritics
	int32_t nSource = FoldString( MAP_COMPOSITE, psz, -1, NULL, 0 ); //_tcslen( psz );
	FoldString( MAP_COMPOSITE, psz, -1, ( strTemp.resize( (std::max)( size_t( nSource ), strTemp.size() ) ), &strTemp[0] ), nSource );
	strTemp.resize( nSource );
	psz = ( strTemp.resize( (std::max)( size_t( nSource ), strTemp.size() ) ), &strTemp[0] );

	int32_t nLastPoint = strTemp.rfind(  '.'  );
	if ( nLastPoint > 0 )
		nLastPoint = strTemp.length() - nLastPoint - 1;

	for ( ; *psz ; psz++ )
	{
		if ( *psz == '.' && int32_t( _tcslen( psz ) ) == nLastPoint )
		{
			break;
		}
		else if ( _istalnum( *psz ) )
		{
			str += *psz;
			nChars ++;
		}
		else if ( nChars > 1 && !( *psz >= 0x02B0 && *psz <= 0x036F ) )
		{
			str += ' ';
			nChars = 0;
		}
		else if ( nChars == 1 && !( *psz >= 0x02B0 && *psz <= 0x036F ) )
		{
			str = str.substr( 0,  str.length() - 1  );
			nChars = 0;
		}
	}

	return str;
}
