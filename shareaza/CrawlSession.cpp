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
	m_bActive = false;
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
	std::lock_guard< decltype(Network.m_pSection) > oLock( Network.m_pSection );

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CNeighbour* pNeighbour = entry.second;

		if ( pNeighbour->m_nNodeType != ntLeaf &&
			 pNeighbour->m_nProtocol == PROTOCOL_G2 )
		{
			SendCrawl( &pNeighbour->m_pHost );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession send a crawl request

void CCrawlSession::SendCrawl(sockaddr_in* pHost)
{

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_CRAWL_REQ, true );
	pPacket->WritePacket( G2_PACKET_CRAWL_RLEAF, 0 );
	pPacket->WritePacket( G2_PACKET_CRAWL_RNAME, 0 );
	pPacket->WritePacket( G2_PACKET_CRAWL_RGPS, 0 );
	Datagrams.Send( pHost, pPacket );
}

//////////////////////////////////////////////////////////////////////
// CCrawlSession counts

//////////////////////////////////////////////////////////////////////
// CCrawlSession run

void CCrawlSession::OnRun()
{
	if ( ! m_bActive ) return;

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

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

void CCrawlSession::OnCrawl(const sockaddr_in* pHost, CG2Packet* pPacket)
{
	if ( ! m_bActive ) return;

	CCrawlNode* pNode = Find( &pHost->sin_addr, true );

	pNode->OnCrawl( this, pPacket );

}

//////////////////////////////////////////////////////////////////////
// CCrawlSession find a crawled node

CCrawlNode* CCrawlSession::Find(const in_addr* pAddress, bool bCreate)
{
	// 反向遍历: GetTailPosition()/GetPrev() 语义
	if ( ! m_pNodes.empty() )
	{
		for ( auto it = std::prev( m_pNodes.end() ) ; ; --it )
		{
			CCrawlNode* pNode = *it;

			if ( pNode->m_pHost.sin_addr.s_addr == pAddress->s_addr )
			{
				return pNode;
			}

			if ( it == m_pNodes.begin() ) break;
		}
	}

	if ( ! bCreate ) return nullptr;

	CCrawlNode* pNode = new CCrawlNode();
	m_pNodes.push_back( pNode );

	return pNode;
}

//////////////////////////////////////////////////////////////////////
// CCrawlNode construction

CCrawlNode::CCrawlNode()
{
	std::memset( &m_pHost, 0,  sizeof(m_pHost) );

	m_nType			= ntUnknown;
	m_nLeaves		= 0;

	m_tCrawled		= 0;
	m_tResponse		= 0;
}

CCrawlNode::~CCrawlNode()
{
}

//////////////////////////////////////////////////////////////////////
// CCrawlNode process a crawl reply

void CCrawlNode::OnCrawl(CCrawlSession* pSession, CG2Packet* pPacket)
{
	bool bCompound;
	G2_PACKET nType;
	uint32_t nLength;

	m_tResponse = static_cast< uint32_t >( time( nullptr ) );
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
	sockaddr_in pHost = { 0 };
	pHost.sin_family = PF_INET + 1;

	bool bHub = false;
	int32_t nLeafs = 0;

	std::wstring strNick;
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
			pHost.sin_addr.s_addr = pPacket->ReadLongLE();
			pHost.sin_port = htons( pPacket->ReadShortBE() );
		}
		else if ( nInnerType == G2_PACKET_HUB_STATUS && nLength >= 2 )
		{
			bHub = true;
			nLeafs = (int32_t)pPacket->ReadShortBE();
		}
		else if ( nInnerType == G2_PACKET_NAME )
		{
			strNick = pPacket->ReadString( nLength );
		}
		else if ( nInnerType == G2_PACKET_GPS && nLength >= 4 )
		{
			uint32_t nGPS = pPacket->ReadLongBE();
			nLatitude	= (float)( ( nGPS >> 16 ) & 0xFFFFu ) / 65535.0f * 180.0f - 90.0f;
			nLongitude	= (float)( nGPS & 0xFFFFu ) / 65535.0f * 360.0f - 180.0f;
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

	}
	else
	{
		CCrawlNode* pNode = pSession->Find( &pHost.sin_addr, true );

		if ( pNode->m_tResponse == 0 )
		{
			pNode->m_pHost		= pHost;
			pNode->m_nType		= nType;
			pNode->m_nLeaves	= nLeafs;
			pNode->m_sNick		= strNick;
		}

		if ( std::find( m_pNeighbours.begin(), m_pNeighbours.end(), pNode ) == m_pNeighbours.end() )
		{
			m_pNeighbours.push_back( pNode );
		}

	}
}
