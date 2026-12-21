#include "StdAfx.h"
#include "Shareaza.h"
#include "DownloadGroup.h"
#include "DownloadGroups.h"
#include "Downloads.h"
#include "Download.h"
#include "Settings.h"
#include "SchemaCache.h"
#include "QuerySearch.h"
#include "Transfers.h"
#include <tinyxml2.h>
#include "ValueConv.h"


//////////////////////////////////////////////////////////////////////
// CDownloadGroup construction

CDownloadGroup::CDownloadGroup(const const wchar_t* szName, const BOOL bTemporary) :
	m_sName				( szName ? szName : L"" ),
	m_bRemoteSelected	( TRUE ),
	m_bTemporary		( bTemporary ? TRI_FALSE : TRI_UNKNOWN ),
	m_bTorrent			( FALSE )
{
}

CDownloadGroup::~CDownloadGroup()
{
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup add and remove

void CDownloadGroup::Add(CDownload* pDownload)
{
	if ( std::find( m_pDownloads.begin(), m_pDownloads.end(), pDownload ) == m_pDownloads.end() )
	{
		m_pDownloads.push_back( pDownload );
		DownloadGroups.IncBaseCookie();
	}
}

void CDownloadGroup::Remove(CDownload* pDownload)
{
	auto itFound = std::find( m_pDownloads.begin(), m_pDownloads.end(), pDownload );
	if ( itFound != m_pDownloads.end() )
	{
		m_pDownloads.erase( itFound );
		DownloadGroups.IncBaseCookie();
	}
}

void CDownloadGroup::Clear()
{
	m_pDownloads.clear();
	DownloadGroups.IncBaseCookie();
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup set selection cookie

void CDownloadGroup::SetCookie(int32_t nCookie)
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		GetNext( pos )->m_nGroupCookie = nCookie;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup list copy

void CDownloadGroup::CopyList(CListCompat< CDownload* >& pList)
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		pList.push_back( GetNext( pos ) );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup conditional add

BOOL CDownloadGroup::Link(CDownload* pDownload)
{
	ASSUME_LOCK( Transfers.m_pSection );

	if ( DownloadGroups.GetSuperGroup() != this )
	{
		auto itFound = std::find( m_pDownloads.begin(), m_pDownloads.end(), pDownload );
		if ( itFound != m_pDownloads.end() )
		{
			m_pDownloads.erase( itFound );
			DownloadGroups.IncBaseCookie();
		}
	}

	// Filter by BitTorrent flag
	if ( m_bTorrent && pDownload->IsTorrent() )
	{
		Add( pDownload );
		return TRUE;
	}

	if ( m_pFilters.empty() )
		return FALSE;

	for ( POSITION pos = m_pFilters.GetHeadPosition() ; pos ; )
	{
		const std::wstring strFilter = m_pFilters.GetNext( pos );
		
		if ( strFilter[  0  ] == L'.' )
		{
			// Filter by extension
			const int32_t nPos = pDownload->m_sName.rfind(  L'.'  );
			if ( nPos != -1 && ! _wcsicmp( strFilter.c_str(), pDownload->m_sName.substr( (std::min)( size_t(  nPos  ), pDownload->m_sName.size() ) ).c_str() ) )
			{
				Add( pDownload );
				return TRUE;
			}
		}
		else
		{
			// Filter by keywords
			if ( CQuerySearch::WordMatch( pDownload->m_sName.c_str(), strFilter.c_str() ) )
			{
				Add( pDownload );
				return TRUE;
			}

			// Filter by BitTorrent tracker URL
			if ( pDownload->IsTorrent() )
			{
				const int32_t nTrackerCount = pDownload->m_pTorrent.GetTrackerCount();
				for ( int32_t i = 0; i < nTrackerCount; ++i )
				{
					const std::wstring strTracker = pDownload->m_pTorrent.GetTrackerAddress( i );
					if ( _tcsistr( strTracker.c_str(), strFilter.c_str() ) != NULL )
					{
						Add( pDownload );
						return TRUE;
					}
				}
			}
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup conditional add all downloads

int32_t CDownloadGroup::LinkAll()
{
	int32_t nCount = 0;

	ASSUME_LOCK( Transfers.m_pSection );

	for ( POSITION pos = Downloads.GetIterator() ; pos ; )
	{
		nCount += Link( Downloads.GetNext( pos ) );
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup add/remove a filter

void CDownloadGroup::AddFilter(const std::wstring& strFilter)
{
	if ( ! strFilter.empty() )
	{
		if ( std::find( m_pFilters.begin(), m_pFilters.end(), strFilter ) == m_pFilters.end() )
			m_pFilters.push_back( strFilter );
	}
}

void CDownloadGroup::RemoveFilter(const std::wstring& strFilter)
{
	if ( ! strFilter.empty() )
	{
		for ( auto itF = std::find( m_pFilters.begin(), m_pFilters.end(), strFilter ); itF != m_pFilters.end(); itF = std::find( m_pFilters.begin(), m_pFilters.end(), strFilter ) )
			m_pFilters.erase( itF );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup schema

void CDownloadGroup::SetSchema(const wchar_t* pszURI, BOOL bRemoveOldFilters)
{
	if ( m_sSchemaURI != pszURI )
	{
		// Remove auto filters only
		if ( bRemoveOldFilters && ! m_pFilters.empty() )
		{
			if ( CSchemaPtr pOldSchema = SchemaCache.Get( m_sSchemaURI.c_str() ) )
			{
				for ( POSITION pos = pOldSchema->GetFilterIterator(); pos ; )
				{
					std::wstring strFilter;
					BOOL bResult;
					pOldSchema->GetNextFilter( pos, strFilter, bResult );
					if ( bResult )
					{
						strFilter.insert(  0, 1,  L'.'  );
						RemoveFilter( strFilter );
					}
				}
			}
		}

		m_sSchemaURI = pszURI;
	}

	if ( CSchemaPtr pSchema = SchemaCache.Get( m_sSchemaURI.c_str() ) )
	{
		if ( pSchema->m_sHeaderTitle.empty() )
			m_sName = pSchema->m_sTitle;
		else
			m_sName = pSchema->m_sHeaderTitle;
	}
}

void CDownloadGroup::SetFolder(const wchar_t* pszFolder)
{
	m_sFolder = pszFolder;
}

void CDownloadGroup::SetDefaultFilters()
{
	if ( CSchemaPtr pSchema = SchemaCache.Get( m_sSchemaURI.c_str() ) )
	{
		for ( POSITION pos = pSchema->GetFilterIterator(); pos ; )
		{
			std::wstring strFilter;
			BOOL bResult;
			pSchema->GetNextFilter( pos, strFilter, bResult );
			if ( bResult )
			{
				strFilter.insert(  0, 1,  L'.'  );
				AddFilter( strFilter );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadGroup XML serialization

void CDownloadGroup::ToXML(tinyxml2::XMLElement* pNode) const
{
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sSchemaURI ); if ( !strVal.empty() ) (pNode)->SetAttribute( "schema", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sFolder ); if ( !strVal.empty() ) (pNode)->SetAttribute( "folder", strVal.c_str() ); };
	(pNode)->SetAttribute( "temporary", Conv::TriToStr( m_bTemporary ) );
	(pNode)->SetAttribute( "torrent", m_bTorrent != FALSE );
	(pNode)->SetAttribute( "remoteSelected", m_bRemoteSelected != FALSE );

	if ( ! m_pFilters.empty() )
	{
		tinyxml2::XMLElement* pFilters = (pNode)->InsertNewChildElement( "filters" );
		for ( POSITION pos = m_pFilters.GetHeadPosition() ; pos ; )
		{
			{ std::string strVal = Conv::Utf8( m_pFilters.GetNext( pos ) ); if ( !strVal.empty() ) ((pFilters)->InsertNewChildElement( "filter" ))->SetAttribute( "value", strVal.c_str() ); };
		}
	}

	if ( ! m_pDownloads.empty() )
	{
		tinyxml2::XMLElement* pDownloads = (pNode)->InsertNewChildElement( "downloads" );
		for ( POSITION pos = GetIterator() ; pos ; )
		{
			CDownload* pDownload = GetNext( pos );
			((pDownloads)->InsertNewChildElement( "download" ))->SetAttribute( "serial", (uint32_t)pDownload->m_nSerID );
		}
	}
}

bool CDownloadGroup::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_sSchemaURI = Conv::Wide( (pNode)->Attribute( "schema" ) );
	m_sFolder = Conv::Wide( (pNode)->Attribute( "folder" ) );

	for ( const tinyxml2::XMLElement* pFilters = pNode->FirstChildElement( "filters" ) ; pFilters ; pFilters = pFilters->NextSiblingElement( "filters" ) )
	{
		for ( const tinyxml2::XMLElement* pFilter = pFilters->FirstChildElement( "filter" ) ; pFilter ; pFilter = pFilter->NextSiblingElement( "filter" ) )
		{
			AddFilter( Conv::Wide( (pFilter)->Attribute( "value" ) ) );
		}
	}

	for ( const tinyxml2::XMLElement* pDownloads = pNode->FirstChildElement( "downloads" ) ; pDownloads ; pDownloads = pDownloads->NextSiblingElement( "downloads" ) )
	{
		for ( const tinyxml2::XMLElement* pDownload = pDownloads->FirstChildElement( "download" ) ; pDownload ; pDownload = pDownload->NextSiblingElement( "download" ) )
		{
			const uint32_t nDownload = (uint32_t)(uint32_t)(pDownload)->UnsignedAttribute( "serial" );
			if ( CDownload* pFound = Downloads.FindBySID( nDownload ) )
				Add( pFound );
		}
	}

	m_bTemporary = Conv::StrToTri( (pNode)->Attribute( "temporary" ), TRI_UNKNOWN );
	m_bTorrent = (pNode)->BoolAttribute( "torrent", false ) ? TRUE : FALSE;
	m_bRemoteSelected = (pNode)->BoolAttribute( "remoteSelected", true ) ? TRUE : FALSE;

	// Restore default folder for Torrents
	if ( CheckURI( m_sSchemaURI, CSchema::uriBitTorrent ) )
	{
		if ( m_sFolder.empty() || ! PathIsDirectory( m_sFolder.c_str() ) )
		{
			m_sFolder = Settings.Downloads.TorrentPath;
		}
	}

	SetSchema( m_sSchemaURI.c_str() );

	if ( pNode->Attribute( "image" ) != NULL )

	return true;
}

BOOL CDownloadGroup::IsTemporary()
{
	if ( m_bTemporary == TRI_FALSE )
	{
		BOOL bAllCompleted = TRUE;
		for ( POSITION pos = GetIterator() ; bAllCompleted && pos ; )
		{
			CDownload* pDownload = GetNext( pos );

			CQuickLock oLock( Transfers.m_pSection );
			if ( Downloads.Check( pDownload ) && ! pDownload->IsCompleted() )
				bAllCompleted = FALSE;
		}
		if ( bAllCompleted )
		{
			m_bTemporary = TRI_TRUE;
		}
	}
	return ( m_bTemporary == TRI_TRUE );
}
