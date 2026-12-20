#include "StdAfx.h"
#include "Shareaza.h"
#include "Network.h"
#include "Datagrams.h"
#include "G2Packet.h"
#include "CrawlSession.h"

#include "Neighbours.h"
#include "Neighbour.h"

CCrawlSession CrawlSession;


//////////////////////////////////////////////////////////////////////
// CCrawlSession construction

CCrawlSession::CCrawlSession()
{
	m_bActive = FALSE;
}

CCrawlSession::~CCrawlSession()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession clear

void CCrawlSession::Clear()
{
	for ( auto it = m_pNodes.begin() ; it != m_pNodes.end() ; ++it )
	{
		delete *it;
	}

	m_pNodes.clear();
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession bootstrap

void CCrawlSession::Bootstrap()
{
	CQuickLock oLock( Network.m_pSection );

	for ( POSITION pos = Neighbours.GetIterator() ; pos ; )
	{
		CNeighbour* pNeighbour = Neighbours.GetNext( pos );

		if ( pNeighbour->m_nNodeType != ntLeaf &&
			 pNeighbour->m_nProtocol == PROTOCOL_G2 )
		{
			SendCrawl( &pNeighbour->m_pHost );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession send a crawl request

void CCrawlSession::SendCrawl(SOCKADDR_IN* pHost)
{
	theApp.Message( MSG_DEBUG, _T("CRAWL: Crawling host %s"),
		(LPCTSTR)CString( inet_ntoa( pHost->sin_addr ) ) );

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_CRAWL_REQ, TRUE );
	pPacket->WritePacket( G2_PACKET_CRAWL_RLEAF, 0 );
	pPacket->WritePacket( G2_PACKET_CRAWL_RNAME, 0 );
	pPacket->WritePacket( G2_PACKET_CRAWL_RGPS, 0 );
	Datagrams.Send( pHost, pPacket );
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession counts

int32_t CCrawlSession::GetHubCount()
{
	int32_t nCount = 0;

	for ( auto it = m_pNodes.begin() ; it != m_pNodes.end() ; ++it )
	{
		CCrawlNode* pNode = *it;
		if ( pNode->m_nType == CCrawlNode::ntHub ) nCount ++;
	}

	return nCount;
}

int32_t CCrawlSession::GetLeafCount()
{
	int32_t nCount = 0;

	for ( auto it = m_pNodes.begin() ; it != m_pNodes.end() ; ++it )
	{
		CCrawlNode* pNode = *it;
		if ( pNode->m_nType == CCrawlNode::ntLeaf ) nCount ++;
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession run

void CCrawlSession::OnRun()
{
	if ( ! m_bActive ) return;

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	// 反向遍历: GetTailPosition()/GetPrev() 语义
	for ( auto it = std::prev( m_pNodes.end() ) ; ; --it )
	{
		CCrawlNode* pNode = *it;

		if ( pNode->m_nType == CCrawlNode::ntHub &&
			 pNode->m_tResponse == 0 &&
			 tNow - pNode->m_tCrawled >= 30 )
		{
			pNode->m_tCrawled = tNow;
			SendCrawl( &pNode->m_pHost );
			break;
		}

		if ( it == m_pNodes.begin() ) break;
	}
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession process a crawl reply

void CCrawlSession::OnCrawl(const SOCKADDR_IN* pHost, CG2Packet* pPacket)
{
	if ( ! m_bActive ) return;

	theApp.Message( MSG_DEBUG, _T("CRAWL: Response from %s"),
		(LPCTSTR)CString( inet_ntoa( pHost->sin_addr ) ) );

	CCrawlNode* pNode = Find( &pHost->sin_addr, TRUE );

	pNode->OnCrawl( this, pPacket );

	// pNode->Dump();
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession find a crawled node

CCrawlNode* CCrawlSession::Find(const IN_ADDR* pAddress, BOOL bCreate)
{
	// 反向遍历: GetTailPosition()/GetPrev() 语义
	if ( ! m_pNodes.empty() )
	{
		for ( auto it = std::prev( m_pNodes.end() ) ; ; --it )
		{
			CCrawlNode* pNode = *it;

			if ( pNode->m_pHost.sin_addr.S_un.S_addr == pAddress->S_un.S_addr )
			{
				return pNode;
			}

			if ( it == m_pNodes.begin() ) break;
		}
	}

	if ( ! bCreate ) return NULL;

	CCrawlNode* pNode = new CCrawlNode();
	m_pNodes.push_back( pNode );
	// Phase 4: POSITION hack - 保存最后插入的 iterator* 作为唯一标识
	auto pIt = new CListCompat<CCrawlNode*>::const_iterator( std::prev( m_pNodes.end() ) );
	pNode->m_nUnique = (POSITION)pIt;

	return pNode;
}


//////////////////////////////////////////////////////////////////////
// CCrawlNode construction

CCrawlNode::CCrawlNode()
{
	ZeroMemory( &m_pHost, sizeof(m_pHost) );

	m_nType			= ntUnknown;
	m_nLeaves		= 0;
	m_nLatitude		= 0;
	m_nLongitude	= 0;

	m_tDiscovered	= static_cast< uint32_t >( time( NULL ) );
	m_tCrawled		= 0;
	m_tResponse		= 0;
	m_nUnique		= NULL;
}

CCrawlNode::~CCrawlNode()
{
}

//////////////////////////////////////////////////////////////////////
// CCrawlNode process a crawl reply

void CCrawlNode::OnCrawl(CCrawlSession* pSession, CG2Packet* pPacket)
{
	BOOL bCompound;
	G2_PACKET nType;
	uint32_t nLength;

	m_tResponse = static_cast< uint32_t >( time( NULL ) );
	if ( m_tCrawled == 0 ) m_tCrawled = m_tResponse;

	while ( pPacket->ReadPacket( nType, nLength, &bCompound ) )
	{
		uint32_t nNext = pPacket->m_nPosition + nLength;

		switch ( nType )
		{
		case G2_PACKET_SELF:
			OnNode( pSession, pPacket, nLength, parseSelf );
			break;
		case G2_PACKET_NEIGHBOUR_HUB:
			OnNode( pSession, pPacket, nLength, parseHub );
			break;
		case G2_PACKET_NEIGHBOUR_LEAF:
			OnNode( pSession, pPacket, nLength, parseLeaf );
			break;
		}

		pPacket->m_nPosition = nNext;
	}
}

//////////////////////////////////////////////////////////////////////
// CCrawlNode process a crawl reply node

void CCrawlNode::OnNode(CCrawlSession* pSession, CG2Packet* pPacket, uint32_t /*nPacket*/, int32_t nType)
{
	SOCKADDR_IN pHost = { 0 };
	pHost.sin_family = PF_INET + 1;

	BOOL bHub = FALSE;
	int32_t nLeafs = 0;

	CString strNick;
	float nLatitude = 0;
	float nLongitude = 0;

	G2_PACKET nInnerType;
	uint32_t nLength;

	while ( pPacket->ReadPacket( nInnerType, nLength ) )
	{
		uint32_t nNext = pPacket->m_nPosition + nLength;

		if ( nInnerType == G2_PACKET_NODE_ADDRESS && nLength >= 6 )
		{
			pHost.sin_family = PF_INET;
			pHost.sin_addr.S_un.S_addr = pPacket->ReadLongLE();
			pHost.sin_port = htons( pPacket->ReadShortBE() );
		}
		else if ( nInnerType == G2_PACKET_HUB_STATUS && nLength >= 2 )
		{
			bHub = TRUE;
			nLeafs = (int32_t)pPacket->ReadShortBE();
		}
		else if ( nInnerType == G2_PACKET_NAME )
		{
			strNick = pPacket->ReadString( nLength );
		}
		else if ( nInnerType == G2_PACKET_GPS && nLength >= 4 )
		{
			uint32_t nGPS = pPacket->ReadLongBE();
			nLatitude	= (float)HIWORD( nGPS ) / 65535.0f * 180.0f - 90.0f;
			nLongitude	= (float)LOWORD( nGPS ) / 65535.0f * 360.0f - 180.0f;
		}

		pPacket->m_nPosition = nNext;
	}

	if ( pHost.sin_family != PF_INET ) return;

	if ( nType == parseSelf )
	{
		m_pHost			= pHost;
		m_nType			= bHub ? ntHub : ntLeaf;
		m_nLeaves		= nLeafs;
		m_sNick			= strNick;
		m_nLatitude		= nLatitude;
		m_nLongitude	= nLongitude;

		theApp.Message( MSG_DEBUG, _T("CRAWL: Found %s, %s(%i), \"%s\", lat: %.3f, lon: %.3f :"),
			(LPCTSTR)CString( inet_ntoa( pHost.sin_addr ) ), bHub ? _T("hub") : _T("leaf"),
			nLeafs, (LPCTSTR)strNick, double( nLatitude ), double( nLongitude ) );
	}
	else
	{
		CCrawlNode* pNode = pSession->Find( &pHost.sin_addr, TRUE );

		if ( pNode->m_tResponse == 0 )
		{
			pNode->m_pHost		= pHost;
			pNode->m_nType		= nType;
			pNode->m_nLeaves	= nLeafs;
			pNode->m_sNick		= strNick;
			pNode->m_nLatitude	= nLatitude;
			pNode->m_nLongitude	= nLongitude;
		}

		if ( std::find( m_pNeighbours.begin(), m_pNeighbours.end(), pNode ) == m_pNeighbours.end() )
		{
			m_pNeighbours.push_back( pNode );
		}

		theApp.Message( MSG_DEBUG, _T("CRAWL:    %s, %s(%i), \"%s\", lat: %.3f, lon: %.3f"),
			(LPCTSTR)CString( inet_ntoa( pHost.sin_addr ) ), bHub ? _T("hub") : _T("leaf"),
			nLeafs, (LPCTSTR)strNick, double( nLatitude ), double( nLongitude ) );
	}
}
