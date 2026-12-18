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

CMetaItem* CMetaList::Add(LPCTSTR pszKey, LPCTSTR pszValue)
{
	CMetaItem* pItem = new CMetaItem( NULL );
	pItem->m_sKey	= pszKey;
	pItem->m_sValue	= pszValue;
	m_pItems.push_back( pItem );
	return pItem;
}

//////////////////////////////////////////////////////////////////////
// CMetaList find a key by name

CMetaItem* CMetaList::Find(LPCTSTR pszKey) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		if ( pItem->m_sKey.CompareNoCase( pszKey ) == 0 ) return pItem;
	}
	
	return NULL;
}

BOOL CMetaList::IsMusicBrainz() const
{
	CString strMultiple = LoadString( IDS_MULTIPLE );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		if ( pItem->m_pMember && pItem->m_sValue.GetLength() && pItem->m_sValue != strMultiple )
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

void CMetaList::Remove(LPCTSTR pszKey)
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posCur = pos;
		
		CMetaItem* pItem = GetNext( pos );
		
		if ( pItem->m_sKey.CompareNoCase( pszKey ) == 0 )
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
		if ( pItem->m_sValue.GetLength() )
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
		CMetaItem* pItem = Find( pItemOther->m_sKey );

		if ( pItem == NULL )
		{
			if ( pItemOther->m_sValue.GetLength() )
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
			pItem->m_bValueDefined = pItemOther->m_sValue.GetLength() > 0;
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CMetaItem* pItem = GetNext( pos );
		const CMetaItem* pItemOther = pMetaList->Find( pItem->m_sKey );
		if ( pItemOther == NULL )
		{
			pItem->m_sValue.Empty();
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
		
		int nLink = pItem->m_sKey.Find( _T("Link") );

		if ( nLink > 0 )
		{
			CString strBase( pItem->m_sKey.Left( nLink ) );
			strBase.TrimRight();
			
			if ( CMetaItem* pBase = Find( strBase ) )
			{
				if ( pBase->m_sValue.GetLength() )
				{
					pItem->m_sKey	= pBase->m_sKey;
					pItem->m_sValue = pBase->m_sValue;
					pBase->m_sKey.Empty();
					pBase->m_sValue.Empty();
				}
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMetaList clean (remove empty)

void CMetaList::Clean(int nMaxLength)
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
	
	CString strValue = m_pMember->GetValueFrom( pXML, NULL, TRUE );
	strValue.Trim();
	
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
	int nVote = ( itV != m_pVote.end() ) ? itV->second + 1 : 1;
	m_pVote[ strValue ] = nVote;
	
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMetaItem voting

void CMetaItem::Vote()
{
	if ( m_sValue != LoadString( IDS_MULTIPLE ) ) return;
	
	int nBest = 0;
	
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

BOOL CMetaItem::Limit(int nMaxLength)
{
	if ( m_sValue.IsEmpty() )
	{
		return FALSE;
	}
	else if ( nMaxLength > 0 && m_sValue.GetLength() > nMaxLength )
	{
		m_sValue = m_sValue.Left( nMaxLength ) + _T('\x2026');
	}
	
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMetaItem linking

BOOL CMetaItem::CreateLink()
{
	if ( StartsWith( m_sValue, _PT("http://") ) ||
		 StartsWith( m_sValue, _PT("https://") ) ||
		 StartsWith( m_sValue, _PT("www.") ) ) 
	{
		m_bLink = TRUE;

		int curPos = 0;
		m_sLink = m_sValue.Tokenize( _T("|"), curPos );
		if ( curPos != -1 )
			m_sLinkName = m_sValue.Tokenize( _T("|"), curPos );

		return TRUE;
	}

	if ( m_pMember )
	{
		if ( m_pMember->m_sName == _T("hash") )
		{
			m_bLink = TRUE;
			m_sLink = _T("magnet:?xt=urn:btih:") + m_sValue;
			m_sLinkName = m_sValue;

			return TRUE;
		}
	
		if ( ! m_pMember->m_sLinkURI.IsEmpty() && ! m_pMember->m_sLinkName.IsEmpty() )
		{
			CRazaSingleLock pLock( &Library.m_pSection );
			if ( pLock.Lock( 100 ) )
			{
				if ( LibraryFolders.GetAlbumTarget( m_pMember->m_sLinkURI, m_pMember->m_sLinkName, m_sValue ) != NULL )
				{
					m_bLink = TRUE;
					m_sLink = m_sValue;

					return TRUE;
				}
			}
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CMetaItem link targets

CAlbumFolder* CMetaItem::GetLinkTarget(BOOL bHTTP) const
{
	if ( bHTTP )
	{
		if ( StartsWith( m_sLink, _PT("http://") ) ||
			 StartsWith( m_sLink, _PT("https://") ) ||
			 StartsWith( m_sLink, _PT("magnet:?") ) )
		{
			ShellExecute( g_hMainWnd, _T("open"), m_sLink, NULL, NULL, SW_SHOWNORMAL );
			return NULL;
		}
		else if ( StartsWith( m_sLink, _PT("www.") ) )
		{
			ShellExecute( g_hMainWnd, _T("open"), _T("http://") + m_sLink, NULL, NULL, SW_SHOWNORMAL );
			return NULL;
		}
	}

	if ( m_pMember == NULL || ! m_bLink ) return NULL;
	if ( m_pMember->m_sLinkURI.IsEmpty() ) return NULL;
	if ( m_pMember->m_sLinkName.IsEmpty() ) return NULL;

	return LibraryFolders.GetAlbumTarget( m_pMember->m_sLinkURI, m_pMember->m_sLinkName, m_sLink );
}

CString CMetaItem::GetMusicBrainzLink() const
{
	if ( m_pMember == NULL || m_sValue.IsEmpty() ) 
		return CString();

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

	return CString();
}
