#include "StdAfx.h"
#include "UVLoop.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Network.h"
#include "Datagrams.h"
#include "Datagram.h"
#include "DatagramPart.h"
#include "Download.h"
#include "Downloads.h"
#include "BTPacket.h"
#include "BTTrackerRequest.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "EDPacket.h"
#include "DCPacket.h"
#include "BENode.h"
#include "Security.h"
#include "Transfers.h"

#define METER_MINIMUM	100000000ull
#define METER_LENGTH	24
#define METER_PERIOD	2000000000ull
#define METER_SECOND	1000000000ull

CDatagrams Datagrams;

static uint8_t SGPHostHash(const sockaddr_in* pHost, uint32_t nSequence)
{
	return uint8_t( ( RazaIpv4Octet( pHost->sin_addr, 1 )
		+ RazaIpv4Octet( pHost->sin_addr, 2 )
		+ RazaIpv4Octet( pHost->sin_addr, 3 )
		+ RazaIpv4Octet( pHost->sin_addr, 4 )
		+ pHost->sin_port
		+ nSequence ) & 0xff );
}

static uint8_t SGPHostHash(const sockaddr_in6* pHost, uint32_t nSequence)
{
	uint32_t nSum = pHost->sin6_port + nSequence;
	for ( int i = 0 ; i < 16 ; ++i ) nSum += pHost->sin6_addr.s6_addr[ i ];
	return uint8_t( nSum & 0xff );
}


//////////////////////////////////////////////////////////////////////
// CDatagrams construction

CDatagrams::CDatagrams()
	: m_nInBandwidth	( 0 )
	, m_nInFrags		( 0 )
	, m_nInPackets		( 0 )
	, m_nOutBandwidth	( 0 )
	, m_nOutFrags		( 0 )
	, m_nOutPackets		( 0 )
	, m_nSequence		( 0 )
	, m_bStable			( false )
	, m_bStableIPv6		( false )
	, m_tLastWrite		( 0 )
	, m_pBufferBuffer	( nullptr )
	, m_nBufferBuffer	( 0 )
	, m_pBufferFree		( nullptr )
	, m_nBufferFree		( 0 )
	, m_pInputBuffer	( nullptr )
	, m_nInputBuffer	( 0 )
	, m_pInputFree		( nullptr )
	, m_pInputFirst		( nullptr )
	, m_pInputLast		( nullptr )
	, m_pInputHash		()
	, m_pOutputBuffer	( nullptr )
	, m_nOutputBuffer	( 0 )
	, m_pOutputFree		( nullptr )
	, m_pOutputFirst	( nullptr )
	, m_pOutputLast		( nullptr )
	, m_pOutputHash		()
	, m_mInput			()
	, m_mOutput			()
	, m_pReadBuffer		()
{
	for ( int32_t i = 0; i < sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ); ++i )
		m_hSocket[ i ] = static_cast< uv_os_sock_t >( -1 );
}

CDatagrams::~CDatagrams()
{
	Disconnect();
}

//////////////////////////////////////////////////////////////////////
// CDatagrams listen

