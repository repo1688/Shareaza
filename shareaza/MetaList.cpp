#include "StdAfx.h"
#include "Shareaza.h"
#include "MetaList.h"
#include "Schema.h"
#include "SchemaMember.h"
#include "Settings.h"
#include "Library.h"
#include "LibraryFolders.h"
#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CMetaList construction

CMetaList::CMetaList()
{
}

CMetaList::~CMetaList()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CMetaList clear (remove all)

void CMetaList::Clear()
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		delete GetNext( pos );
	}

	m_bMusicBrainz = FALSE;
	m_pItems.clear();
}

//////////////////////////////////////////////////////////////////////
// CMetaList add simple item

CMetaItem* CMetaList::Add(const wchar_t* pszKey, const wchar_t* pszValue)
{
	CMetaItem* pItem = new CMetaItem( NULL );
	pItem->m_sKey	= pszKey;
	pItem->m_sValue	= pszValue;
	m_pItems.push_back( pItem );
	return pItem;
}

//////////////////////////////////////////////////////////////////////
// CMetaList find a key by name

CMetaItem* CMetaList::Find(const wchar_t* pszKey) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		if ( _wcsicmp( pItem->m_sKey.c_str(), pszKey ) == 0 ) return pItem;
	}
	
	return NULL;
}

