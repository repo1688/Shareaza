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
			return L"G1 Peer";

		case ntHub:
			return L"G1 Ultrapeer";

		case ntLeaf:
			return L"G1 Leaf";
		}
	}
	else if ( pNeighbour->m_nProtocol == PROTOCOL_G2 )
	{
		switch ( pNeighbour->m_nNodeType )
		{
		case ntNode:
			return L"G2 Peer";

		case ntHub:
			return L"G2 Hub";

		case ntLeaf:
			return L"G2 Leaf";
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
			return CEDPacket::IsLowID( pED2K->m_nClientID ) ?
				L"eDonkey (LowID)" : L"eDonkey (HighID)";
		else
			return L"eDonkey Server";
	}

	return pNeighbour->m_sUserAgent;
}

std::wstring CNeighbours::GetNick(const CNeighbour* pNeighbour) const
{
	return pNeighbour->m_pProfile ? pNeighbour->m_pProfile->GetNick() : pNeighbour->m_sServerName;
}

std::wstring CNeighbours::GetNeighbourList(const wchar_t* szFormat) const
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(100) ) )
		return std::wstring();

	std::wstring strOutput;
	uint64_t tNow = uv_hrtime();

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		const CNeighbour* pNeighbour = entry.second;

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