bool CDatagrams::Listen()
{
	if ( IsValid() )
		return true;

	const bool bBoradcast = true;

	m_hSocket[ 0 ] = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
	if ( m_hSocket[ 0 ] == static_cast< uv_os_sock_t >( -1 ) )	// Now, make sure it has been created
	{
		// Second attempt
		m_hSocket[ 0 ] = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
		if ( m_hSocket[ 0 ] == static_cast< uv_os_sock_t >( -1 ) )
		{
			return false;
		}
	}

	if ( Settings.Connection.EnableBroadcast )
	{
		Verify( setsockopt( m_hSocket[ 0 ], SOL_SOCKET, SO_BROADCAST, (const char*)&bBoradcast, sizeof( bBoradcast ) ) == 0 );
	}

	sockaddr_in saHost = {};
	if ( Network.Resolve( Settings.Connection.InHost.c_str(), Settings.Connection.InPort, &saHost ) )
	{
		// Inbound resolved
		if ( ! Settings.Connection.InBind )
			saHost.sin_addr.s_addr = INADDR_ANY;
		else
		{
			// Set the exclusive address option
			Verify( RazaSetExclusiveAddr( m_hSocket[ 0 ] ) == 0 );
		}
	}
	else if ( Network.Resolve( Settings.Connection.OutHost.c_str(), Settings.Connection.InPort, &saHost ) )
	{
		// Outbound resolved
	}
	else
	{
		saHost = Network.m_pHost;
		if ( ! Settings.Connection.InBind )
			saHost.sin_addr.s_addr = INADDR_ANY;
		else
		{
			// Set the exclusive address option
			Verify( RazaSetExclusiveAddr( m_hSocket[ 0 ] ) == 0 );
		}
	}

	// First attempt to bind socket
	if ( bind( m_hSocket[ 0 ], (sockaddr*)&saHost, sizeof( saHost ) ) != 0 )
	{

		if ( saHost.sin_addr.s_addr == INADDR_ANY )
			return false;

		// Second attempt to bind socket
		saHost.sin_addr.s_addr = INADDR_ANY;
		if ( bind( m_hSocket[ 0 ], (sockaddr*)&saHost, sizeof( saHost ) ) != 0 )
		{
			return false;
		}
	}

	UVWakeup.Watch( m_hSocket[ 0 ], &Network, UV_READABLE );

	if ( Settings.Connection.EnableBroadcast && saHost.sin_port != htons( protocolPorts[ PROTOCOL_G2 ] ) )
	{
		sockaddr_in saBcastHost = { 0 };
		saBcastHost.sin_family = AF_INET;
		saBcastHost.sin_addr.s_addr = INADDR_ANY;
		saBcastHost.sin_port = htons( protocolPorts[ PROTOCOL_G2 ] );
		m_hSocket[ 1 ] = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
		if ( m_hSocket[ 1 ] != static_cast< uv_os_sock_t >( -1 ) )
		{
			if ( setsockopt( m_hSocket[ 1 ], SOL_SOCKET, SO_BROADCAST, (const char*)&bBoradcast, sizeof( bBoradcast ) ) == 0 &&
				 bind( m_hSocket[ 1 ], (sockaddr*)&saBcastHost, sizeof( saBcastHost ) ) == 0 )
			{
				UVWakeup.Watch( m_hSocket[ 1 ], &Network, UV_READABLE );
			}
			else
				CNetwork::CloseSocket( m_hSocket[ 1 ], false );
		}
	}

	if ( Settings.Connection.EnableMulticast )
	{
		const uint32_t bReuse = true;
		const uint32_t bLoop = Settings.Connection.MulticastLoop ? true : false;
		const uint32_t bTTL = Settings.Connection.MulticastTTL;

		uint16_t nPorts[ sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ) ] = {};
		ip_mreq mr[ sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ) ] = {};

		if ( Settings.eDonkey.EnableToday )
		{
			mr[ 2 ].imr_multiaddr.s_addr = inet_addr( DEFAULT_ED2K_MCAST_ADDRESS );
			nPorts[ 2 ] = htons( DEFAULT_ED2K_MCAST_PORT );
		}

		if ( Settings.Gnutella1.EnableToday )
		{
			mr[ 3 ].imr_multiaddr.s_addr = inet_addr( DEFAULT_G1_MCAST_ADDRESS );
			nPorts[ 3 ] = htons( DEFAULT_G1_MCAST_PORT );
		}

		if ( Settings.BitTorrent.EnableToday )
		{
			mr[ 4 ].imr_multiaddr.s_addr = inet_addr( DEFAULT_BT_MCAST_ADDRESS );
			nPorts[ 4 ] = htons( DEFAULT_BT_MCAST_PORT );
		}

		for ( int32_t i = 2; i < sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ); ++i )
		{
			if ( nPorts[ i ] )
			{
				if ( nPorts[ i ] == saHost.sin_port )
				{
					setsockopt( m_hSocket[ 0 ], IPPROTO_IP, IP_MULTICAST_LOOP, (const char*)&bLoop, sizeof( bLoop ) );
					setsockopt( m_hSocket[ 0 ], IPPROTO_IP, IP_MULTICAST_TTL, (const char*)&bTTL, sizeof( bTTL ) );
					setsockopt( m_hSocket[ 0 ], IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&mr[ i ], sizeof( ip_mreq ) );
				}
				else
				{
					m_hSocket[ i ] = socket( PF_INET, SOCK_DGRAM, IPPROTO_UDP );
					if ( m_hSocket[ i ] != static_cast< uv_os_sock_t >( -1 ) )
					{
						Verify( setsockopt( m_hSocket[ i ], SOL_SOCKET, SO_REUSEADDR, (const char*)&bReuse, sizeof( bReuse ) ) == 0 );
						
						if ( Settings.Connection.EnableBroadcast )
						{
							Verify( setsockopt( m_hSocket[ i ], SOL_SOCKET, SO_BROADCAST, (const char*)&bBoradcast, sizeof( bBoradcast ) ) == 0 );
						}

						sockaddr_in saMcastHost = {};
						saMcastHost.sin_family = AF_INET;
						saMcastHost.sin_port = nPorts[ i ];
						if ( bind( m_hSocket[ i ], (sockaddr*)&saMcastHost, sizeof( saMcastHost ) ) == 0 &&
							 setsockopt( m_hSocket[ i ], IPPROTO_IP, IP_MULTICAST_LOOP, (const char*)&bLoop, sizeof( bLoop ) ) == 0 &&
							 setsockopt( m_hSocket[ i ], IPPROTO_IP, IP_MULTICAST_TTL, (const char*)&bTTL, sizeof( bTTL ) ) == 0 &&
							 setsockopt( m_hSocket[ i ], IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&mr[ i ], sizeof( ip_mreq ) ) == 0 )
						{

							UVWakeup.Watch( m_hSocket[ i ], &Network, UV_READABLE );
						}
						else
							CNetwork::CloseSocket( m_hSocket[ i ], false );
					}
				}
			}
		}
	}

	ListenIPv6();

	m_nBufferBuffer	= Settings.Gnutella2.UdpBuffers; // 256;
	m_pBufferBuffer	= new CBuffer[ m_nBufferBuffer ];
	m_pBufferFree	= m_pBufferBuffer;
	m_nBufferFree	= m_nBufferBuffer;

	CBuffer* pBuffer = m_pBufferBuffer;

	for ( uint32_t nPos = m_nBufferBuffer ; nPos ; nPos--, pBuffer++ )
	{
		pBuffer->m_pNext = ( nPos == 1 ) ? nullptr : ( pBuffer + 1 );
	}

	m_nInputBuffer	= Settings.Gnutella2.UdpInFrames; // 128;
	m_pInputBuffer	= new CDatagramIn[ m_nInputBuffer ];
	m_pInputFree	= m_pInputBuffer;

	CDatagramIn* pDGI = m_pInputBuffer;

	for ( uint32_t nPos = m_nInputBuffer ; nPos ; nPos--, pDGI++ )
	{
		pDGI->m_pNextHash = ( nPos == 1 ) ? nullptr : ( pDGI + 1 );
	}

	m_nOutputBuffer	= Settings.Gnutella2.UdpOutFrames; // 128;
	m_pOutputBuffer	= new CDatagramOut[ m_nOutputBuffer ];
	m_pOutputFree	= m_pOutputBuffer;

	CDatagramOut* pDGO = m_pOutputBuffer;

	for ( uint32_t nPos = m_nOutputBuffer ; nPos ; nPos--, pDGO++ )
	{
		pDGO->m_pNextHash = ( nPos == 1 ) ? nullptr : ( pDGO + 1 );
	}

	std::memset( m_pInputHash, 0,   sizeof( m_pInputHash ) );
	std::memset( m_pOutputHash, 0,  sizeof( m_pOutputHash ) );

	m_pInputFirst	= m_pInputLast	= nullptr;
	m_pOutputFirst	= m_pOutputLast	= nullptr;

	m_tLastWrite = 0;

	m_nInFrags	= m_nInPackets = 0;
	m_nOutFrags	= m_nOutPackets = 0;

	DHT.Connect();

	return true;
}

