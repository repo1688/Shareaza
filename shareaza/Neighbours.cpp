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

std::wstring CNeighbours::GetName(const CNeighbour* pNeighbour) const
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

std::wstring CNeighbours::GetAgent(const CNeighbour* pNeighbour) const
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

std::wstring CNeighbours::GetNick(const CNeighbour* pNeighbour) const
{
	return pNeighbour->m_pProfile ? pNeighbour->m_pProfile->GetNick() : pNeighbour->m_sServerName;
}

std::wstring CNeighbours::GetNeighbourList(const wchar_t* szFormat) const
{
	CRazaSingleLock pLock( &Network.m_pSection );
	if ( ! pLock.Lock( 100 ) )
		return std::wstring();

	std::wstring strOutput;
	uint64_t tNow = uv_hrtime();

	for ( POSITION pos = Neighbours.GetIterator() ; pos ; )
	{
		const CNeighbour* pNeighbour = Neighbours.GetNext( pos );

		if ( pNeighbour->m_nState == nrsConnected )
		{
			std::wstring strNode;

			uint32_t nTime = ( tNow - pNeighbour->m_tConnected ) / 1000000000ull;

			strNode.resize( 512 );
			int nWritten = _snwprintf_s( &strNode[ 0 ], strNode.size(), _TRUNCATE, szFormat,
				pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ),
				pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ),
				nTime / 3600, ( nTime % 3600 ) / 60, nTime % 60,
				Neighbours.GetName( pNeighbour ).c_str(),
				Neighbours.GetAgent( pNeighbour ).c_str(),
				pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ) );
			while ( nWritten == -1 )
			{
				strNode.resize( strNode.size() * 2 );
				nWritten = _snwprintf_s( &strNode[ 0 ], strNode.size(), _TRUNCATE, szFormat,
					pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ),
					pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ),
					nTime / 3600, ( nTime % 3600 ) / 60, nTime % 60,
					Neighbours.GetName( pNeighbour ).c_str(),
					Neighbours.GetAgent( pNeighbour ).c_str(),
					pNeighbour->m_sAddress.c_str(), htons( pNeighbour->m_pHost.sin_port ) );
			}
			strNode.resize( nWritten > 0 ? size_t( nWritten ) : 0 );

			strOutput += strNode;
		}
	}

	return strOutput;
}
