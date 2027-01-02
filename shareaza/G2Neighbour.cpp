#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Datagrams.h"
#include "G1Packet.h"
#include "G2Neighbour.h"
#include "G2Packet.h"
#include "GProfile.h"
#include "Handshakes.h"
#include "HostCache.h"
#include "HubHorizon.h"
#include "Library.h"
#include "LocalSearch.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHashTable.h"
#include "QueryHit.h"
#include "QuerySearch.h"
#include "RouteCache.h"
#include "SearchManager.h"
#include "Security.h"
#include "Uploads.h"
#include "VendorCache.h"
#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CG2Neighbour construction

CG2Neighbour::CG2Neighbour(CNeighbour* pBase) :
	CNeighbour( PROTOCOL_G2, pBase ),
	m_nLeafCount		( 0 ),
	m_nLeafLimit		( 0 ),
	m_bCachedKeys		( false ),
	m_pGUIDCache		( new CRouteCache() ),
	m_pHubGroup			( new CHubHorizonGroup() ),
	m_tLastRun			( 0 ),
	m_tAdjust			( 0 ),
	m_tLastPingIn			( 0 ),
	m_tLastPingOut			( 0 ),
	m_tLastRelayPingIn		( 0 ),
	m_tLastRelayPingOut		( 0 ),
	m_nCountRelayPingOut	( 0 ),
	m_tLastRelayedPingIn	( 0 ),
	m_tLastRelayedPingOut	( 0 ),
	m_tLastKHLOut		( 0 ),
	m_tLastLNIOut		( 0 ),
	m_nCountLNIIn		( 0 ),
	m_tLastHAWOut		( 0 ),
	m_tLastQueryIn		( 0 )
{

	SendStartups();
}