bool CDatagrams::ListenIPv6()
{
	m_hSocketIPv6 = socket( AF_INET6, SOCK_DGRAM, IPPROTO_UDP );

	sockaddr_in6 saHost = { AF_INET6 };

	saHost.sin6_port = Network.m_pHost.sin_port;

	// First attempt to bind socket
	if ( bind( m_hSocketIPv6, (sockaddr*)&saHost, sizeof( saHost ) ) != 0 )
	{

		if ( bind( m_hSocketIPv6, (sockaddr*)&saHost, sizeof( saHost ) ) != 0 )
		{
			return false;
		}
	}

	UVWakeup.Watch( m_hSocketIPv6, &Network, UV_READABLE );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams disconnect

void CDatagrams::Disconnect()
{
	if ( ! IsValid() ) return;

	DHT.Disconnect();

	for ( int32_t i = 0; i < sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ); ++i )
		CNetwork::CloseSocket( m_hSocket[ i ], false );

	CNetwork::CloseSocket( m_hSocketIPv6, false );

	delete [] m_pOutputBuffer;
	m_pOutputBuffer = nullptr;
	m_nOutputBuffer = 0;
	m_pOutputFirst = m_pOutputLast = m_pOutputFree = nullptr;

	delete [] m_pInputBuffer;
	m_pInputBuffer = nullptr;
	m_nInputBuffer = 0;
	m_pInputFirst = m_pInputLast = m_pInputFree = nullptr;

	delete [] m_pBufferBuffer;
	m_pBufferBuffer = nullptr;
	m_nBufferBuffer = 0;

	m_nInBandwidth	= m_nInFrags	= m_nInPackets	= 0;
	m_nOutBandwidth	= m_nOutFrags	= m_nOutPackets	= 0;
	m_bStable = false;
	m_bStableIPv6 = false;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams send

bool CDatagrams::Send(const in_addr* pAddress, uint16_t nPort, CPacket* pPacket, bool bRelease, void * pToken, bool bAck)
{
	sockaddr_in pHost = {};
	pHost.sin_family = PF_INET;
	pHost.sin_addr = *pAddress;
	pHost.sin_port = htons( nPort );

	return Send( &pHost, pPacket, bRelease, pToken, bAck );
}

bool CDatagrams::Send(const in6_addr* pAddress, uint16_t nPort, CPacket* pPacket, bool bRelease, void * pToken, bool bAck)
{
	sockaddr_in6 pHost = {};
	pHost.sin6_family = AF_INET6;
	pHost.sin6_addr = *pAddress;
	pHost.sin6_port = htons( nPort );

	return Send( &pHost, pPacket, bRelease, pToken, bAck );
}

bool CDatagrams::ReserveOutput(CPacket* pPacket, bool bRelease)
{
	if ( m_pOutputFree == nullptr || m_pBufferFree == nullptr )
	{
		if ( m_pOutputLast == nullptr )
		{
			if ( bRelease ) pPacket->Release();
			return false;
		}
		Remove( m_pOutputLast );
	}

	if ( m_pBufferFree == nullptr )
	{
		if ( bRelease ) pPacket->Release();
		return false;
	}

	return true;
}

void CDatagrams::AttachOutput(CDatagramOut* pDG, uint8_t nHash, void * pToken)
{
	pDG->m_pToken		= pToken;
	pDG->m_pNextTime	= nullptr;
	pDG->m_pPrevTime	= m_pOutputFirst;

	if ( m_pOutputFirst )
		m_pOutputFirst->m_pNextTime = pDG;
	else
		m_pOutputLast = pDG;

	m_pOutputFirst = pDG;

	CDatagramOut** pHash = m_pOutputHash + ( nHash & DATAGRAM_HASH_MASK );

	if ( *pHash ) (*pHash)->m_pPrevHash = &pDG->m_pNextHash;
	pDG->m_pNextHash = *pHash;
	pDG->m_pPrevHash = pHash;
	*pHash = pDG;

	m_nOutPackets++;
}

bool CDatagrams::Send(const sockaddr_in* pHost, CPacket* pPacket, bool bRelease, void * pToken, bool bAck)
{
	assert( pHost != nullptr && pPacket != nullptr );

	if ( ! IsValid() || Security.IsDenied( &pHost->sin_addr ) )
	{
		if ( bRelease ) pPacket->Release();
		return false;
	}

	if ( pPacket->m_nProtocol != PROTOCOL_G2 )
	{
		CBuffer pBuffer;
		pPacket->ToBuffer( &pBuffer, false );

		m_nOutPackets++;
		switch ( pPacket->m_nProtocol )
		{
		case PROTOCOL_G1:
			break;
		case PROTOCOL_ED2K:
			break;
		case PROTOCOL_BT:
			break;
		default:
			;
		}

		pPacket->SmartDump( pHost, true, true );
		if ( bRelease ) pPacket->Release();

		CNetwork::SendTo( m_hSocket[ 0 ], (char*)pBuffer.m_pBuffer, pBuffer.m_nLength, pHost );

		return true;
	}

	// Gnutella 2 uses SGP-powered datagrams

	if ( ! ReserveOutput( pPacket, bRelease ) ) return false;

	CDatagramOut* pDG = m_pOutputFree;
	m_pOutputFree = m_pOutputFree->m_pNextHash;

	if ( m_nInFrags < 1 ) bAck = false;

	pDG->Create( pHost, (CG2Packet*)pPacket, m_nSequence++, m_pBufferFree, bAck );

	m_pBufferFree = m_pBufferFree->m_pNext;
	m_nBufferFree--;

	uint8_t nHash = SGPHostHash( pHost, pDG->m_nSequence );

	AttachOutput( pDG, nHash, pToken );

#ifdef DEBUG_UDP
#endif

	pPacket->SmartDump( pHost, true, true );
	if ( bRelease ) pPacket->Release();

	TryWrite();

	return true;
}

bool CDatagrams::Send(const sockaddr_in6* pHost, CPacket* pPacket, bool bRelease, void * pToken, bool bAck)
{
	assert( pHost != nullptr && pPacket != nullptr );

	if ( pPacket->m_nProtocol != PROTOCOL_G2 )
	{
		CBuffer pBuffer;
		pPacket->ToBuffer( &pBuffer, false );

		m_nOutPackets++;
		switch ( pPacket->m_nProtocol )
		{
		case PROTOCOL_G1:
			break;
		case PROTOCOL_ED2K:
			break;
		case PROTOCOL_BT:
			break;
		default:
			;
		}

		pPacket->SmartDump( pHost, true, true );
		if ( bRelease ) pPacket->Release();

		CNetwork::SendTo( m_hSocketIPv6, (char*)pBuffer.m_pBuffer, pBuffer.m_nLength, pHost );

		return true;
	}

	// Gnutella 2 uses SGP-powered datagrams

	if ( ! ReserveOutput( pPacket, bRelease ) ) return false;

	CDatagramOut* pDG = m_pOutputFree;
	m_pOutputFree = m_pOutputFree->m_pNextHash;

	if ( m_nInFrags < 1 ) bAck = false;

	pDG->Create( pHost, (CG2Packet*)pPacket, m_nSequence++, m_pBufferFree, bAck );

	m_pBufferFree = m_pBufferFree->m_pNext;
	m_nBufferFree--;

	uint8_t nHash = SGPHostHash( pHost, pDG->m_nSequence );

	AttachOutput( pDG, nHash, pToken );

#ifdef DEBUG_UDP
#endif

	pPacket->SmartDump( pHost, true, true );
	if ( bRelease ) pPacket->Release();

	TryWrite();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams purge outbound fragments with a specified token

void CDatagrams::PurgeToken(void * pToken)
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(100) ) ) return;

	int32_t nCount = 0;

	for ( CDatagramOut* pDG = m_pOutputLast ; pDG ; )
	{
		CDatagramOut* pNext = pDG->m_pNextTime;

		if ( pDG->m_pToken == pToken )
		{
			Remove( pDG );
			nCount++;
		}

		pDG = pNext;
	}

}