BOOL CMetaList::IsMusicBrainz() const
{
	std::wstring strMultiple = LoadString( IDS_MULTIPLE );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		if ( pItem->m_pMember && pItem->m_sValue.length() && pItem->m_sValue != strMultiple )
		{
			if ( pItem->m_pMember->m_sName == L"mbalbumid" ||
				 pItem->m_pMember->m_sName == L"mbartistid" ||
				 pItem->m_pMember->m_sName == L"mbpuid" )
				 return TRUE;
		}
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CMetaList remove a key by name

void CMetaList::Remove(const wchar_t* pszKey)
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posCur = pos;
		
		CMetaItem* pItem = GetNext( pos );
		
		if ( _wcsicmp( pItem->m_sKey.c_str(), pszKey ) == 0 )
		{
			m_pItems.RemoveAt( posCur );
			delete pItem;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaList shuffle

void CMetaList::Shuffle()
{
	if ( m_pItems.size() < 2 ) return;
	
	CMetaItem* pItem = m_pItems.RemoveHead();
	m_pItems.AddTail( pItem );
}

//////////////////////////////////////////////////////////////////////
// CMetaList setup schema

void CMetaList::Setup(CSchemaPtr pSchema, BOOL bClear)
{
	if ( bClear ) 
		Clear();
	if ( ! pSchema ) return;
	
	for ( POSITION pos = pSchema->GetMemberIterator() ; pos ; )
	{
		CSchemaMemberPtr pMember = pSchema->GetNextMember( pos );
		m_pItems.push_back( new CMetaItem( pMember ) );
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		if ( pItem->m_sValue.length() )
			pItem->m_bValueDefined = TRUE;
	}
}

///////////////////////////////////////////////////////////////////////////
// Overwrites metadata list with a specified list keeping old members intact
// Doesn't verify schema members, just creates key-value pairs
void CMetaList::Setup(const CMetaList* pMetaList)
{
	if ( pMetaList == NULL ) return;

	for ( POSITION posOther = pMetaList->GetIterator() ; posOther ; )
	{
		const CMetaItem* pItemOther = pMetaList->GetNext( posOther );
		CMetaItem* pItem = Find( pItemOther->m_sKey.c_str() );

		if ( pItem == NULL )
		{
			if ( pItemOther->m_sValue.length() )
			{
				pItem = new CMetaItem( pItemOther->m_pMember );
				pItem->m_sKey	= pItemOther->m_sKey;
				pItem->m_sValue	= pItemOther->m_sValue;
				m_pItems.push_back( pItem );
			}
		}
		else
		{
			pItem->m_sValue = pItemOther->m_sValue;
		}

		if ( pItem ) 
			pItem->m_bValueDefined = pItemOther->m_sValue.length() > 0;
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		const CMetaItem* pItemOther = pMetaList->Find( pItem->m_sKey.c_str() );
		if ( pItemOther == NULL )
		{
			pItem->m_sValue.clear();
			pItem->m_bValueDefined = FALSE;
			pItem->m_bLink = FALSE;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaList combination

void CMetaList::Combine(const CXMLElement* pXML)
{
	if ( pXML == NULL ) return;
	
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		GetNext( pos )->Combine( pXML );
	}

	m_bMusicBrainz = IsMusicBrainz();
}

//////////////////////////////////////////////////////////////////////
// CMetaList vote (common)

void CMetaList::Vote()
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		GetNext( pos )->Vote();
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaList identify links

void CMetaList::CreateLinks()
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		pItem->CreateLink();
		
		int32_t nLink = pItem->m_sKey.find(  L"Link"  );

		if ( nLink > 0 )
		{
			std::wstring strBase( pItem->m_sKey.substr( 0,  nLink  ) );
			strBase.erase( strBase.find_last_not_of( L" \t\r\n" ) + 1 );
			
			if ( CMetaItem* pBase = Find( strBase.c_str() ) )
			{
				if ( pBase->m_sValue.length() )
				{
					pItem->m_sKey	= pBase->m_sKey;
					pItem->m_sValue = pBase->m_sValue;
					pBase->m_sKey.clear();
					pBase->m_sValue.clear();
				}
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaList clean (remove empty)

void CMetaList::Clean(int32_t nMaxLength)
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posCur = pos;
		CMetaItem* pItem = GetNext( pos );
		
		if ( ! pItem->Limit( nMaxLength ) )
		{
			m_pItems.RemoveAt( posCur );
			delete pItem;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaItem construction

CMetaItem::CMetaItem(CSchemaMemberPtr pMember)
	: m_pMember( pMember )
	, m_bLink( FALSE )
	, m_bValueDefined( FALSE )
	, m_sKey( pMember ? pMember->m_sTitle : L"" )
{
}

//////////////////////////////////////////////////////////////////////
// CMetaItem combination

BOOL CMetaItem::Combine(const CXMLElement* pXML)
{
	if ( ! m_pMember ) 
		return FALSE;
	
	std::wstring strValue = m_pMember->GetValueFrom( pXML, NULL, TRUE );
	strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) ), strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );
	
	if ( !m_bValueDefined )
	{
		m_sValue = strValue;
	}
	else if ( m_sValue != strValue )
	{
		m_sValue = LoadString( IDS_MULTIPLE );
	}
	
	m_bValueDefined = TRUE;
	// Phase 3: CMap::Lookup + SetAt → find + []
	auto itV = m_pVote.find( strValue );
	int32_t nVote = ( itV != m_pVote.end() ) ? itV->second + 1 : 1;
	m_pVote[ strValue ] = nVote;
	
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMetaItem voting

void CMetaItem::Vote()
{
	if ( m_sValue != LoadString( IDS_MULTIPLE ) ) return;
	
	int32_t nBest = 0;
	
	// Phase 3: CMap POSITION 遍历 → range-for
	for ( auto& [strValue, nVote] : m_pVote )
	{
		if ( nVote > nBest )
		{
			nBest = nVote;
			m_sValue = strValue;
		}
	}
	
	m_pVote.clear();
}

//////////////////////////////////////////////////////////////////////
// CMetaItem cleaning

BOOL CMetaItem::Limit(int32_t nMaxLength)
{
	if ( m_sValue.empty() )
	{
		return FALSE;
	}
	else if ( nMaxLength > 0 && m_sValue.length() > nMaxLength )
	{
		m_sValue = m_sValue.substr( 0,  nMaxLength  ) + L'\x2026';
	}
	
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMetaItem linking

// Tokenize helper: mimics the old CString::Tokenize semantics
// (skips leading delimiters, sets iPos to -1 when no more tokens exist)
static std::wstring TokenizeNext( const std::wstring& sText, const wchar_t* pszDelims, int32_t& iPos )
{
	if ( iPos < 0 || size_t( iPos ) >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nBegin = size_t( iPos );
	while ( nBegin < sText.length() && wcschr( pszDelims, sText[ nBegin ] ) != NULL )
		nBegin ++;
	if ( nBegin >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nEnd = sText.find_first_of( pszDelims, nBegin );
	if ( nEnd == std::wstring::npos )
	{
		iPos = -1;
		return sText.substr( nBegin );
	}
	iPos = int32_t( nEnd ) + 1;
	return sText.substr( nBegin, nEnd - nBegin );
}

BOOL CMetaItem::CreateLink()
{
	if ( StartsWith( m_sValue, _PT("http://") ) ||
		 StartsWith( m_sValue, _PT("https://") ) ||
		 StartsWith( m_sValue, _PT("www.") ) ) 
	{
		m_bLink = TRUE;

		int32_t curPos = 0;
		m_sLink = TokenizeNext( m_sValue, L"|", curPos );
		if ( curPos != -1 )
			m_sLinkName = TokenizeNext( m_sValue, L"|", curPos );

		return TRUE;
	}

	if ( m_pMember )
	{
		if ( m_pMember->m_sName == L"hash" )
		{
			m_bLink = TRUE;
			m_sLink = L"magnet:?xt=urn:btih:" + m_sValue;
			m_sLinkName = m_sValue;

			return TRUE;
		}
	
	}

	return FALSE;
}

std::wstring CMetaItem::GetMusicBrainzLink() const
{
	if ( m_pMember == NULL || m_sValue.empty() ) 
		return std::wstring();

	if ( m_pMember->m_sName == L"mbalbumid" )
	{
		return L"http://musicbrainz.org/release/" + m_sValue + L".html";
	}
	else if ( m_pMember->m_sName == L"mbartistid" )
	{
		return L"http://musicbrainz.org/artist/" + m_sValue + L".html";
	}
	else if ( m_pMember->m_sName == L"mbpuid" )
	{
		return L"http://musicbrainz.org/show/puid/?matchesonly=0&amp;puid=" + m_sValue;
	}

	return std::wstring();
}