CG2Neighbour::~CG2Neighbour()
{
	delete m_pHubGroup;
	delete m_pGUIDCache;

	for ( auto it = m_pOutbound.begin(); it != m_pOutbound.end(); )
	{
		CG2Packet* pOutbound = *it++;
		pOutbound->Release();
	}
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour read and write events

bool CG2Neighbour::OnRead()
{
	CNeighbour::OnRead();

	return ProcessPackets();
}

bool CG2Neighbour::OnWrite()
{
	std::lock_guard< std::recursive_mutex > pOutputLockedSectionLock( *OutputSection() );
	CBuffer* pOutputLocked = GetOutput();

	CBuffer* pOutput = m_pZOutput ? m_pZOutput : (CBuffer*)pOutputLocked;

	while ( pOutput->m_nLength == 0 && m_nOutbound > 0 )
	{
		CG2Packet* pPacket = m_pOutbound.front();
		m_pOutbound.pop_front();
		m_nOutbound--;

		pPacket->ToBuffer( pOutput );
		pPacket->Release();

		CNeighbour::OnWrite();
	}

	CNeighbour::OnWrite();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour run event

bool CG2Neighbour::OnRun()
{
	if ( ! CNeighbour::OnRun() )
		return false;

	uint64_t tNow = uv_hrtime();

	// Check incoming LNI traffic
	if ( m_nCountLNIIn == 0 && tNow - m_tConnected > (uint64_t)Settings.Gnutella2.LNIPeriod * 3 * 1000000ull )
	{
		// No LNI packet was received during 3 periods (dead or anonymous host)
		Close( L"Closing connection to neighbour %s due to lack of traffic." );
		return false;
	}

	// Is it time to send TCP ping?
	if ( tNow - m_tLastPingOut >= (uint64_t)Settings.Gnutella2.PingRate * 1000000ull &&
	// But don't ping neighbour if we recently got any packets
		tNow - m_tLastPacket >= (uint64_t)Settings.Connection.TimeoutTraffic / 2 * 1000000ull )
	{
		Send( CG2Packet::New( G2_PACKET_PING ) );
		m_tLastPingOut = tNow;
	}

	// We are unsure in our UDP capabilities therefore
	// we perform limited "two hop" ping ourself using this neighbour
	if ( ( IsIPv6Host() ? Network.IsListeningIPv6() && Network.IsFirewalled(CHECK_UDP6)
		: Network.IsListening() && Network.IsFirewalled(CHECK_UDP) ) &&
		m_nCountRelayPingOut < 3 &&
		tNow - m_tLastRelayPingOut >= (uint64_t)Settings.Gnutella2.PingRate * 1000000ull )
	{
		CG2Packet* pPing = CG2Packet::New( G2_PACKET_PING, true );
		if ( IsIPv6Host() )
		{
			pPing->WritePacket( G2_PACKET_UDP, 24 );
			pPing->WriteLongLE( 0 );
			pPing->WriteShortBE( 0 );
			pPing->Write( &Network.m_pHostIPv6.sin6_addr, sizeof( in6_addr ) );
			pPing->WriteShortBE( htons( Network.m_pHostIPv6.sin6_port ) );
		}
		else
		{
			pPing->WritePacket( G2_PACKET_UDP, 6 );
			pPing->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
			pPing->WriteShortBE( htons( Network.m_pHost.sin_port ) );
		}
		Send( pPing );
		m_tLastRelayPingOut = tNow;
		m_nCountRelayPingOut++;
	}

	// Is it time to send LNI?
	if ( tNow - m_tLastLNIOut > (uint64_t)Settings.Gnutella2.LNIPeriod * 1000000ull )
	{
		SendLNI();
	}

	// Is it time to send KHL?
	if ( tNow - m_tLastKHLOut > (uint64_t)Settings.Gnutella2.KHLPeriod * ( Neighbours.IsG2Leaf() ? 3ull : 1ull ) * 1000000ull )
	{
		SendKHL();
	}

	// Is it time to send HAW?
	if ( tNow - m_tLastHAWOut > (uint64_t)Settings.Gnutella2.HAWPeriod * 1000000ull &&
		m_nNodeType == ntNode && ! Neighbours.IsG2Leaf() &&
		( Neighbours.IsG2Hub() || Neighbours.IsG2HubCapable() ) )
	{
		SendHAW();
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour send packet

bool CG2Neighbour::Send(CPacket* pPacket, bool bRelease, bool bBuffered)
{
	bool bSuccess = false;

	if ( m_nState >= nrsConnected && pPacket->m_nProtocol == PROTOCOL_G2 )
	{
		m_nOutputCount++;

		if ( bBuffered )
		{
			if ( m_nOutbound >= Settings.Gnutella1.PacketBufferSize )
			{
				CG2Packet* pRemove = m_pOutbound.back();
				m_pOutbound.pop_back();
				pRemove->Release();
				m_nOutbound--;
			}

			pPacket->AddRef();
			m_pOutbound.push_front( static_cast< CG2Packet* >( pPacket ) );
			m_nOutbound++;
		}
		else
		{
			if ( m_pZOutput )
				pPacket->ToBuffer( m_pZOutput );
			else
				Write( pPacket );
		}

		QueueRun();

		if ( IsIPv6Host() )
			pPacket->SmartDump( &m_pHostIPv6, false, true, (uintptr_t)this );
		else
			pPacket->SmartDump( &m_pHost, false, true, (uintptr_t)this );

		bSuccess = true;
	}

	if ( bRelease ) pPacket->Release();

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour startup events

void CG2Neighbour::SendStartups()
{
	CG2Packet* pPing = CG2Packet::New( G2_PACKET_PING, true );

	if ( Network.IsListening() )
	{
		if ( IsIPv6Host() )
		{
			pPing->WritePacket( G2_PACKET_UDP, 24 );
			pPing->WriteLongLE( 0 );
			pPing->WriteShortBE( 0 );
			pPing->Write( &Network.m_pHost.sin_addr, 16 );
			pPing->WriteShortBE( htons( Network.m_pHostIPv6.sin6_port ) );
		}
		else
		{
			pPing->WritePacket( G2_PACKET_UDP, 6 );
			pPing->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
			pPing->WriteShortBE( htons( Network.m_pHost.sin_port ) );
		}
	}

	Send( pPing, true, true );
	m_tLastPingOut = uv_hrtime();

	if ( IsIPv6Host() )
		Datagrams.Send( &m_pHostIPv6, CG2Packet::New( G2_PACKET_PING ) );
	else
		Datagrams.Send( &m_pHost, CG2Packet::New( G2_PACKET_PING ) );

	SendLNI();
	Send( CG2Packet::New( G2_PACKET_PROFILE_CHALLENGE ), true, true );
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour packet dispatch

bool CG2Neighbour::ProcessPackets()
{
	std::lock_guard< std::recursive_mutex > pInputLockedSectionLock( *InputSection() );
	CBuffer* pInputLocked = GetInput();

	CBuffer* pInput = m_pZInput ? m_pZInput : (CBuffer*)pInputLocked;

	return ProcessPackets( pInput );
}

bool CG2Neighbour::ProcessPackets(CBuffer* pInput)
{
	if ( ! pInput )
		return false;

	bool bSuccess = true;
	while ( bSuccess && pInput->m_nLength )
	{
		uint8_t nInput = *(pInput->m_pBuffer);

		if ( nInput == 0 )
		{
			pInput->Remove( 1 );
			continue;
		}

		uint8_t nLenLen	= ( nInput & 0xC0 ) >> 6;
		uint8_t nTypeLen	= ( nInput & 0x38 ) >> 3;
		uint8_t nFlags		= ( nInput & 0x07 );

		if ( pInput->m_nLength < nLenLen + nTypeLen + 2ul )
			break;

		uint32_t nLength = 0;

		if ( nFlags & G2_FLAG_BIG_ENDIAN )
		{
			uint8_t* pLenIn = pInput->m_pBuffer + 1;

			for ( uint8_t nIt = nLenLen ; nIt ; nIt-- )
			{
				nLength <<= 8;
				nLength |= *pLenIn++;
			}
		}
		else
		{
			uint8_t* pLenIn	= pInput->m_pBuffer + 1;
			uint8_t* pLenOut	= (uint8_t*)&nLength;
			for ( uint8_t nLenCnt = nLenLen ; nLenCnt-- ; )
				*pLenOut++ = *pLenIn++;
		}

		if ( nLength >= Settings.Gnutella.MaximumPacket )
		{
			Close( L"Neighbour %s forwarded a packet of excessive size, dropping connection." );
			return false;
		}

		if ( pInput->m_nLength < nLength + nLenLen + nTypeLen + 2ul )
			break;

		CG2Packet* pPacket = CG2Packet::New( pInput->m_pBuffer );

		try
		{
			bSuccess = OnPacket( pPacket );
		}
		catch ( const CRazaException& )
		{
			bSuccess = true;
		}

		pPacket->Release();

		pInput->Remove( nLength + nLenLen + nTypeLen + 2 );
	}

	if ( bSuccess )
		return true;

	Close( 0 );
	return false;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour packet handler

bool CG2Neighbour::OnPacket(CG2Packet* pPacket)
{
	m_nInputCount++;
	m_tLastPacket = uv_hrtime();

	if ( IsIPv6Host() )
		pPacket->SmartDump( &m_pHostIPv6, false, false, (uintptr_t)this );
	else
		pPacket->SmartDump( &m_pHost, false, false, (uintptr_t)this );

	if ( Network.RoutePacket( pPacket ) )
		return true;

	switch( pPacket->m_nType )
	{
	case G2_PACKET_PING:
		return OnPing( pPacket );
	case G2_PACKET_PONG:
		return OnPong( pPacket );
	case G2_PACKET_LNI:
		return OnLNI( pPacket );
	case G2_PACKET_KHL:
		return OnKHL( pPacket );
	case G2_PACKET_HAW:
		return OnHAW( pPacket );
	case G2_PACKET_QUERY:
		return OnQuery( pPacket );
	case G2_PACKET_QUERY_WRAP:
		// G2_PACKET_QUERY_WRAP deprecated and ignored
		break;
	case G2_PACKET_HIT:
		return OnCommonHit( pPacket );
	case G2_PACKET_HIT_WRAP:
		return OnCommonHit( pPacket );
	case G2_PACKET_QUERY_ACK:
		return OnQueryAck( pPacket );
	case G2_PACKET_QUERY_KEY_REQ:
		return OnQueryKeyReq( pPacket );
	case G2_PACKET_QUERY_KEY_ANS:
		return OnQueryKeyAns( pPacket );
	case G2_PACKET_QHT:
		return OnCommonQueryHash( pPacket );
	case G2_PACKET_PUSH:
		return OnPush( pPacket );
	case G2_PACKET_PROFILE_CHALLENGE:
		return OnProfileChallenge( pPacket );
	case G2_PACKET_PROFILE_DELIVERY:
		return OnProfileDelivery( pPacket );
	default:
		break;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour PING packet handler

bool CG2Neighbour::OnPing(CG2Packet* pPacket, bool bTCP)
{

	uint64_t tNow = uv_hrtime();
	bool bRelay = false;
	bool bUDP = false;
	in6_addr nAddressIPv6 = IN6ADDR_ANY_INIT;
	uint32_t nAddress = 0;
	uint16_t nPort = 0;

	if ( pPacket->m_bCompound )
	{
		G2_PACKET nType;
		uint32_t nLength;
		while ( pPacket->ReadPacket( nType, nLength ) )
		{
			uint32_t nNext = pPacket->m_nPosition + nLength;
			if ( nType == G2_PACKET_UDP )
			{
				if ( nLength == 6 || nLength == 6 + 18 )
				{
					nAddress	= pPacket->ReadLongLE();
					nPort		= pPacket->ReadShortBE();
					bUDP = true;
				}
				if ( nLength == 18 || nLength == 6 + 18 )
				{
					pPacket->Read( &nAddressIPv6, 16 );
					nPort		= pPacket->ReadShortBE();
					bUDP = true;
				}
			}
			else if ( nType == G2_PACKET_RELAY )
			{
				bRelay = true;
			}
			pPacket->m_nPosition = nNext;
		}
	}

	if ( ! bUDP )
	{
		if ( ! bRelay )
		{
			// This is a direct ping packet
			if ( tNow - m_tLastPingIn < (uint64_t)Settings.Gnutella1.PingFlood * 1000000ull )
				// We are flooded
				return true;
			m_tLastPingIn = tNow;
			if ( bTCP )
				Send( CG2Packet::New( G2_PACKET_PONG ) );
			else
			{
				if ( IsIPv6Host() )
					Datagrams.Send( &m_pHostIPv6, CG2Packet::New( G2_PACKET_PONG ) );
				else
					Datagrams.Send( &m_pHost, CG2Packet::New( G2_PACKET_PONG ) );
			}
			return true;
		}
		else
		{
			// This is a "/PI/RELAY without /PI/UDP" error packet
			return true;
		}
	}
	else if ( nAddress && ( ! nPort ||
		 Network.IsFirewalledAddress( (in_addr*)&nAddress ) ||
		 Network.IsReserved( (in_addr*)&nAddress ) ||
		 Security.IsDenied( (in_addr*)&nAddress ) ) )
	{
		// Invalid /PI/UDP address
		return true;
	}
	else if ( ( !nAddress ) && ( ! nPort ||
		 Network.IsFirewalledAddress( &nAddressIPv6 ) ||
		 Network.IsReserved( &nAddressIPv6 ) ||
		 Security.IsDenied( &nAddressIPv6 ) ) )
	{
		// Invalid /PI/UDP address
		return true;
	}
	else if ( bRelay && bTCP )
	{
		// This is a TCP relayed ping packet
		if ( tNow - m_tLastRelayedPingIn < (uint64_t)Settings.Gnutella1.PingFlood * 1000000ull )
			// We are flooded
			return true;
		m_tLastRelayedPingIn = tNow;

		CG2Packet* pPong = CG2Packet::New( G2_PACKET_PONG, true );
		pPong->WritePacket( G2_PACKET_RELAY, 0 );
		
		if ( nAddress )
			Datagrams.Send( (in_addr*)&nAddress, nPort, pPong );
		else
			Datagrams.Send( &nAddressIPv6, nPort, pPong );

		return true;
	}
	else if ( ! bRelay && bTCP )
	{
		// This is a TCP relayed ping request packet
		if ( tNow - m_tLastRelayPingIn < (uint64_t)Settings.Gnutella1.PingFlood * 1000000ull )
			// We are flooded
			return true;
		m_tLastRelayPingIn = tNow;

		uint8_t* pRelay = pPacket->WriteGetPointer( 7, 0 );
		if ( pRelay == nullptr )
		{
			return true;
		}

		*pRelay++ = 0x60;
		*pRelay++ = 0;
		*pRelay++ = 'R'; *pRelay++ = 'E'; *pRelay++ = 'L';
		*pRelay++ = 'A'; *pRelay++ = 'Y';

		std::vector< CG2Neighbour* > pG2Nodes;

		for ( const auto& entry : Neighbours.GetIndex() )
		{
			CNeighbour* pNeighbour = entry.second;
			if ( pNeighbour->m_nProtocol == PROTOCOL_G2 )
			{
				CG2Neighbour* pNeighbour2 = static_cast< CG2Neighbour* >( pNeighbour );
				if ( pNeighbour2->m_nState == nrsConnected &&
					 pNeighbour2 != this &&
					 !pNeighbour2->m_bFirewalled &&
					 tNow - pNeighbour2->m_tLastRelayedPingOut >= (uint64_t)Settings.Gnutella2.PingRate * 1000000ull )
				{
					pG2Nodes.push_back(  pNeighbour2 );
				}
			}
		}

		int32_t nRelayTo = Settings.Gnutella2.PingRelayLimit;

		intptr_t nCount = pG2Nodes.size();

		for ( intptr_t nCur( 0 ) ; nCur < nCount && nCur < nRelayTo ; ++nCur )
		{
			intptr_t nRand( (intptr_t)GetRandomNum( 0, pG2Nodes.size() - 1 ) );

			CG2Neighbour* pNeighbour( pG2Nodes[nRand] );
			pNeighbour->Send( pPacket, false );
			pNeighbour->m_tLastRelayedPingOut = tNow;
			pG2Nodes.erase( pG2Nodes.begin() + nRand );
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour PONG packet handler

bool CG2Neighbour::OnPong(CG2Packet* pPacket, bool bTCP)
{

	bool bRelayed = false;
	if ( pPacket->m_bCompound )
	{
		G2_PACKET nType;
		uint32_t nLength;
		while ( pPacket->ReadPacket( nType, nLength ) )
		{
			uint32_t nOffset = pPacket->m_nPosition + nLength;
			if ( nType == G2_PACKET_RELAY )
				bRelayed = true;
			pPacket->m_nPosition = nOffset;
		}
	}

	if ( bRelayed && ! bTCP && ( IsIPv6Host() ? ! Network.IsConnectedTo( &m_pHostIPv6.sin6_addr ) : ! Network.IsConnectedTo( &m_pHost.sin_addr ) ) )
		IsIPv6Host() ? Datagrams.SetStableIPv6() : Datagrams.SetStable();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour LOCAL NODE INFO : send

void CG2Neighbour::SendLNI()
{
	Send( CreateLNIPacket( this ), true, false );

	m_tLastLNIOut = uv_hrtime();
}

CG2Packet* CG2Neighbour::CreateLNIPacket(CG2Neighbour* pOwner)
{
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_LNI, true );

	uint64_t nMyVolume = 0;
	uint32_t nMyFiles = 0;
	LibraryMaps.GetStatistics( &nMyFiles, &nMyVolume );

	uint16_t nLeafs = 0;

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CNeighbour* pNeighbour = entry.second;

		if (	pNeighbour != pOwner &&
				pNeighbour->m_nState == nrsConnected &&
				pNeighbour->m_nNodeType == ntLeaf )
		{
			nMyFiles += pNeighbour->m_nFileCount;
			nMyVolume += pNeighbour->m_nFileVolume;
			nLeafs++;
		}
	}

	if ( pOwner->IsIPv6Host() )
	{
		pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 22 );
		pPacket->WriteLongLE( 0 );
		pPacket->WriteShortBE( 0 );
		pPacket->Write( &Network.m_pHostIPv6.sin6_addr, sizeof( in6_addr ) );
		pPacket->WriteShortBE( htons( Network.m_pHostIPv6.sin6_port ) );
	}
	else
	{
		pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 6 );
		pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
		pPacket->WriteShortBE( htons( Network.m_pHost.sin_port ) );
	}

	pPacket->WritePacket( G2_PACKET_NODE_GUID, 16 );
	pPacket->Write( Hashes::Guid( MyProfile.oGUID ) );

	pPacket->WritePacket( G2_PACKET_VENDOR, 4 );
	pPacket->WriteString( VENDOR_CODE, false );

	pPacket->WritePacket( G2_PACKET_LIBRARY_STATUS, 8 );
	pPacket->WriteLongBE( (uint32_t)nMyFiles );
	pPacket->WriteLongBE( (uint32_t)nMyVolume );
	if ( pOwner->IsIPv6Host() ? Network.IsFirewalled( CHECK_UDP6 ) : Network.IsFirewalled())
	{
		pPacket->WritePacket( G2_PACKET_FW, 0 );
	}

	if ( ! Neighbours.IsG2Leaf() )
	{
		pPacket->WritePacket( G2_PACKET_HUB_STATUS, 4 );
		pPacket->WriteShortBE( nLeafs );
		pPacket->WriteShortBE( uint16_t( Settings.Gnutella2.NumLeafs ) );

		pPacket->WritePacket( G2_PACKET_QUERY_KEY, 0 );
	}

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour LOCAL NODE INFO : receive

bool CG2Neighbour::OnLNI(CG2Packet* pPacket)
{
	if ( ! pPacket->m_bCompound ) return true;

	m_nCountLNIIn ++;

	G2_PACKET nType;
	uint32_t nLength;
	m_bFirewalled = false; // Node may report /LNI/FW flag initially and later discover firewall status and not send it.

	m_nLeafCount = 0;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nNext = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_NODE_ADDRESS )
		{
			if ( nLength == 6 || nLength == 6 + 18 )
			{
				uint32_t nAddress = pPacket->ReadLongLE();
				uint16_t nPort = pPacket->ReadShortBE();
				if ( nPort && nAddress ) // skip 0.0.0.0:0
				{

					if ( !m_bInitiated ) // We know incoming port if we initiated connection
						m_pHost.sin_port = htons( nPort );
				}
			}

			if ( nLength == 18 || nLength == 6 + 18 ) // IPv6
			{
				in6_addr nAddress = {};
				pPacket->Read( &nAddress, sizeof( nAddress ) );
				uint16_t nPort = pPacket->ReadShortBE();
				if ( nPort && ! IN6_IS_ADDR_UNSPECIFIED( &nAddress ) ) // skip [::]:0
				{

					if ( !m_bInitiated ) // We know incoming port if we initiated connection
						m_pHostIPv6.sin6_port = htons( nPort );
				}
			}
		}
		else if ( nType == G2_PACKET_NODE_GUID && nLength >= 16 )
		{
			pPacket->Read( m_oGUID );
		}
		else if ( nType == G2_PACKET_VENDOR && nLength >= 4 )
		{
			char szVendor[5] = { 0, 0, 0, 0, 0 };
			pPacket->Read( szVendor, 4 );
			m_pVendor = VendorCache.Lookup( szVendor );
		}
		else if ( nType == G2_PACKET_LIBRARY_STATUS && nLength >= 8 )
		{
			m_nFileCount	= pPacket->ReadLongBE();
			m_nFileVolume	= pPacket->ReadLongBE();
		}
		else if ( nType == G2_PACKET_HUB_STATUS && nLength >= 2 )
		{
			m_nLeafCount = pPacket->ReadShortBE();
			if ( nLength >= 4 )
				m_nLeafLimit = pPacket->ReadShortBE();
		}
		else if ( nType == G2_PACKET_FW && nLength == 0 )
		{
			std::wstring sAddress;
			uint16_t nPort;

			if ( IsIPv6Host() )
			{
				sAddress = IPv6ToString( &m_pHostIPv6.sin6_addr );
				nPort = htons( m_pHostIPv6.sin6_port );
			}
			else
			{
				sAddress = WideFromAscii( inet_ntoa( m_pHost.sin_addr  ) );
				nPort = htons( m_pHost.sin_port );
			}

			m_bFirewalled = true;
		}
		else if ( nType == G2_PACKET_QUERY_KEY )
		{
			m_bCachedKeys = true;
		}

		pPacket->m_nPosition = nNext;
	}

	if ( m_pVendor != nullptr && m_nNodeType != ntLeaf )
	{
		if ( IsIPv6Host() )
			HostCache.Gnutella2.AddIPv6( &m_pHostIPv6.sin6_addr, htons( m_pHostIPv6.sin6_port ),
				nullptr, 0, m_pVendor->m_sCode.c_str() );
		else
			HostCache.Gnutella2.Add( &m_pHost.sin_addr, htons( m_pHost.sin_port ),
				nullptr, 0, m_pVendor->m_sCode.c_str() );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour KNOWN HUB LIST : send

void CG2Neighbour::SendKHL()
{
	Send( CreateKHLPacket( this ), true, true );

	m_tLastKHLOut = uv_hrtime();
}

CG2Packet* CG2Neighbour::CreateKHLPacket(CG2Neighbour* pOwner)
{
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_KHL, true );
	int32_t nCount = Settings.Gnutella2.KHLHubCount;
	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	bool bForIPv6Neighbour = pOwner->IsIPv6Host();

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CG2Neighbour* pNeighbour = (CG2Neighbour*)entry.second;

		bool bIPv6Neighbour = pNeighbour->IsIPv6Host();

		if (	pNeighbour != pOwner &&
				bIPv6Neighbour == bForIPv6Neighbour &&
				pNeighbour->m_nProtocol == PROTOCOL_G2 &&
				pNeighbour->m_nState == nrsConnected &&
				pNeighbour->m_nNodeType != ntLeaf &&
				! Network.IsSelfIP( pNeighbour->m_pHost.sin_addr ) )
		{
			if ( pNeighbour->m_pVendor && pNeighbour->m_pVendor->m_sCode.length() == 4 )
			{
				pPacket->WritePacket( G2_PACKET_NEIGHBOUR_HUB, bIPv6Neighbour ? 16 + 18 : 16 + 6, true );	// 4
				pPacket->WritePacket( G2_PACKET_HUB_STATUS, 4 );				// 4
				pPacket->WriteShortBE( (uint16_t)pNeighbour->m_nLeafCount );		// 2
				pPacket->WriteShortBE( (uint16_t)pNeighbour->m_nLeafLimit );		// 2
				pPacket->WritePacket( G2_PACKET_VENDOR, 4 );					// 3
				pPacket->WriteString( pNeighbour->m_pVendor->m_sCode.c_str() );			// 5
			}
			else
			{
				pPacket->WritePacket( G2_PACKET_NEIGHBOUR_HUB, bIPv6Neighbour ? 9 + 18 : 9 + 6, true );	// 4
				pPacket->WritePacket( G2_PACKET_HUB_STATUS, 4 );				// 4
				pPacket->WriteShortBE( (uint16_t)pNeighbour->m_nLeafCount );		// 2
				pPacket->WriteShortBE( (uint16_t)pNeighbour->m_nLeafLimit );		// 2
				pPacket->WriteByte( 0 );										// 1
			}

			if ( bIPv6Neighbour )
			{			
				pPacket->Write( &pNeighbour->m_pHostIPv6.sin6_addr, sizeof( in6_addr ) );	// 16
				pPacket->WriteShortBE( htons( pNeighbour->m_pHostIPv6.sin6_port ) );		// 2
			}
			else
			{
				pPacket->WriteLongLE( pNeighbour->m_pHost.sin_addr.s_addr );	// 4
				pPacket->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );		// 2
			}
		}
	}

	pPacket->WritePacket( G2_PACKET_TIMESTAMP, 4 );
	pPacket->WriteLongBE( tNow );

	std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );

	for ( CHostCacheIterator i = HostCache.Gnutella2.Begin() ;
		i != HostCache.Gnutella2.End() && nCount > 0; ++i )
	{
		CHostCacheHostPtr pHost = (*i);
			
		bool bIPv6Host = pHost->IsIPv6Host();

		if (	bIPv6Host == bForIPv6Neighbour &&
				pHost->CanQuote( tNow ) &&
				bIPv6Host ?
					( Neighbours.Get( pHost->m_pAddressIPv6 ) == nullptr &&
					! Network.IsSelfIP( pHost->m_pAddressIPv6 ) &&
					Network.IsValidAddressFor( &pOwner->m_pHostIPv6.sin6_addr , &pHost->m_pAddressIPv6 ) )
				:
					( Neighbours.Get( pHost->m_pAddress ) == nullptr &&
					! Network.IsSelfIP( pHost->m_pAddress ) &&
					Network.IsValidAddressFor( &pOwner->m_pHost.sin_addr , &pHost->m_pAddress ) ) )
		{
			int32_t nAddressInfoLength = 4 + 2 + 4;

			if ( bIPv6Host )
				nAddressInfoLength = 16 + 2 + 4;

			int32_t nLength = nAddressInfoLength;

			if ( pHost->m_pVendor && pHost->m_pVendor->m_sCode.length() == 4 )
				nLength += 7;
			if ( pOwner && pOwner->m_nNodeType == ntLeaf && pHost->m_nKeyValue != 0 && pHost->m_nKeyHost == Network.m_pHost.sin_addr.s_addr )
				nLength += 8;
			if ( nLength > nAddressInfoLength )
				nLength ++;

			pPacket->WritePacket( G2_PACKET_CACHED_HUB, nLength, nLength > nAddressInfoLength );

			if ( pHost->m_pVendor && pHost->m_pVendor->m_sCode.length() == 4 )
			{
				pPacket->WritePacket( G2_PACKET_VENDOR, 4 );				// 3
				pPacket->WriteString( pHost->m_pVendor->m_sCode.c_str(), false );	// 4
			}

			if ( pOwner && pOwner->m_nNodeType == ntLeaf && pHost->m_nKeyValue != 0 && pHost->m_nKeyHost == Network.m_pHost.sin_addr.s_addr )
			{
				pPacket->WritePacket( G2_PACKET_QUERY_KEY, 4 );				// 4
				pPacket->WriteLongBE( pHost->m_nKeyValue );					// 4
			}

			if ( nLength > nAddressInfoLength ) pPacket->WriteByte( 0 );	// 1

			if ( bIPv6Host )
				pPacket->Write( &pHost->m_pAddressIPv6, sizeof( in6_addr ) ); // 16
			else
				pPacket->WriteLongLE( pHost->m_pAddress.s_addr );		  // 4

			pPacket->WriteShortBE( pHost->m_nPort );					// 2
			pPacket->WriteLongBE( pHost->Seen() );						// 4

			nCount--;
		}
	}

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour KNOWN HUB LIST : receive

bool CG2Neighbour::OnKHL(CG2Packet* pPacket)
{
	if ( IsIPv6Host() )
		return ParseKHLPacket( pPacket, (sockaddr *) &m_pHostIPv6 );
	else
		return ParseKHLPacket( pPacket, (sockaddr *) &m_pHost );
}

bool CG2Neighbour::ParseKHLPacket(CG2Packet* pPacket, const sockaddr* pHost)
{
	bool			bInvalid = false;
	sockaddr_in6*	pHostIPv6 = nullptr;
	sockaddr_in*	pHostIPv4 = nullptr;

	if ( pHost->sa_family == AF_INET6 )
		pHostIPv6 = (sockaddr_in6*) pHost;
	else
	{
		assert( pHost->sa_family == AF_INET );
		pHostIPv4 = (sockaddr_in*) pHost;
	}

	CNeighbour* pNeighbour = nullptr;
	if ( pHostIPv6 )
		pNeighbour = Neighbours.Get( pHostIPv6->sin6_addr );
	else
		pNeighbour = Neighbours.Get( pHostIPv4->sin_addr );

	CG2Neighbour* pOwner = ( pNeighbour && pNeighbour->m_nProtocol == PROTOCOL_G2 ) ?
		static_cast< CG2Neighbour* >( pNeighbour ) : nullptr;

	if ( pPacket->m_bCompound )
	{
		G2_PACKET nType, nInnerType;
		uint32_t nLength, nInner;
		bool bCompound;
		int32_t tAdjust = ( pOwner ) ? pOwner->m_tAdjust : 0;
		uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

		if ( pOwner && pOwner->m_pHubGroup ) pOwner->m_pHubGroup->Clear();

		while ( pPacket->ReadPacket( nType, nLength, &bCompound ) )
		{
			uint32_t nNext = pPacket->m_nPosition + nLength;

			if (	nType == G2_PACKET_NEIGHBOUR_HUB ||
					nType == G2_PACKET_CACHED_HUB )
			{
				in6_addr nAddressIPv6 = IN6ADDR_ANY_INIT;
				uint32_t nAddress = 0, nKey = 0, tSeen = tNow;
				uint16_t nPort = 0, nLeafs = 0, nLeafLimit = 0;
				std::wstring strVendor;
				//Hashes::Guid oNodeID;
				//DWORD nFileCount = 0, nFileVolume = 0;

				if ( bCompound || nType == G2_PACKET_NEIGHBOUR_HUB )
				{
					while ( pPacket->m_nPosition < nNext && pPacket->ReadPacket( nInnerType, nInner ) )
					{
						uint32_t nNextX = pPacket->m_nPosition + nInner;

						if ( nInnerType == G2_PACKET_NODE_ADDRESS && nInner == 6  ) // IPv4
						{
							nAddress = pPacket->ReadLongLE();
							nPort = pPacket->ReadShortBE();
						}
						else if ( nInnerType == G2_PACKET_NODE_ADDRESS && nInner == 18 ) //IPv6
						{
							pPacket->Read( &nAddressIPv6, sizeof( in6_addr ) );
							nPort = pPacket->ReadShortBE();
						}
						else if ( nInnerType == G2_PACKET_NODE_ADDRESS && nInner == 22 ) //IPv4 + IPv6
						{
							nAddress = pPacket->ReadLongLE();
							nPort = pPacket->ReadShortBE();
							pPacket->Read( &nAddressIPv6, sizeof( in6_addr ) );
							nPort = pPacket->ReadShortBE();
						}
						else if ( nInnerType == G2_PACKET_VENDOR && nInner >= 4 )
						{
							strVendor = pPacket->ReadString( 4 );
						}
						else if ( nInnerType == G2_PACKET_QUERY_KEY && nInner >= 4 )
						{
							nKey = pPacket->ReadLongBE();
							if ( pOwner ) pOwner->m_bCachedKeys = true;
						}
						else if ( nInnerType == G2_PACKET_TIMESTAMP && nInner >= 4 )
						{
							tSeen = pPacket->ReadLongBE() + tAdjust;
						}
						else if ( nInnerType == G2_PACKET_HUB_STATUS && nInner >= 2 )
						{
							nLeafs = pPacket->ReadShortBE();
							if ( nInner >= 4 )
								nLeafLimit = pPacket->ReadShortBE();
						}
						else if ( nInnerType == G2_PACKET_NODE_GUID && nInner >= 16 )
						{
							// Used by Morpheus
						}
						else if ( nInnerType == G2_PACKET_LIBRARY_STATUS && nInner >= 8 )
						{
							// Used by Morpheus
						}
						else
							bInvalid = true;

						pPacket->m_nPosition = nNextX;
					}

					nLength = nNext - pPacket->m_nPosition;
				}

				//      IPv4p     ||   IPv4p + tSeen  ||     IPv4p + IPv6  ||   
				if ( nLength == 6 || nLength == 6 + 4 || nLength == 6 + 18 ||
				//	 IPv4p + tSeen + IPv6 || IPv4p + tSeen + IPv6p + tSeen
					nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 )
				{
					nAddress = pPacket->ReadLongLE();
					nPort = pPacket->ReadShortBE();
					if ( nLength == 6 + 4 || nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 ) 
						tSeen = pPacket->ReadLongBE() + tAdjust;
				}

				//      IPv6p      ||    IPv6p + tSeen   ||    IPv4p + IPv6p    ||
				if( nLength == 18 || nLength == 18 + 4 || nLength == 6 + 18 ||
				//  IPv4p + tSeen + IPv6p || IPv4p + tSeen + IPv6p + tSeen
					nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 )
				{
					pPacket->Read( &nAddressIPv6, sizeof( in6_addr ) );
					nPort = pPacket->ReadShortBE();
					if ( nLength == 18 + 4 || nLength == 6 + 4 + 18 + 4 ) tSeen = pPacket->ReadLongBE() + tAdjust;
				}

				if ( nPort &&
					( pHostIPv6 ? ! Security.IsDeniedComplexCheck( &nAddressIPv6, &pHostIPv6->sin6_addr )
					: ! Security.IsDeniedComplexCheck( (in_addr*)&nAddress, &pHostIPv4->sin_addr ) ) )
				{
					std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );
					CHostCacheHostPtr pCached = nullptr;
					if ( pHostIPv6 )
						pCached = HostCache.Gnutella2.AddIPv6(
							&nAddressIPv6, nPort, &pHostIPv6->sin6_addr, tSeen, strVendor.c_str() );
					else if ( pHostIPv4 )
						pCached = HostCache.Gnutella2.Add(
							(in_addr*)&nAddress, nPort, &pHostIPv4->sin_addr, tSeen, strVendor.c_str() );

					if ( pCached != nullptr )
					{
						if ( nLeafs ) pCached->m_nUserCount = nLeafs;			// Hack
						if ( nLeafLimit ) pCached->m_nUserLimit = nLeafLimit;	// Hack
						if ( pOwner && pOwner->m_nNodeType == ntHub )
						{
							if ( pCached->m_nKeyValue == 0 ||
								( pCached->m_nKeyHost != Network.m_pHost.sin_addr.s_addr
								&& ! IN6_ARE_ADDR_EQUAL( &pCached->m_nKeyHostIPv6, &Network.m_pHostIPv6.sin6_addr ) ) )
							{
								if ( pOwner->IsIPv6Host() )
									pCached->SetKeyIPv6( nKey, &(pOwner->m_pHostIPv6.sin6_addr) );
								else
									pCached->SetKey( nKey, &(pOwner->m_pHost.sin_addr) );
							}
						}
					}

					if ( nType == G2_PACKET_NEIGHBOUR_HUB )
					{
						if ( pOwner )
						{
							if ( pOwner->m_pHubGroup )
								pOwner->m_pHubGroup->Add( (in_addr*)&nAddress, nPort );
						}
					}

					HostCache.Gnutella2.m_nCookie++;
				}
			}
			else if ( nType == G2_PACKET_TIMESTAMP && nLength >= 4 )
			{
				tAdjust = (int32_t)tNow - (int32_t)pPacket->ReadLongBE();
			}
			else if ( nType == G2_PACKET_YOURIP && nLength == sizeof( in_addr ) )
			{
				in_addr pMyAddress;
				pMyAddress.s_addr = pPacket->ReadLongLE();
				if ( pHostIPv4 )
					Network.AcquireLocalAddress( pMyAddress, 0, &pHostIPv4->sin_addr );
			}
			else if ( nType == G2_PACKET_YOURIP && nLength == sizeof( in6_addr ) )
			{
				in6_addr pMyAddress;
				pPacket->Read( &pMyAddress, sizeof( in6_addr ) );
				if ( pHostIPv6 )
					Network.AcquireLocalAddress( pMyAddress, 0, &pHostIPv6->sin6_addr );
			}
			else
				bInvalid = true;

			pPacket->m_nPosition = nNext;
		}

		if ( pOwner ) pOwner->m_tAdjust = tAdjust;

		bInvalid = bInvalid || ( pPacket->GetRemaining() != 0 );
	}
	else
		bInvalid = true;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour HUB ADVERTISEMENT WALKER : send

void CG2Neighbour::SendHAW()
{
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_HAW, true );

	uint16_t nLeafs = 0;
	Hashes::Guid oGUID;

	Network.CreateID( oGUID );

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CNeighbour* pNeighbour = entry.second;

		if (	pNeighbour != this &&
				pNeighbour->m_nState == nrsConnected &&
				pNeighbour->m_nNodeType == ntLeaf )
		{
			nLeafs++;
		}
	}

	if ( IsIPv6Host() )
	{
		pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 24 );
		pPacket->WriteLongLE( 0 );
		pPacket->WriteShortBE( 0 );
		pPacket->Write( &Network.m_pHostIPv6.sin6_addr, 16 );
		pPacket->WriteShortBE( htons( Network.m_pHostIPv6.sin6_port ) );
	}
	else
	{
		pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 6 );
		pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
		pPacket->WriteShortBE( htons( Network.m_pHost.sin_port ) );
	}

	pPacket->WritePacket( G2_PACKET_HUB_STATUS, 2 );
	pPacket->WriteShortBE( nLeafs );

	pPacket->WritePacket( G2_PACKET_VENDOR, 4 );
	pPacket->WriteString( VENDOR_CODE );	// 5 bytes

	pPacket->WriteByte( 100 );	// TTL
	pPacket->WriteByte( 0 );	// Hops
	pPacket->Write( oGUID );

	Send( pPacket, true, true );

	m_pGUIDCache->Add( oGUID, this );

	m_tLastHAWOut = uv_hrtime();
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour HUB ADVERTISEMENT WALKER : receive

bool CG2Neighbour::OnHAW(CG2Packet* pPacket)
{
	if ( ! pPacket->m_bCompound ) return true;

	std::wstring strVendor;
	G2_PACKET nType;
	uint32_t nLength;

	in6_addr nAddressIPv6 = IN6ADDR_ANY_INIT;
	uint16_t nPortIPv6	= 0;
	uint32_t nAddress	= 0;
	uint16_t nPort		= 0;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nNext = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_VENDOR && nLength >= 4 )
		{
			strVendor = pPacket->ReadString( 4 );
		}
		else if ( nType == G2_PACKET_NODE_ADDRESS )
		{
			if ( nLength == 6 || nLength == 6 + 18 )
			{
				nAddress	= pPacket->ReadLongLE();
				nPort		= pPacket->ReadShortBE();
			}

			if ( nLength == 18 || nLength == 6 + 18 )
			{
				pPacket->Read( &nAddressIPv6, sizeof( nAddressIPv6 ) );
				nPortIPv6	= pPacket->ReadShortBE();
			}
		}

		pPacket->m_nPosition = nNext;
	}

	if ( pPacket->GetRemaining() < 2 + 16 ) return true;

	if ( nAddress )
	{
		if ( ! nPort ||
			Security.IsDeniedComplexCheck( (in_addr*)&nAddress, &m_pHost.sin_addr ) ) return true;
	}
	
	if ( ! IN6_IS_ADDR_UNSPECIFIED( &nAddressIPv6 ) )
	{
		if ( ! nPortIPv6 ||
			Security.IsDeniedComplexCheck( &nAddressIPv6, &m_pHostIPv6.sin6_addr ) ) return true;
	}

	if ( IN6_IS_ADDR_UNSPECIFIED( &nAddressIPv6 ) && ! nAddress )
		return true;

	uint8_t* pPtr	= pPacket->m_pBuffer + pPacket->m_nPosition;
	uint8_t nTTL	= pPacket->ReadByte();
	uint8_t nHops	= pPacket->ReadByte();

	Hashes::Guid oGUID;
	pPacket->Read( oGUID );
	
	if ( nAddress )
		HostCache.Gnutella2.Add( (in_addr*)&nAddress, nPort, &m_pHost.sin_addr, 0, strVendor.c_str() );

	if ( !IN6_IS_ADDR_UNSPECIFIED( &nAddressIPv6 ) )
		HostCache.Gnutella2.AddIPv6( &nAddressIPv6, nPortIPv6, &m_pHostIPv6.sin6_addr, 0, strVendor.c_str() );

	if ( nTTL > 0 && nHops < 255 )
	{
		m_pGUIDCache->Add( oGUID, this );

		pPtr[0] = nTTL  - 1;
		pPtr[1] = nHops + 1;

		if ( CG2Neighbour* pNeighbour = Neighbours.GetRandomHub( this, oGUID ) )
		{
			pNeighbour->Send( pPacket, false, true );
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour QUERY packet handler

bool CG2Neighbour::SendQuery(const CQuerySearch* pSearch, CPacket* pPacket, bool bLocal)
{
	// If the caller didn't give us a packet, or one that isn't for our protocol, leave now
	if ( pPacket == nullptr || pPacket->m_nProtocol != PROTOCOL_G2 )
		return false;

	return CNeighbour::SendQuery( pSearch, pPacket, bLocal );
}

bool CG2Neighbour::OnQuery(CG2Packet* pPacket)
{
	uint64_t tPrevQueryIn = m_tLastQueryIn;
	m_tLastQueryIn = uv_hrtime();

	CQuerySearchPtr pSearch = CQuerySearch::FromPacket( pPacket );
	if ( ! pSearch  || pSearch->m_bDropMe )
	{
		if ( ! pSearch )
		{
			#ifdef _DEBUG
				 pPacket->Debug( L"Malformed Query." );
			#endif
			wprintf( L"Received a malformatted query packet from %s, ignoring.\n", m_sAddress.c_str() );
		}
		m_nDropCount++;
		return true;
	}

	bool bIPv6 = pSearch->IsIPv6Endpoint();

	bool bUseUDP = pSearch->m_bUDP;

	if ( bUseUDP && ( IsIPv6Host() == bIPv6 ) )
	{
		if ( bIPv6 && IN6_ARE_ADDR_EQUAL( &pSearch->m_pEndpointIPv6.sin6_addr, &m_pHostIPv6.sin6_addr ) )
			bUseUDP = false;
		else if( !bIPv6 && pSearch->m_pEndpoint.sin_addr.s_addr == m_pHost.sin_addr.s_addr )
			bUseUDP = false;
	}

	if ( ( bUseUDP && m_nNodeType == ntLeaf ) ||				// Forbid UDP answer for leaf query
		! Network.QueryRoute->Add( pSearch->m_oGUID, this ) )	// Forbid looped query
	{
		m_nDropCount++;
		return true;
	}

	if ( pSearch->IsIPv6Endpoint() ?
		Security.IsDenied( &pSearch->m_pEndpointIPv6.sin6_addr ) 
		: Security.IsDenied( &pSearch->m_pEndpoint.sin_addr ) )
	{
		m_nDropCount++;
		return true;
	}

	if ( ( bUseUDP && ! Neighbours.CheckQuery( pSearch ) ) ||	// Too many UDP queries for one return address
		 ( m_nNodeType == ntLeaf && m_tLastQueryIn < tPrevQueryIn + 5ull * 1000000ull ) )	// Too many queries for this leaf (maximum 1 query per 5 seconds)
	{
		if ( m_nNodeType == ntLeaf )
		{
			// Ack without hub list with retry time
			Send( Neighbours.CreateQueryWeb( pSearch->m_oGUID, false, nullptr, false ) );
		}

		m_nDropCount++;
		return true;
	}

	if ( m_nNodeType != ntHub )
	{
		Neighbours.RouteQuery( pSearch, pPacket, this, m_nNodeType == ntLeaf );
	}

	if ( bUseUDP )
	{
		Network.OnQuerySearch( new CLocalSearch( pSearch, PROTOCOL_G2 ) );
	}
	else
	{
		Network.OnQuerySearch( new CLocalSearch( pSearch, this ) );
	}

	if ( m_nNodeType == ntLeaf )
	{
		// Ack with hub list
		Send( Neighbours.CreateQueryWeb( pSearch->m_oGUID, true, this ) );
	}

	return true;
}

bool CG2Neighbour::OnQueryAck(CG2Packet* pPacket)
{
	if ( IsIPv6Host() )
		HostCache.Gnutella2.AddIPv6( &m_pHostIPv6.sin6_addr, htons( m_pHostIPv6.sin6_port ) );
	else
		HostCache.Gnutella2.Add( &m_pHost.sin_addr, htons( m_pHost.sin_port ) );

	Hashes::Guid oGuid;
	SearchManager.OnQueryAck( pPacket, (sockaddr*) &m_pHost, oGuid );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour QUERY KEY REQUEST packet handler

bool CG2Neighbour::OnQueryKeyReq(CG2Packet* pPacket)
{
	if ( ! pPacket->m_bCompound ) return true;
	if ( m_nNodeType != ntLeaf ) return true;

	uint32_t nLength, nAddress = 0;
	in6_addr nAddressIPv6 = {};
	bool bCacheOkay = true;
	G2_PACKET nType;
	uint16_t nPort = 0;
	uint16_t nPortIPv6 = 0;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_QUERY_ADDRESS )
		{
			if ( nLength == 6 || nLength == 6 + 18 )
			{
				nAddress	= pPacket->ReadLongLE();
				nPort		= pPacket->ReadShortBE();
			}
			
			if ( nLength == 18 || nLength == 6 + 18 )
			{
				pPacket->Read( &nAddressIPv6, sizeof( nAddressIPv6 ) );
				nPortIPv6	= pPacket->ReadShortBE();
			}
		}
		else if ( nType == G2_PACKET_QUERY_REFRESH )
		{
			bCacheOkay = false;
		}

		pPacket->m_nPosition = nOffset;
	}

	if ( nPort &&
		( Network.IsReserved( (in_addr*)&nAddress ) ||
		Network.IsFirewalledAddress( (in_addr*)&nAddress, true ) ||
		Security.IsDenied( (in_addr*)&nAddress ) ) ) return true;

	if ( nPortIPv6 &&
		( Network.IsReserved( &nAddressIPv6 ) ||
		Network.IsFirewalledAddress( &nAddressIPv6, true ) ||
		Security.IsDenied( &nAddressIPv6 ) ) ) return true;

	if ( nPort == 0 && nPortIPv6 == 0 )
		return true;

	if ( bCacheOkay )
	{
		std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );
		if ( nPort )
		{
			CHostCacheHostPtr pCached = HostCache.Gnutella2.Find( (in_addr*)&nAddress );
			if ( pCached != nullptr && pCached->m_nKeyValue != 0 &&
				 pCached->m_nKeyHost == Network.m_pHost.sin_addr.s_addr &&
				 !pCached->IsIPv6KeyHost() )
			{
				CG2Packet* pAnswer = CG2Packet::New( G2_PACKET_QUERY_KEY_ANS, true );
				pAnswer->WritePacket( G2_PACKET_QUERY_ADDRESS, 6 );
				pAnswer->WriteLongLE( nAddress );
				pAnswer->WriteShortBE( nPort );
				pAnswer->WritePacket( G2_PACKET_QUERY_KEY, 4 );
				pAnswer->WriteLongBE( pCached->m_nKeyValue );
				pAnswer->WritePacket( G2_PACKET_QUERY_CACHED, 0 );
				Send( pAnswer );
				return true;
			}
		}
		else
		{
			CHostCacheHostPtr pCached = HostCache.Gnutella2.Find( &nAddressIPv6 );
			if ( pCached != nullptr && pCached->m_nKeyValue != 0 &&
				pCached->IsIPv6KeyHost() &&
				IN6_ARE_ADDR_EQUAL( &pCached->m_nKeyHostIPv6, &Network.m_pHostIPv6.sin6_addr ) )
			{
				CG2Packet* pAnswer = CG2Packet::New( G2_PACKET_QUERY_KEY_ANS, true );
				pAnswer->WritePacket( G2_PACKET_QUERY_ADDRESS, 6 + 18 );
				pAnswer->WriteLongLE( 0 );
				pAnswer->WriteShortBE( 0 );
				pAnswer->Write( &nAddressIPv6, sizeof( in6_addr ) );
				pAnswer->WriteShortBE( nPortIPv6 );
				pAnswer->WritePacket( G2_PACKET_QUERY_KEY, 4 );
				pAnswer->WriteLongBE( pCached->m_nKeyValue );
				pAnswer->WritePacket( G2_PACKET_QUERY_CACHED, 0 );
				Send( pAnswer );
				return true;
			}
		}
	}

	CG2Packet* pRequest = CG2Packet::New( G2_PACKET_QUERY_KEY_REQ, true );
	if ( IsIPv6Host() )
	{
		pRequest->WritePacket( G2_PACKET_SEND_ADDRESS, 4 + 16 );
		pRequest->WriteLongLE( 0 );
		pRequest->Write( &m_pHostIPv6, sizeof( in6_addr ) );
	}
	else
	{
		pRequest->WritePacket( G2_PACKET_SEND_ADDRESS, 4 );
		pRequest->WriteLongLE( m_pHost.sin_addr.s_addr );
	}

	if ( nPort )
		Datagrams.Send( (in_addr*)&nAddress, nPort, pRequest, true, nullptr, false );
	else
		Datagrams.Send( &nAddressIPv6, nPortIPv6, pRequest, true, nullptr, false );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour QUERY KEY ANSWER packet handler

bool CG2Neighbour::OnQueryKeyAns(CG2Packet* pPacket)
{
	if ( ! pPacket->m_bCompound ) return true;
	if ( m_nNodeType != ntHub ) return true;

	in6_addr nAddressIPv6 = IN6ADDR_ANY_INIT;
	uint32_t nKey = 0, nAddress = 0;
	uint16_t nPort = 0;

	G2_PACKET nType;
	uint32_t nLength;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_QUERY_KEY && nLength >= 4 )
		{
			nKey = pPacket->ReadLongBE();
		}
		else if ( nType == G2_PACKET_QUERY_ADDRESS && nLength == 6 ) // IPv4
		{
			nAddress	= pPacket->ReadLongLE();
			nPort		= pPacket->ReadShortBE();
		}
		else if ( nType == G2_PACKET_QUERY_ADDRESS && nLength == sizeof( in6_addr ) + 2 ) // IPv6
		{
			pPacket->Read( &nAddressIPv6, sizeof( in6_addr ) );
			nPort		= pPacket->ReadShortBE();
		}
		else if ( nType == G2_PACKET_QUERY_CACHED )
		{
			m_bCachedKeys = true;
		}

		pPacket->m_nPosition = nOffset;
	}

	std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );

	CHostCacheHostPtr pCache = nullptr;

	if ( nAddress )
		pCache = HostCache.Gnutella2.Add( (in_addr*)&nAddress, nPort, &m_pHost.sin_addr );
	else
		pCache = HostCache.Gnutella2.AddIPv6( (in6_addr*)&nAddressIPv6, nPort, &m_pHostIPv6.sin6_addr );

	if ( pCache != nullptr )
	{

		std::wstring sAddress = pCache->IsIPv6Host() ? IPv6ToString( &nAddressIPv6 ) 
			: WideFromAscii( inet_ntoa( *(in_addr*)&nAddress ) );

		if ( pCache->IsIPv6Host() )
			pCache->SetKeyIPv6( nKey, &m_pHostIPv6.sin6_addr );
		else
			pCache->SetKey( nKey, &m_pHost.sin_addr );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour PUSH packet handler

bool CG2Neighbour::OnPush(CG2Packet* pPacket)
{
	if ( !pPacket->m_bCompound )
		return true;

	uint32_t nLength = pPacket->GetRemaining(); 

	// Check if packet is too small
	if ( !pPacket->SkipCompound( nLength, 6 ) )
	{
		// Ignore packet and return that it was handled
		#ifdef _DEBUG
			 pPacket->Debug( L"BadPush" );
		#endif
		++m_nDropCount;
		return true;
	}
	
	// 6 = IPv4Host, 18 = IPv6Host, 6 + 18 = IPv4Host + IPv6Host 
	
	bool bConnected = false;

	if ( nLength == 6 || nLength == 6 + 18 )
	{
		// Get IP address and port
		uint32_t nAddress	= pPacket->ReadLongLE();
		uint16_t nPort		= pPacket->ReadShortBE();

		// Check the security list to make sure the IP address isn't on it
		if ( Security.IsDenied( (in_addr*)&nAddress ) )
		{
			// Failed security check, ignore packet and return that it was handled
			++m_nDropCount;
			return true;
		}

		// Check that remote client has a port number, isn't firewalled or using a
		// reserved address
		if ( !nPort
			|| Network.IsFirewalledAddress( (in_addr*)&nAddress )
			|| Network.IsReserved( (in_addr*)&nAddress ) )
		{
			// Can't push open a connection, ignore packet and return that it was
			// handled
			++m_nDropCount;
			return true;
		}

		// Set up push connection
		bConnected = Handshakes.PushTo( (in_addr*)&nAddress, nPort );
	}
	
	if( nLength == 18 || nLength == 6 + 18 )
	{
		// Get IPv6 address and port
		in6_addr nAddress	= IN6ADDR_ANY_INIT;
		pPacket->Read( &nAddress, sizeof( in6_addr ) );
		uint16_t nPort		= pPacket->ReadShortBE();

		// Check the security list to make sure the IP address isn't on it
		if ( Security.IsDenied( &nAddress ) )
		{
			// Failed security check, ignore packet and return that it was handled
			++m_nDropCount;
			return true;
		}

		// Check that remote client has a port number, isn't firewalled or using a
		// reserved address
		if ( !nPort
			|| Network.IsFirewalledAddress( &nAddress )
			|| Network.IsReserved( &nAddress ) )
		{
			// Can't push open a connection, ignore packet and return that it was
			// handled
			++m_nDropCount;
			return true;
		}

		// Set up push connection
		if ( !bConnected )
			Handshakes.PushTo( &nAddress, nPort );
	}

	// Return that packet was handled
	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour USER PROFILE CHALLENGE packet handler

bool CG2Neighbour::OnProfileChallenge(CG2Packet* /*pPacket*/)
{
	if ( ! MyProfile.IsValid() ) return true;

	CG2Packet* pProfile = CG2Packet::New( G2_PACKET_PROFILE_DELIVERY, true );

	std::wstring strXML = MyProfile.GetXML()->ToString( true );

	pProfile->WritePacket( G2_PACKET_XML, pProfile->GetStringLen( strXML.c_str() ) );
	pProfile->WriteString( strXML.c_str(), false );

	Send( pProfile, true, true );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CG2Neighbour USER PROFILE DELIVERY packet handler

bool CG2Neighbour::OnProfileDelivery(CG2Packet* pPacket)
{
	if ( ! pPacket->m_bCompound ) return true;

	G2_PACKET nType;
	uint32_t nLength;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_XML )
		{
			CXMLElement* pXML = CXMLElement::FromString( pPacket->ReadString( nLength ).c_str(), true );

			if ( pXML )
			{
				if ( m_pProfile == nullptr ) m_pProfile = new CGProfile();
				if ( ! m_pProfile->FromXML( pXML ) ) delete pXML;
			}
		}

		pPacket->m_nPosition = nOffset;
	}

	if ( m_pProfile )
	{
		std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );

		CHostCacheHostPtr pHost = nullptr;
		
		if ( IsIPv6Host() )
			pHost = HostCache.Gnutella2.Find( &m_pHostIPv6.sin6_addr );
		else
			pHost = HostCache.Gnutella2.Find( &m_pHost.sin_addr );

		if ( pHost )
		{
			pHost->m_sName = m_pProfile->GetNick();
			HostCache.Gnutella2.m_nCookie ++;
		}
	}

	return true;
}