//////////////////////////////////////////////////////////////////////
// CDatagrams run event handler

void CDatagrams::OnRun()
{
	if ( ! IsValid() )
		return;

	DHT.OnRun();

	TryWrite();
	ManageOutput();

	for ( int32_t i = 0; i < sizeof( m_hSocket ) / sizeof( m_hSocket[ 0 ] ); ++i )
	{
		do
		{
			ManagePartials();
		}
		while ( TryRead( i ) || TryReadIPv6() );
	}

	Measure();
}

//////////////////////////////////////////////////////////////////////
// CDatagrams measure

void CDatagrams::Measure()
{
	uint64_t tCutoff		= uv_hrtime() - METER_PERIOD;
	uint32_t* pInHistory	= m_mInput.pHistory;
	uint64_t* pInTime		= m_mInput.pTimes;
	uint32_t* pOutHistory	= m_mOutput.pHistory;
	uint64_t* pOutTime		= m_mOutput.pTimes;
	uint32_t nInput		= 0;
	uint32_t nOutput		= 0;

	for ( int32_t tNow = METER_LENGTH ; tNow ; tNow-- )
	{
		if ( *pInTime >= tCutoff ) nInput += *pInHistory;
		if ( *pOutTime >= tCutoff ) nOutput += *pOutHistory;
		pInHistory++, pInTime++;
		pOutHistory++, pOutTime++;
	}

	m_nInBandwidth	= m_mInput.nMeasure		= (uint32_t)( (uint64_t)nInput * 1000000000ull / METER_PERIOD );
	m_nOutBandwidth	= m_mOutput.nMeasure	= (uint32_t)( (uint64_t)nOutput * 1000000000ull / METER_PERIOD );
}

//////////////////////////////////////////////////////////////////////
// CDatagrams write datagrams

