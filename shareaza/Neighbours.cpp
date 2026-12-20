#include "StdAfx.h"
#include "Shareaza.h"
#include "Neighbours.h"
#include "EDNeighbour.h"
#include "EDPacket.h"
#include "GProfile.h"
#include "Network.h"


CNeighbours Neighbours;

CNeighbours::CNeighbours()
{
}

CNeighbours::~CNeighbours()
{
}

CString CNeighbours::GetName(const CNeighbour* pNeighbour) const
{
	if ( pNeighbour->m_nProtocol == PROTOCOL_G1 )
	{
		switch ( pNeighbour->m_nNodeType )
		{
		case ntNode:
			return LoadString( IDS_NEIGHBOUR_G1PEER );

		case ntHub:
			return LoadString( IDS_NEIGHBOUR_G1ULTRA );

		case ntLeaf:
			return LoadString( IDS_NEIGHBOUR_G1LEAF );
		}
	}
	else if ( pNeighbour->m_nProtocol == PROTOCOL_G2 )
	{
		switch ( pNeighbour->m_nNodeType )
		{
		case ntNode:
			return LoadString( IDS_NEIGHBOUR_G2PEER );

		case ntHub:
			return LoadString( IDS_NEIGHBOUR_G2HUB );

		case ntLeaf:
			return LoadString( IDS_NEIGHBOUR_G2LEAF );
		}
	}

	return protocolNames[ pNeighbour->m_nProtocol ];
}

CString CNeighbours::GetAgent(const CNeighbour* pNeighbour) const
{
	if ( pNeighbour->m_nProtocol == PROTOCOL_ED2K )
	{
		const CEDNeighbour* pED2K = static_cast< const CEDNeighbour* >( pNeighbour );

		if ( pED2K->m_nClientID )
			return LoadString( CEDPacket::IsLowID( pED2K->m_nClientID ) ?
				IDS_NEIGHBOUR_ED2K_LOWID : IDS_NEIGHBOUR_ED2K_HIGHID );
		else
			return LoadString( IDS_NEIGHBOUR_ED2K_SERVER );
	}

	return pNeighbour->m_sUserAgent;
}

CString CNeighbours::GetNick(const CNeighbour* pNeighbour) const
{
	return pNeighbour->m_pProfile ? pNeighbour->m_pProfile->GetNick() : pNeighbour->m_sServerName;
}

CString CNeighbours::GetNeighbourList(LPCTSTR szFormat) const
{
	CRazaSingleLock pLock( &Network.m_pSection );
	if ( ! pLock.Lock( 100 ) )
		return CString();

	CString strOutput;
	uint32_t tNow = GetTickCount();

	for ( POSITION pos = Neighbours.GetIterator() ; pos ; )
	{
		const CNeighbour* pNeighbour = Neighbours.GetNext( pos );

		if ( pNeighbour->m_nState == nrsConnected )
		{
			CString strNode;

			uint32_t nTime = ( tNow - pNeighbour->m_tConnected ) / 1000;

			strNode.Format( szFormat,
				(LPCTSTR)pNeighbour->m_sAddress, htons( pNeighbour->m_pHost.sin_port ),
				(LPCTSTR)pNeighbour->m_sAddress, htons( pNeighbour->m_pHost.sin_port ),
				nTime / 3600, ( nTime % 3600 ) / 60, nTime % 60,
				(LPCTSTR)Neighbours.GetName( pNeighbour ),
				(LPCTSTR)Neighbours.GetAgent( pNeighbour ),
				(LPCTSTR)pNeighbour->m_sAddress, htons( pNeighbour->m_pHost.sin_port ) );

			strOutput += strNode;
		}
	}

	return strOutput;
}