bool CDatagrams::TryWrite()
{
	uint64_t tNow		= uv_hrtime();
	uint32_t nLimit	= 0xFFFFFFFF;
	uint32_t nTotal	= 0;

	if ( Settings.Live.BandwidthScale <= 100 )
	{
		uint64_t tCutoff	= tNow - METER_SECOND;
		uint32_t* pHistory	= m_mOutput.pHistory;
		uint64_t* pTime	= m_mOutput.pTimes;
		uint32_t nUsed		= 0;

		for ( int32_t nSeek = METER_LENGTH ; nSeek ; nSeek--, pHistory++, pTime++ )
		{
			if ( *pTime >= tCutoff ) nUsed += *pHistory;
		}

		nLimit = (uint32_t)std::min( (uint64_t)Settings.Connection.OutSpeed * 128,
			(uint64_t)0xffffffffu );
		if ( Settings.Bandwidth.UdpOut != 0 ) nLimit = Settings.Bandwidth.UdpOut;

		if ( Settings.Live.BandwidthScale < 100 )
		{
			nLimit = (uint32_t)std::min( ( (uint64_t)nLimit * Settings.Live.BandwidthScale ) / 100,
				(uint64_t)0xffffffffu );
		}

		nLimit = ( nUsed >= nLimit ) ? 0 : ( nLimit - nUsed );
	}

	uint32_t nLastHost = 0;
	in6_addr nLastHostIPv6 = {};

	while ( nLimit > 0 )
	{
        CDatagramOut* pDG = m_pOutputFirst;
		for ( ; pDG ; pDG = pDG->m_pPrevTime )
		{
			uint8_t* pPacket;
			uint32_t nPacket;

			if ( pDG->IsIPv6DG() ? 
				( IN6_ARE_ADDR_EQUAL( &pDG->m_pHostIPv6.sin6_addr, &nLastHostIPv6 ) )
				: nLastHost == pDG->m_pHost.sin_addr.s_addr )
			{
				// Same host, skip it
			}
			else if ( pDG->GetPacket( tNow, &pPacket, &nPacket, m_nInFrags > 0 ) )
			{

				if ( pDG->IsIPv6DG() )
				{
					CNetwork::SendTo( m_hSocketIPv6, (const char*)pPacket, nPacket, &pDG->m_pHostIPv6 );
					nLastHostIPv6 = pDG->m_pHostIPv6.sin6_addr;
					nLastHost = 0;
				}
				else
				{
					CNetwork::SendTo( m_hSocket[ 0 ], (const char*)pPacket, nPacket, &pDG->m_pHost );
					nLastHost = pDG->m_pHost.sin_addr.s_addr;
					nLastHostIPv6 = in6addr_any;
				}
				if ( nLimit >= nPacket )
					nLimit -= nPacket;
				else
					nLimit = 0;

				m_tLastWrite = uv_hrtime();
				nTotal += nPacket;
				m_nOutFrags++;

#ifdef DEBUG_UDP
				SGP_HEADER* pTemp = (SGP_HEADER*)pPacket;
#endif
				if( ! pDG->m_bAck ) Remove( pDG );

				break;
			}
		}

		if ( pDG == nullptr ) break;
	}

	if ( nTotal )
	{
		if ( tNow - m_mOutput.tLastSlot < METER_MINIMUM )
		{
			m_mOutput.pHistory[ m_mOutput.nPosition ]	+= nTotal;
		}
		else
		{
			m_mOutput.nPosition = ( m_mOutput.nPosition + 1 ) % METER_LENGTH;
			m_mOutput.pTimes[ m_mOutput.nPosition ]		= tNow;
			m_mOutput.pHistory[ m_mOutput.nPosition ]	= nTotal;
			m_mOutput.tLastSlot = tNow;
		}
	}

	m_mOutput.nTotal += nTotal;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams manage output queue datagrams

void CDatagrams::ManageOutput()
{
	uint64_t tNow = uv_hrtime();

	for ( CDatagramOut* pDG = m_pOutputLast ; pDG ; )
	{
		CDatagramOut* pNext = pDG->m_pNextTime;

		if ( tNow - pDG->m_tSent > (uint64_t)Settings.Gnutella2.UdpOutExpire * 1000000ull )
		{
			Remove( pDG );
		}

		pDG = pNext;
	}
}

//////////////////////////////////////////////////////////////////////
// CDatagrams remove output datagrams

void CDatagrams::Remove(CDatagramOut* pDG)
{
	if ( pDG->m_pBuffer )
	{
		pDG->m_pBuffer->m_pNext = m_pBufferFree;
		m_pBufferFree = pDG->m_pBuffer;
		m_pBufferFree->Clear();
		pDG->m_pBuffer = nullptr;
		m_nBufferFree++;
	}

	if ( pDG->m_pNextHash ) pDG->m_pNextHash->m_pPrevHash = pDG->m_pPrevHash;
	*(pDG->m_pPrevHash) = pDG->m_pNextHash;

	if ( pDG->m_pNextTime )
		pDG->m_pNextTime->m_pPrevTime = pDG->m_pPrevTime;
	else
		m_pOutputFirst = pDG->m_pPrevTime;

	if ( pDG->m_pPrevTime )
		pDG->m_pPrevTime->m_pNextTime = pDG->m_pNextTime;
	else
		m_pOutputLast = pDG->m_pNextTime;

	pDG->m_pNextHash = m_pOutputFree;
	m_pOutputFree = pDG;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams read datagram

bool CDatagrams::TryRead(int32_t nIndex)
{
	if ( m_hSocket[ nIndex ] == static_cast< uv_os_sock_t >( -1 ) )
		return false;

	sockaddr_in pFrom = {};
	int32_t nLength	= CNetwork::RecvFrom( m_hSocket[ nIndex ], (char*)m_pReadBuffer, sizeof( m_pReadBuffer ) - 1, &pFrom );

	if ( nLength < 1 )
		return false;

	// Clear rest of buffer for security reasons and make it a zero terminated
	std::memset( m_pReadBuffer + nLength, 0,  sizeof( m_pReadBuffer ) - nLength );

	const uint64_t tNow = uv_hrtime();
	if ( tNow - m_mInput.tLastSlot < METER_MINIMUM )
	{
		m_mInput.pHistory[ m_mInput.nPosition ] += nLength;
	}
	else
	{
		m_mInput.nPosition = ( m_mInput.nPosition + 1 ) % METER_LENGTH;
		m_mInput.pTimes[ m_mInput.nPosition ]	= tNow;
		m_mInput.pHistory[ m_mInput.nPosition ]	= nLength;
		m_mInput.tLastSlot = tNow;
	}

	m_mInput.nTotal += nLength;

	if ( Network.IsFirewalledAddress( &pFrom.sin_addr, Settings.Connection.IgnoreOwnUDP, false ) ||
		Security.IsDenied( &pFrom.sin_addr ) )
	{
		return true;
	}

	if ( ! OnDatagram( &pFrom, m_pReadBuffer, nLength ) )
	{
		// Report unknown packets
		std::wstring strText;
		for ( int32_t i = 0; i < nLength && i < 80; i++ )
		{
			strText += ( ( m_pReadBuffer[ i ] < ' ' ) ? '.' : (char)m_pReadBuffer[ i ] );
		}
		return true;
	}

	// Packet fully handled

	return true;
}

bool CDatagrams::TryReadIPv6()
{
	if ( m_hSocketIPv6 == static_cast< uv_os_sock_t >( -1 ) )
		return false;

	sockaddr_in6 pFrom = {};
	int32_t nLength	= CNetwork::RecvFrom( m_hSocketIPv6, (char*)m_pReadBuffer, sizeof( m_pReadBuffer ) - 1, &pFrom );

	if ( nLength < 1 )
		return false;

	// Clear rest of buffer for security reasons and make it a zero terminated
	std::memset( m_pReadBuffer + nLength, 0,  sizeof( m_pReadBuffer ) - nLength );

	const uint64_t tNow = uv_hrtime();
	if ( tNow - m_mInput.tLastSlot < METER_MINIMUM )
	{
		m_mInput.pHistory[ m_mInput.nPosition ] += nLength;
	}
	else
	{
		m_mInput.nPosition = ( m_mInput.nPosition + 1 ) % METER_LENGTH;
		m_mInput.pTimes[ m_mInput.nPosition ]	= tNow;
		m_mInput.pHistory[ m_mInput.nPosition ]	= nLength;
		m_mInput.tLastSlot = tNow;
	}

	m_mInput.nTotal += nLength;

	if ( ! OnDatagram( &pFrom, m_pReadBuffer, nLength ) )
	{
		// Report unknown packets
		std::wstring strText;
		for ( int32_t i = 0; i < nLength && i < 80; i++ )
		{
			strText += ( ( m_pReadBuffer[ i ] < ' ' ) ? '.' : (char)m_pReadBuffer[ i ] );
		}
		return true;
	}

	// Packet fully handled

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams datagram handler

bool CDatagrams::OnDatagram(const sockaddr_in* pHost, const uint8_t* pBuffer, uint32_t nLength)
{
	bool bHandled = false;

	// Detect Gnutella 1 packets
	if ( nLength >= sizeof(GNUTELLAPACKET) )
	{
		const GNUTELLAPACKET* pG1UDP = (const GNUTELLAPACKET*)pBuffer;
		if ( ( sizeof(GNUTELLAPACKET) + pG1UDP->m_nLength ) == nLength )
		{
			if ( CG1Packet* pPacket = CG1Packet::New( pG1UDP ) )
			{
				try
				{
					m_nInPackets++;

					bHandled = pPacket->OnPacket( pHost );
				}
				catch ( const CRazaException& )
				{
					#ifdef _DEBUG
						 pPacket->Debug( L"Malformed packet." );
					#endif
				}
				pPacket->Release();

				if ( bHandled )
					return true;
			}
		}
	}

	// Detect Gnutella 2 packets
	if ( nLength >= sizeof(SGP_HEADER) )
	{
		const SGP_HEADER* pSGP = (const SGP_HEADER*)pBuffer;
		if ( ( *(uint32_t*)pSGP->szTag & 0x00ffffff ) == ( *(uint32_t*)SGP_TAG_2 & 0x00ffffff ) &&
			pSGP->nPart && ( ! pSGP->nCount || pSGP->nPart <= pSGP->nCount ) )
		{
			if ( pSGP->nCount )
			{
				bHandled = OnReceiveSGP( pHost, pSGP, nLength - sizeof(SGP_HEADER) );
			}
			else
			{
				bHandled = OnAcknowledgeSGP( pHost, pSGP, nLength - sizeof(SGP_HEADER) );
			}

			if ( bHandled )
				return true;
		}
	}

	// Detect ED2K and KAD packets
	if ( nLength > sizeof(ED2K_UDP_HEADER) )
	{
		const ED2K_UDP_HEADER* pMULE = (const ED2K_UDP_HEADER*)pBuffer;
		switch ( pMULE->nProtocol )
		{
		case ED2K_PROTOCOL_EDONKEY:
		case ED2K_PROTOCOL_EMULE:
		case ED2K_PROTOCOL_EMULE_PACKED:
		case ED2K_PROTOCOL_KAD:
		case ED2K_PROTOCOL_KAD_PACKED:
		case ED2K_PROTOCOL_REVCONNECT:
		case ED2K_PROTOCOL_REVCONNECT_PACKED:
			if ( CEDPacket* pPacket = CEDPacket::New( pMULE, nLength ) )
			{
				try
				{
					m_nInPackets++;

					bHandled = pPacket->OnPacket( pHost );
				}
				catch ( const CRazaException& )
				{
					#ifdef _DEBUG
						 pPacket->Debug( L"Malformed packet." );
					#endif
				}
				pPacket->Release();

				if ( bHandled )
					return true;
			}
			// TODO: Detect obfuscated eMule packets
		}
	}

	// Detect DC++ packets
	if ( nLength >= DC_PROTOCOL_MIN_LEN &&
		 pBuffer[ 0 ] == '$' &&
		 pBuffer[ nLength - 1 ] == '|' )
	{
		if ( CDCPacket* pPacket = CDCPacket::New( pBuffer, nLength ) )
		{
			m_nInPackets++;

			bHandled = pPacket->OnPacket( pHost );

			pPacket->Release();

			if ( bHandled )
				return true;
		}
	}

	// Detect BitTorrent packets
	if ( nLength > 16 &&
		 pBuffer[ 0 ] == 'd' &&
		 pBuffer[ nLength - 1 ] == 'e' )
	{
		if ( CBTPacket* pPacket = CBTPacket::New( BT_PACKET_EXTENSION, BT_EXTENSION_NOP, pBuffer, nLength ) )
		{
			m_nInPackets++;

			bHandled = pPacket->OnPacket( pHost );

			pPacket->Release();

			if ( bHandled )
				return true;
		}
	}

	// Detect BitTorrent Local Service Discovery (http://bittorrent.org/beps/bep_0014.html)
	//
	// As with any HTTP request to ensure forwards-compatibility any additional
	// headers that not understood by a client should be ignored.
	//
	// BT-SEARCH * HTTP/1.1\r\n
	// Host: <host>\r\n
	// Port: <port>\r\n
	// Infohash: <infohash>\r\n
	// cookie: <cookie (optional)>\r\n
	// \r\n
	// \r\n
	//
	// host:
	//	RFC 2616 section 14.23 and RFC 2732 compliant Host header specifying the
	//	multicast group to which the announce is sent. In other words, strings
	//	A) 239.192.152.143:6771 (org-local) or B) [ff15::efc0:988f]:6771 (site-local),
	//	as appropriate.
	//
	// cookie:
	//	opaque value, allowing the sending client to filter out its own announces
	//	if it receives them via multicast loopback
	//
	// port:
	//	port on which the bittorrent client is listening in base-10, ascii
	//
	// infohash:
	//  hex-encoded (40 character) infohash
	//  An announce may contain multiple, consecutive Infohash headers to announce
	//  the participation in more than one torrent. This may not be supported by
	//  older implementations. When sending multiple infohashes the packet length
	//  should not exceed 1400 bytes to avoid MTU/fragmentation problems.

	if ( nLength > 22 &&
		 memcmp( pBuffer, "BT-SEARCH * HTTP/1.1\r\n", 22 ) == 0 )
	{
		uint16_t nPort = 0;
		const char* pStart = (const char*)pBuffer;
		for ( const char* pNext = pStart; pNext; )
		{
			pNext += strspn( pNext, "\r\n" ); // skip CR, LF

			const char* pEnd = strpbrk( pNext, "\r\n" ); // find next CR, LF

			const size_t nPart = pEnd ? ( pEnd - pNext ) : ( nLength - ( pNext - pStart ) );

			if ( nPart >= 5 + 1 && RazaStrNICmp( pNext, "port:", 5 ) == 0 )
			{
				std::sscanf( pNext + 5, "%hu", &nPort );
			}
			else if ( nPort && nPart >= 9 + 40 && RazaStrNICmp( pNext, "infohash:", 9 ) == 0 )
			{
				Hashes::BtHash oHash;
				std::wstring strHash( pNext + 9, pNext + 9 + ( (int32_t)nPart - 9 ) );
				strHash.erase( 0, strHash.find_first_not_of( L" \t\r\n" ) );
				strHash.erase( strHash.find_last_not_of( L" \t\r\n" ) + 1 );
				if ( oHash.fromString< Hashes::base16Encoding >( strHash.c_str() ) )
				{
					std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );
					if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
					{
						if ( CDownload* pDownload = Downloads.FindByBTH( oHash ) )
							pDownload->AddSourceBT( Hashes::BtGuid(), &pHost->sin_addr, nPort );
					}
				}
			}

			pNext = pEnd;
		}

		return true;
	}

	// Detect BitTorrent UDP tracker packets
	if ( nLength > 7 )
	{
		if ( CBTTrackerPacket* pPacket = CBTTrackerPacket::New( pBuffer, nLength ) )
		{
			m_nInPackets++;

			bHandled = pPacket->OnPacket( pHost );

			pPacket->Release();

			if ( bHandled )
				return true;
		}
	}

	return false;
}

bool CDatagrams::OnDatagram(const sockaddr_in6* pHost, const uint8_t* pBuffer, uint32_t nLength)
{
	bool bHandled = false;

		// Detect Gnutella 2 packets
	if ( nLength >= sizeof(SGP_HEADER) )
	{
		const SGP_HEADER* pSGP = (const SGP_HEADER*)pBuffer;
		if ( ( *(uint32_t*)pSGP->szTag & 0x00ffffff ) == ( *(uint32_t*)SGP_TAG_2 & 0x00ffffff ) &&
			pSGP->nPart && ( ! pSGP->nCount || pSGP->nPart <= pSGP->nCount ) )
		{
			if ( pSGP->nCount )
			{
				bHandled = OnReceiveSGP( pHost, pSGP, nLength - sizeof(SGP_HEADER) );
			}
			else
			{
				bHandled = OnAcknowledgeSGP( pHost, pSGP, nLength - sizeof(SGP_HEADER) );
			}

			if ( bHandled )
				return true;
		}
	}

	// Detect BitTorrent packets
	if ( nLength > 16 &&
		 pBuffer[ 0 ] == 'd' &&
		 pBuffer[ nLength - 1 ] == 'e' )
	{
		if ( CBTPacket* pPacket = CBTPacket::New( BT_PACKET_EXTENSION, BT_EXTENSION_NOP, pBuffer, nLength ) )
		{
			m_nInPackets++;

			bHandled = pPacket->OnPacket( pHost );

			pPacket->Release();

			if ( bHandled )
				return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams SGP receive handler

bool CDatagrams::OnReceiveSGP(const sockaddr_in* pHost, const SGP_HEADER* pHeader, uint32_t nLength)
{
#ifdef DEBUG_UDP
#endif

	m_nInFrags++;

	if ( pHeader->nFlags & SGP_ACKNOWLEDGE )
	{
		SGP_HEADER pAck;

		memcpy( pAck.szTag, SGP_TAG_2, 3 );
		pAck.nFlags		= 0;
		pAck.nSequence	= pHeader->nSequence;
		pAck.nPart		= pHeader->nPart;
		pAck.nCount		= 0;

		CNetwork::SendTo( m_hSocket[ 0 ], (const char*)&pAck, sizeof(pAck), pHost );
	}

	uint8_t nHash = SGPHostHash( pHost, pHeader->nSequence );

	CDatagramIn** pHash = m_pInputHash + ( nHash & DATAGRAM_HASH_MASK );

    CDatagramIn* pDG = *pHash;
	for ( ; pDG ; pDG = pDG->m_pNextHash )
	{
		if (	pDG->m_pHost.sin_addr.s_addr == pHost->sin_addr.s_addr &&
				pDG->m_pHost.sin_port == pHost->sin_port &&
				pDG->m_nSequence == pHeader->nSequence &&
				pDG->m_nCount == pHeader->nCount )
		{
			if ( pDG->Add( pHeader->nPart, &pHeader[1], nLength ) )
			{
				if ( CG2Packet* pPacket = pDG->ToG2Packet() )
				{
					try
					{
						m_nInPackets++;

						pPacket->OnPacket( pHost );
					}
					catch ( const CRazaException& )
					{
						#ifdef _DEBUG
							 pPacket->Debug( L"Malformed packet." );
						#endif
					}
					pPacket->Release();
				}

				// Keep it to check sequence numbers
			}

			return true;
		}
	}

	while ( m_pInputFree == nullptr || m_nBufferFree < pHeader->nCount )
	{
		if ( m_pInputLast == nullptr ) return false;
		Remove( m_pInputLast );
	}

	if ( m_nBufferFree < pHeader->nCount ) return false;

	pDG = m_pInputFree;

	pDG->Create( pHost, pHeader->nFlags, pHeader->nSequence, pHeader->nCount );

	for ( uint16_t nPart = 0 ; nPart < pDG->m_nCount ; nPart++ )
	{
		assert( pDG->m_pBuffer[ nPart ] == nullptr );
		pDG->m_pBuffer[ nPart ] = m_pBufferFree;
		m_pBufferFree = m_pBufferFree->m_pNext;
		m_nBufferFree--;
	}

	if ( pDG->Add( pHeader->nPart, &pHeader[1], nLength ) )
	{
		if ( CG2Packet* pPacket = pDG->ToG2Packet() )
		{
			try
			{
				m_nInPackets++;

				pPacket->OnPacket( pHost );
			}
			catch ( const CRazaException& )
			{
				#ifdef _DEBUG
					 pPacket->Debug( L"Malformed packet." );
				#endif
			}
			pPacket->Release();
		}

		// Don't remove it, keep it to check sequence numbers
	}

	// Always add it to the list

	pDG->m_pNextTime = nullptr;
	pDG->m_pPrevTime = m_pInputFirst;

	if ( m_pInputFirst )
		m_pInputFirst->m_pNextTime = pDG;
	else
		m_pInputLast = pDG;

	m_pInputFirst = pDG;
	m_pInputFree = pDG->m_pNextHash;

	if ( *pHash ) (*pHash)->m_pPrevHash = &pDG->m_pNextHash;
	pDG->m_pNextHash = *pHash;
	pDG->m_pPrevHash = pHash;
	*pHash = pDG;

	return true;
}

bool CDatagrams::OnReceiveSGP(const sockaddr_in6* pHost, const SGP_HEADER* pHeader, uint32_t nLength)
{
#ifdef DEBUG_UDP
#endif

	m_nInFrags++;

	if ( pHeader->nFlags & SGP_ACKNOWLEDGE )
	{
		SGP_HEADER pAck;

		memcpy( pAck.szTag, SGP_TAG_2, 3 );
		pAck.nFlags		= 0;
		pAck.nSequence	= pHeader->nSequence;
		pAck.nPart		= pHeader->nPart;
		pAck.nCount		= 0;

		CNetwork::SendTo( m_hSocket[ 0 ], (const char*)&pAck, sizeof(pAck), pHost );
	}

	uint8_t nHash = SGPHostHash( pHost, pHeader->nSequence );

	CDatagramIn** pHash = m_pInputHash + ( nHash & DATAGRAM_HASH_MASK );

    CDatagramIn* pDG = *pHash;
	for ( ; pDG ; pDG = pDG->m_pNextHash )
	{
		if (	IN6_ARE_ADDR_EQUAL( &pDG->m_pHostIPv6.sin6_addr, &pHost->sin6_addr ) &&
				pDG->m_pHostIPv6.sin6_port == pHost->sin6_port &&
				pDG->m_nSequence == pHeader->nSequence &&
				pDG->m_nCount == pHeader->nCount )
		{
			if ( pDG->Add( pHeader->nPart, &pHeader[1], nLength ) )
			{
				if ( CG2Packet* pPacket = pDG->ToG2Packet() )
				{
					try
					{
						m_nInPackets++;

						pPacket->OnPacket( pHost );
					}
					catch ( const CRazaException& )
					{
						#ifdef _DEBUG
							 pPacket->Debug( L"Malformed packet." );
						#endif
					}
					pPacket->Release();
				}

				// Keep it to check sequence numbers
			}

			return true;
		}
	}

	while ( m_pInputFree == nullptr || m_nBufferFree < pHeader->nCount )
	{
		if ( m_pInputLast == nullptr ) return false;
		Remove( m_pInputLast );
	}

	if ( m_nBufferFree < pHeader->nCount ) return false;

	pDG = m_pInputFree;

	pDG->Create( pHost, pHeader->nFlags, pHeader->nSequence, pHeader->nCount );

	for ( uint16_t nPart = 0 ; nPart < pDG->m_nCount ; nPart++ )
	{
		assert( pDG->m_pBuffer[ nPart ] == nullptr );
		pDG->m_pBuffer[ nPart ] = m_pBufferFree;
		m_pBufferFree = m_pBufferFree->m_pNext;
		m_nBufferFree--;
	}

	if ( pDG->Add( pHeader->nPart, &pHeader[1], nLength ) )
	{
		if ( CG2Packet* pPacket = pDG->ToG2Packet() )
		{
			try
			{
				m_nInPackets++;

				pPacket->OnPacket( pHost );
			}
			catch ( const CRazaException& )
			{
				#ifdef _DEBUG
					 pPacket->Debug( L"Malformed packet." );
				#endif
			}
			pPacket->Release();
		}

		// Don't remove it, keep it to check sequence numbers
	}

	// Always add it to the list

	pDG->m_pNextTime = nullptr;
	pDG->m_pPrevTime = m_pInputFirst;

	if ( m_pInputFirst )
		m_pInputFirst->m_pNextTime = pDG;
	else
		m_pInputLast = pDG;

	m_pInputFirst = pDG;
	m_pInputFree = pDG->m_pNextHash;

	if ( *pHash ) (*pHash)->m_pPrevHash = &pDG->m_pNextHash;
	pDG->m_pNextHash = *pHash;
	pDG->m_pPrevHash = pHash;
	*pHash = pDG;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams SGP acknowledgment handler

bool CDatagrams::OnAcknowledgeSGP(const sockaddr_in* pHost, const SGP_HEADER* pHeader, uint32_t /*nLength*/)
{
#ifdef DEBUG_UDP
#endif

	uint8_t nHash = SGPHostHash( pHost, pHeader->nSequence );

	CDatagramOut** pHash = m_pOutputHash + ( nHash & DATAGRAM_HASH_MASK );

	for ( CDatagramOut* pDG = *pHash ; pDG ; pDG = pDG->m_pNextHash )
	{
		if (	pDG->m_pHost.sin_addr.s_addr == pHost->sin_addr.s_addr &&
				pDG->m_pHost.sin_port == pHost->sin_port &&
				pDG->m_nSequence == pHeader->nSequence )
		{
			if ( pDG->Acknowledge( pHeader->nPart ) ) Remove( pDG );
		}
	}

	return true;
}

bool CDatagrams::OnAcknowledgeSGP(const sockaddr_in6* pHost, const SGP_HEADER* pHeader, uint32_t /*nLength*/)
{
#ifdef DEBUG_UDP
#endif

	uint8_t nHash = SGPHostHash( pHost, pHeader->nSequence );

	CDatagramOut** pHash = m_pOutputHash + ( nHash & DATAGRAM_HASH_MASK );

	for ( CDatagramOut* pDG = *pHash ; pDG ; pDG = pDG->m_pNextHash )
	{
		if (	IN6_ARE_ADDR_EQUAL( &pDG->m_pHostIPv6.sin6_addr, &pHost->sin6_addr ) &&
				pDG->m_pHostIPv6.sin6_port == pHost->sin6_port &&
				pDG->m_nSequence == pHeader->nSequence )
		{
			if ( pDG->Acknowledge( pHeader->nPart ) ) Remove( pDG );
		}
	}

	return true;
}
//////////////////////////////////////////////////////////////////////
// CDatagrams manage partial datagrams

void CDatagrams::ManagePartials()
{
	uint64_t tNow = uv_hrtime();

	for ( CDatagramIn* pDG = m_pInputLast ; pDG ; )
	{
		CDatagramIn* pNext = pDG->m_pNextTime;

		if ( tNow - pDG->m_tStarted > (uint64_t)Settings.Gnutella2.UdpInExpire * 1000000ull )
		{
			Remove( pDG );
		}

		pDG = pNext;
	}
}

//////////////////////////////////////////////////////////////////////
// CDatagrams remove a partiallly received datagram

void CDatagrams::Remove(CDatagramIn* pDG, bool bReclaimOnly)
{
	for ( int32_t nPart = 0 ; nPart < pDG->m_nCount ; nPart++ )
	{
		if ( pDG->m_pBuffer[ nPart ] )
		{
			pDG->m_pBuffer[ nPart ]->m_pNext = m_pBufferFree;
			m_pBufferFree = pDG->m_pBuffer[ nPart ];
			m_pBufferFree->Clear();
			pDG->m_pBuffer[ nPart ] = nullptr;
			m_nBufferFree++;
		}
	}

	if ( bReclaimOnly ) return;

	if ( pDG->m_pNextHash ) pDG->m_pNextHash->m_pPrevHash = pDG->m_pPrevHash;
	*(pDG->m_pPrevHash) = pDG->m_pNextHash;

	if ( pDG->m_pNextTime )
		pDG->m_pNextTime->m_pPrevTime = pDG->m_pPrevTime;
	else
		m_pInputFirst = pDG->m_pPrevTime;

	if ( pDG->m_pPrevTime )
		pDG->m_pPrevTime->m_pNextTime = pDG->m_pNextTime;
	else
		m_pInputLast = pDG->m_pNextTime;

	pDG->m_pNextHash = m_pInputFree;
	m_pInputFree = pDG;
}
