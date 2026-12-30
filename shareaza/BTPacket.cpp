#include "StdAfx.h"
#include "Shareaza.h"
#include "BENode.h"
#include "BTClient.h"
#include "BTPacket.h"
#include "Buffer.h"
#include "Datagrams.h"
#include "Download.h"
#include "Downloads.h"
#include "GProfile.h"
#include "HostCache.h"
#include "Network.h"
#include "Security.h"
#include "Settings.h"
#include "Transfers.h"

CDHT DHT;

extern "C"
{
	// Sources: https ://github.com/jech/dht
	// Info : http ://www.pps.univ-paris-diderot.fr/~jch/software/bittorrent/

	#pragma warning(push,2)

	#ifndef _CRT_SECURE_NO_WARNINGS
		#define _CRT_SECURE_NO_WARNINGS
	#endif

	#include "dht/dht.h"
	#include "dht/dht.c"

	#pragma warning(pop)

	// Callback functions:

	int32_t dht_blacklisted(const struct sockaddr *sa, int32_t salen)
	{
		if ( salen != sizeof( SOCKADDR_IN ) )
		{
			if ( salen != sizeof( SOCKADDR_IN6 ) )
				return 1;
			else
				return 0;
		}

		const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)sa;

		return ( pHost->sin_port == 0 ||
			Network.IsFirewalledAddress( &pHost->sin_addr, Settings.Connection.IgnoreOwnIP ) ||
			Network.IsReserved( &pHost->sin_addr ) ||
			Security.IsDenied( &pHost->sin_addr ) ) ? 1 : 0;
	}

	void dht_hash(void *hash_return, int32_t hash_size, const void *v1, int32_t len1, const void *v2, int32_t len2, const void *v3, int32_t len3)
	{
		CMD5 md5;
		md5.Add( v1, len1);
		md5.Add( v2, len2);
		md5.Add( v3, len3);
		md5.Finish();
		CMD5::Digest pDataMD5;
		md5.GetHash( (uint8_t*)&pDataMD5[ 0 ] );
		if ( hash_size > 16 )
			memset( (char*)hash_return + 16, 0, hash_size - 16 );
		memcpy( hash_return, &pDataMD5[ 0 ], ( hash_size > 16 ) ? 16 : hash_size );
	}

	int32_t dht_random_bytes(void *buf, size_t size)
	{
		return CryptGenRandom( theApp.m_hCryptProv, (uint32_t)size, (uint8_t*)buf ) ? 0 : -1;
	}

	int32_t dht_sendto(int32_t /*s*/, const void *buf, int32_t len, int32_t /*flags*/, const struct sockaddr *to, int32_t tolen)
	{
		if ( tolen != sizeof( SOCKADDR_IN ) )
		{
			if ( tolen != sizeof( SOCKADDR_IN6 ) )
				return -1;
			
			const SOCKADDR_IN6* pHost = (const SOCKADDR_IN6*)to;
			
			// TODO: Remove extra copy
			CBTPacket* pPacket = CBTPacket::New( BT_PACKET_EXTENSION, BT_EXTENSION_NOP, (const uint8_t*)buf, len );

			return Datagrams.Send( pHost, pPacket ) ?  len : -1;
		}

		const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)to;

		// TODO: Remove extra copy
		CBTPacket* pPacket = CBTPacket::New( BT_PACKET_EXTENSION, BT_EXTENSION_NOP, (const uint8_t*)buf, len );

		return Datagrams.Send( pHost, pPacket ) ?  len : -1;
	}
}

CDHT::CDHT()
	: m_bConnected( false )
{
}

void CDHT::Connect()
{
	if ( m_bConnected || ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return;

	Hashes::BtGuid oID = MyProfile.oGUIDBT;
	if ( dht_init( 0, 0, &oID[ 0 ], theApp.m_pBTVersion ) >= 0 )
	{
		std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

		int32_t nCount = 0;
		for ( CHostCacheRIterator i = HostCache.BitTorrent.RBegin() ; i != HostCache.BitTorrent.REnd(); ++i )
		{
			CHostCacheHostPtr pCache = (*i);

			if ( pCache->m_oBtGUID )
			{
				if ( pCache->IsIPv6Host() )
				{
					SOCKADDR_IN6 sa6 = { AF_INET6, htons( pCache->m_nPort ), 0, pCache->m_pAddressIPv6 };
					dht_insert_node( &pCache->m_oBtGUID[ 0 ], (sockaddr*)&sa6, sizeof( SOCKADDR_IN6 ) );
				}
				else
				{
					SOCKADDR_IN sa = { AF_INET, htons( pCache->m_nPort ), pCache->m_pAddress };
					dht_insert_node( &pCache->m_oBtGUID[ 0 ], (sockaddr*)&sa, sizeof( SOCKADDR_IN ) );
				}

				nCount++;
			}
		}

		if ( nCount == 0 )
			for ( CHostCacheIterator i = HostCache.BitTorrent.Begin() ; i != HostCache.BitTorrent.End() && nCount < 100; ++i )
			{
				CHostCacheHostPtr pCache = (*i);

				SOCKADDR_IN sa;
				if ( Network.Resolve( pCache->Address().c_str(), pCache->m_nPort, &sa ) ){
					uint8_t tid[4];
					make_tid(tid, "fn", 0);
					send_find_node( (sockaddr*)&sa, sizeof( SOCKADDR_IN ), tid, 4, &oID[ 0 ], 3, 0 );
				}
			}

		m_bConnected = true;
	}
}

void CDHT::Disconnect()
{
	if ( m_bConnected )
	{
		int32_t nCount = 100, nZero = 0;
		std::vector< SOCKADDR_IN > pHosts( nCount );
		std::vector< uint8_t > pIDs( nCount * Hashes::BtGuid::byteCount );
		if ( dht_get_nodes( pHosts.data(), pIDs.data(), &nCount, NULL, NULL, &nZero ) >= 0 )
		{
			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			for ( int32_t i = 0; i < nCount; ++i )
			{
				if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.Add( &pHosts[ i ].sin_addr, pHosts[ i].sin_port ) )
				{
					CopyMemory( &pCache->m_oBtGUID[ 0 ], &pIDs[ i * Hashes::BtGuid::byteCount ], Hashes::BtGuid::byteCount );
					pCache->m_oBtGUID.validate();
				}
			}
		}
		dht_uninit();

		m_bConnected = false;
	}
}

void CDHT::Search(const Hashes::BtHash& oBTH, bool bSeed, bool bAnnounce )
{
	if ( ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return;

	std::unique_lock< decltype(Network.m_pSection) > oLock( Network.m_pSection, std::defer_lock );
	if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
	{
		dht_search( &oBTH[ 0 ], ( bAnnounce ? Network.GetPort() : 0 ), bSeed, bSeed, AF_INET6, &CDHT::OnEvent, NULL );
		dht_search( &oBTH[ 0 ], ( bAnnounce ? Network.GetPort() : 0 ), bSeed, bSeed, AF_INET, &CDHT::OnEvent, NULL );
	}
}

bool CDHT::Ping(const IN_ADDR* pAddress, uint16_t nPort)
{
	if ( ! m_bConnected || ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return false;

	std::unique_lock< decltype(Network.m_pSection) > oNetworkLock( Network.m_pSection, std::defer_lock );
	if ( ! oNetworkLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;
	
	{
		std::unique_lock< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection, std::defer_lock );
		if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.Add( pAddress, nPort ) )
			{
				pCache->m_tConnect = static_cast< uint32_t >( time( NULL ) );
				if ( pCache->m_tAck == 0 )
					pCache->m_tAck = pCache->m_tConnect;

				HostCache.BitTorrent.m_nCookie++;
			}
		}
	}

	SOCKADDR_IN sa = { AF_INET, htons( nPort ), *pAddress };
	return dht_ping_node( (sockaddr*)&sa, sizeof( sa ) ) != -1;
}

bool CDHT::Ping(const IN6_ADDR* pAddress, uint16_t nPort)
{
	if ( ! m_bConnected || ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return false;

	std::unique_lock< decltype(Network.m_pSection) > oNetworkLock( Network.m_pSection, std::defer_lock );
	if ( ! oNetworkLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;
	
	{
		std::unique_lock< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection, std::defer_lock );
		if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.AddIPv6( pAddress, nPort ) )
			{
				pCache->m_tConnect = static_cast< uint32_t >( time( NULL ) );
				if ( pCache->m_tAck == 0 )
					pCache->m_tAck = pCache->m_tConnect;

				HostCache.BitTorrent.m_nCookie++;
			}
		}
	}

	SOCKADDR_IN6 sa = { AF_INET6, htons( nPort ), 0, *pAddress };
	return dht_ping_node( (sockaddr*)&sa, sizeof( sa ) ) != -1;
}

void CDHT::OnRun()
{
	if ( ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
	{
		if ( m_bConnected )
		{
			Disconnect();
		}
		return;
	}
	else
	{
		if ( ! m_bConnected )
		{
			Connect();
		}
	}

	int32_t nNodes = dht_nodes( AF_INET, NULL, NULL, NULL, NULL );
	if ( nNodes == 0 )
	{
		// Need a node
		std::unique_lock< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection, std::defer_lock );
		if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

			// Ping most recent node
			for ( CHostCacheIterator i = HostCache.BitTorrent.Begin(); i != HostCache.BitTorrent.End(); ++i )
			{
				CHostCacheHostPtr pCache = (*i);

				if ( pCache->CanConnect( tNow ) )
				{
					pCache->ConnectTo( TRUE );
					break;
				}
			}
		}
	}

	time_t tosleep = 0;
	dht_periodic( NULL, 0, NULL, 0, &tosleep, &CDHT::OnEvent, NULL );
}

void CDHT::OnPacket(const SOCKADDR_IN* pHost, CBTPacket* pPacket)
{
	if ( ! m_bConnected || ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return;

	// TODO: Remove extra copy
	CBuffer pBufffer;
	pPacket->ToBuffer( &pBufffer, false );
	pBufffer.Add( "", 1 );	// zero terminated

	time_t tosleep = 0;
	dht_periodic( pBufffer.m_pBuffer, pBufffer.m_nLength - 1, (sockaddr*)pHost, sizeof( SOCKADDR_IN ), &tosleep, &CDHT::OnEvent, NULL );
}

void CDHT::OnPacket(const SOCKADDR_IN6* pHost, CBTPacket* pPacket)
{
	if ( ! m_bConnected || ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return;

	// TODO: Remove extra copy
	CBuffer pBufffer;
	pPacket->ToBuffer( &pBufffer, false );
	pBufffer.Add( "", 1 );	// zero terminated

	time_t tosleep = 0;
	dht_periodic( pBufffer.m_pBuffer, pBufffer.m_nLength - 1, (sockaddr*)pHost, sizeof( SOCKADDR_IN6 ), &tosleep, &CDHT::OnEvent, NULL );
}

void CDHT::OnEvent(void* /*closure*/, int32_t evt, const uint8_t* info_hash, const void* data, size_t data_len)
{
	switch ( evt )
	{
	case DHT_EVENT_ADDED:
	case DHT_EVENT_SENT:
		if ( data_len == sizeof( SOCKADDR_IN ) )
		{
			const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)data;

			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			// Node just added
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.Add( &pHost->sin_addr, htons( pHost->sin_port ) ) )
			{
				CopyMemory( &pCache->m_oBtGUID[ 0 ], info_hash, Hashes::BtGuid::byteCount );
				pCache->m_oBtGUID.validate();

				HostCache.BitTorrent.m_nCookie++;
			}
		}
		else if( data_len == sizeof( SOCKADDR_IN6 ) )
		{
			const SOCKADDR_IN6* pHost = (const SOCKADDR_IN6*)data;

			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			// Node just added
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.AddIPv6( &pHost->sin6_addr, htons( pHost->sin6_port ) ) )
			{
				CopyMemory( &pCache->m_oBtGUID[ 0 ], info_hash, Hashes::BtGuid::byteCount );
				pCache->m_oBtGUID.validate();

				HostCache.BitTorrent.m_nCookie++;
			}
		}
		break;

	case DHT_EVENT_REPLY:
		if ( data_len == sizeof( SOCKADDR_IN ) )
		{
			// Assume UDP is stable
			Datagrams.SetStable();

			const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)data;

			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			// Got reply from node
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.OnSuccess( &pHost->sin_addr, htons( pHost->sin_port ) ) )
			{
				pCache->m_tAck = 0;

				HostCache.BitTorrent.m_nCookie++;
			}
		}
		else if ( data_len == sizeof( SOCKADDR_IN6 ) )
		{
			// Assume UDP is stable
			Datagrams.SetStableIPv6();

			const SOCKADDR_IN6* pHost = (const SOCKADDR_IN6*)data;

			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			// Got reply from node
			if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.OnSuccess( &pHost->sin6_addr, htons( pHost->sin6_port ) ) )
			{
				pCache->m_tAck = 0;

				HostCache.BitTorrent.m_nCookie++;
			}
		}
		break;

	case DHT_EVENT_REMOVED:
		if ( data_len == sizeof( SOCKADDR_IN ) )
		{
			const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)data;
			
			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			HostCache.BitTorrent.Remove( &pHost->sin_addr );

			HostCache.BitTorrent.m_nCookie++;
		}
		else if ( data_len == sizeof( SOCKADDR_IN6 ) )
		{
			const SOCKADDR_IN6* pHost = (const SOCKADDR_IN6*)data;

			std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

			HostCache.BitTorrent.Remove( &pHost->sin6_addr );

			HostCache.BitTorrent.m_nCookie++;
		}
		break;

	case DHT_EVENT_VALUES:
		{
			std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );
			if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
			{
				Hashes::BtHash oHash;
				CopyMemory( &oHash[ 0 ], info_hash, Hashes::BtHash::byteCount );
				oHash.validate();

				if ( CDownload* pDownload = Downloads.FindByBTH( oHash ) )
				{
					size_t nCount = data_len / 6;
					for ( size_t i = 0; i < nCount; ++i )
					{
						const char* p = &((const char*)data)[ i * 6 ];
						pDownload->AddSourceBT( Hashes::BtGuid(), (IN_ADDR*)p, ntohs( *(uint16_t*)(p + 4) ) );
					}
				}
			}
		}
		break;
	case DHT_EVENT_VALUES6:
		{
			std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );
			if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
			{
				Hashes::BtHash oHash;
				CopyMemory( &oHash[ 0 ], info_hash, Hashes::BtHash::byteCount );
				oHash.validate();

				if ( CDownload* pDownload = Downloads.FindByBTH( oHash ) )
				{
					size_t nCount = data_len / 18;
					for ( size_t i = 0; i < nCount; ++i )
					{
						const char* p = &((const char*)data)[ i * 18 ];
						pDownload->AddSourceBT( Hashes::BtGuid(), (IN6_ADDR*)p, ntohs( *(uint16_t*)(p + 16) ) );
					}
				}
			}
		}
		break;

	case DHT_EVENT_SEARCH_DONE:
	case DHT_EVENT_SEARCH_DONE6:
	default:
		break;
	}
}

CBTPacket::CBTPacketPool CBTPacket::POOL;

//////////////////////////////////////////////////////////////////////
// CBTPacket construction

CBTPacket::CBTPacket()
	: CPacket		( PROTOCOL_BT )
	, m_nType		( BT_PACKET_EXTENSION )
	, m_nExtension	( BT_EXTENSION_NOP )
	, m_pNode		( new CBENode() )
{
}

CBTPacket::~CBTPacket()
{
	delete m_pNode;
}

void CBTPacket::Reset()
{
	CPacket::Reset();

	m_nType			= BT_PACKET_EXTENSION;
	m_nExtension	= BT_EXTENSION_NOP;
	delete m_pNode;
	m_pNode = new CBENode();
}

CBTPacket* CBTPacket::New(uint8_t nType, uint8_t nExtension, const uint8_t* pBuffer, uint32_t nLength)
{
	CBTPacket* pPacket = (CBTPacket*)POOL.New();
	assert( pPacket && pPacket->m_pNode );
	if ( pPacket )
	{
		pPacket->m_nType = nType;
		pPacket->m_nExtension = nExtension;
		if ( pBuffer && nLength )
		{
			uint32_t nRead = 0;
			if ( IsEncoded( nType ) )
			{
				delete pPacket->m_pNode;
				pPacket->m_pNode = CBENode::Decode( pBuffer, nLength, &nRead );
				if ( ! pPacket->m_pNode )
				{
					pPacket->Release();
					return NULL;
				}
			}
			// Read rest of packet (if any) as raw data
			if ( nLength > nRead )
			{
				if ( ! pPacket->Write( pBuffer + nRead, nLength - nRead ) )
				{
					pPacket->Release();
					return NULL;
				}
			}
		}
	}
	return pPacket;
}

bool CBTPacket::HasEncodedData() const
{
	return m_pNode && ! m_pNode->IsType( CBENode::beNull );
}

//////////////////////////////////////////////////////////////////////
// CBTPacket serialize

void CBTPacket::ToBuffer(CBuffer* pBuffer, bool /*bTCP*/)
{
	if ( m_nType == BT_PACKET_KEEPALIVE )
	{
		// Keep-Alive packet
		uint32_t nZero = 0;
		pBuffer->Add( &nZero, 4 );
	}
	else if ( m_nType == BT_PACKET_EXTENSION && m_nExtension == BT_EXTENSION_NOP )
	{
		// Packet without header
		if ( HasEncodedData() )
		{
			m_pNode->Encode( pBuffer );
		}
		pBuffer->Add( m_pBuffer, m_nLength );
	}
	else
	{
		// Full packet

		// Reserve memory for packet length field
		uint32_t nZero = 0;
		pBuffer->Add( &nZero, 4 );
		uint32_t nOldLength = pBuffer->m_nLength;

		// Add packet type
		pBuffer->Add( &m_nType, 1 );

		if ( m_nType == BT_PACKET_EXTENSION )
		{
			// Add packet extension
			pBuffer->Add( &m_nExtension, 1 );
		}

		// Add bencoded data
		if ( HasEncodedData() )
		{
			m_pNode->Encode( pBuffer );
		}

		// Add payload
		pBuffer->Add( m_pBuffer, m_nLength );

		// Set packet total length
		*(uint32_t*)( pBuffer->m_pBuffer + nOldLength - 4 ) =
			swapEndianess( pBuffer->m_nLength - nOldLength );
	}

	assert( pBuffer->m_nLength );
}

CBTPacket* CBTPacket::ReadBuffer(CBuffer* pBuffer)
{
	uint32_t nLength = (uint32_t) - 1;
	bool bKeepAlive = false;
	bool bValid = true;

	// Skip subsequent keep-alive packets
	do
	{
		if ( pBuffer->m_nLength < sizeof( uint32_t ) )
			bValid = false;
		else
		{
			nLength = transformFromBE( pBuffer->ReadDWORD() );
			if ( pBuffer->m_nLength - sizeof( uint32_t ) < nLength )
				bValid = false;
		}

		if ( !bKeepAlive && nLength == 0 )
			bKeepAlive = true;

		if ( bValid )
			pBuffer->Remove( sizeof( uint32_t ) );		// remove size marker
	}
	while ( bKeepAlive && bValid && nLength == 0 );

	CBTPacket* pPacket = NULL;
	if ( bKeepAlive )
	{
		pPacket = CBTPacket::New( BT_PACKET_KEEPALIVE );
	}
	else if ( bValid )
	{
		if ( pBuffer->m_pBuffer[ 0 ] == BT_PACKET_EXTENSION )
		{
			// Read extension packet
			pPacket = CBTPacket::New( BT_PACKET_EXTENSION,
				pBuffer->m_pBuffer[ 1 ], pBuffer->m_pBuffer + 2, nLength - 2 );
		}
		else
		{
			// Read standard packet
			pPacket = CBTPacket::New( pBuffer->m_pBuffer[ 0 ],
				BT_EXTENSION_NOP, pBuffer->m_pBuffer + 1, nLength - 1 );
		}

		pBuffer->Remove( nLength );
	}

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CBTPacket debugging
void CBTPacket::SmartDump(const SOCKADDR_IN* pAddress, BOOL bUDP, BOOL bOutgoing, DWORD_PTR nNeighbourUnique)
{
	switch ( m_nType )
	{
	case BT_PACKET_REQUEST:
	case BT_PACKET_PIECE:
	case BT_PACKET_HAVE:
		// Ignore uninterested packets
		return;
	}

	CPacket::SmartDump( pAddress, bUDP, bOutgoing, nNeighbourUnique );
}

void CBTPacket::SmartDump(const SOCKADDR_IN6* pAddress, BOOL bUDP, BOOL bOutgoing, DWORD_PTR nNeighbourUnique)
{
	switch ( m_nType )
	{
	case BT_PACKET_REQUEST:
	case BT_PACKET_PIECE:
	case BT_PACKET_HAVE:
		// Ignore uninterested packets
		return;
	}

	CPacket::SmartDump( pAddress, bUDP, bOutgoing, nNeighbourUnique );
}

std::wstring CBTPacket::GetType() const
{
	std::wstring sType;
	switch ( m_nType )
	{
	case BT_PACKET_CHOKE:
		sType = L"Choke";
		break;
	case BT_PACKET_UNCHOKE:
		sType = L"Unchoke";
		break;
	case BT_PACKET_INTERESTED:
		sType = L"Interested";
		break;
	case BT_PACKET_NOT_INTERESTED:
		sType = L"NotInterested";
		break;
	case BT_PACKET_HAVE:
		sType = L"Have";
		break;
	case BT_PACKET_BITFIELD:
		sType = L"Bitfield";
		break;
	case BT_PACKET_REQUEST:
		sType = L"Request";
		break;
	case BT_PACKET_PIECE:
		sType = L"Piece";
		break;
	case BT_PACKET_CANCEL:
		sType = L"Cancel";
		break;
	case BT_PACKET_DHT_PORT:
		sType = L"DHT port";
		break;
	case BT_PACKET_EXTENSION:
		switch( m_nExtension )
		{
		case BT_EXTENSION_HANDSHAKE:
			sType = L"Handshake";
			break;
		case BT_EXTENSION_NOP:
			{
				CBENode* m_pNodeQ = m_pNode->GetNode("q");
				if ( m_pNodeQ )
					sType = L"DHT " + std::wstring( (const char*) m_pNodeQ->m_pValue, (const char*) m_pNodeQ->m_pValue + m_pNodeQ->m_nValue );
				else
					sType = L"DHT";
			}
			break;
		default:
			sType = std::format( L"Ext {:02}",  m_nExtension  );
		}
		break;
	case BT_PACKET_HANDSHAKE:
		sType = L"ExtHandshake";
		break;
	case BT_PACKET_SOURCE_REQUEST:
		sType = L"SrcRequest";
		break;
	case BT_PACKET_SOURCE_RESPONSE:
		sType = L"SrcResponse";
		break;
	case BT_PACKET_KEEPALIVE:
		sType = L"Keep-Alive";
		break;
	default:
		sType = std::to_wstring( m_nType );
	}
	return sType;
}

std::wstring CBTPacket::ToHex() const
{
	return CPacket::ToHex();
}

std::wstring CBTPacket::ToASCII() const
{
	switch ( m_nType )
	{
	case BT_PACKET_DHT_PORT:
		{
			std::wstring sPort;
			sPort = std::format( L"port: {}",  ntohs( *(uint16_t*)m_pBuffer )  );
			return sPort;
		}
	case BT_PACKET_BITFIELD:
		{
			std::wstring sLength;
			sLength = std::format( L"length: {} bytes",  m_nLength  );
			return sLength;
		}
	}

	return HasEncodedData() ? m_pNode->Encode() : CPacket::ToASCII();
}

BOOL CBTPacket::OnPacket(const SOCKADDR_IN* pHost)
{
	assert( m_nType == BT_PACKET_EXTENSION );
	assert( m_nExtension == BT_EXTENSION_NOP );

	SmartDump( pHost, TRUE, FALSE );

	if ( ! m_pNode->IsType( CBENode::beDict ) )
		return FALSE;

	if ( ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return TRUE;

	const CBENode* pYourIPPort = m_pNode->GetNode( BT_DICT_YOURIPPORT );
	if ( pYourIPPort && pYourIPPort->IsType( CBENode::beString ) )
	{
		if ( pYourIPPort->m_nValue == 6 )
		{
			// IPv4
			Network.AcquireLocalAddress( *(const IN_ADDR*)pYourIPPort->m_pValue, 0, &pHost->sin_addr );

			// Port
			u_short* pPort = ( (u_short*) pYourIPPort->m_pValue ) + 2;

			if ( Network.GetPort() == ntohs( *pPort ) && ! Datagrams.IsStable() )
			{
				std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );
				const char* pszHostAddr = inet_ntoa( pHost->sin_addr );
			CHostCacheHostPtr pCache = HostCache.BitTorrent.Find( std::wstring( pszHostAddr, pszHostAddr + strlen( pszHostAddr ) ).c_str() );
			//If we firewaled than we can't get udp packed from host that we don't send it
				if ( ! pCache )
					Datagrams.SetStable();
			}
			else if ( Network.m_pHost.sin_port != *pPort )
			{
				Datagrams.SetStable( FALSE );
			}
		}
	}

	{
		std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

		if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.OnSuccess( &pHost->sin_addr, htons( pHost->sin_port ) ) )
		{
			// Get version
			const CBENode* pVersion = m_pNode->GetNode( BT_DICT_VENDOR );
			if ( pVersion && pVersion->IsType( CBENode::beString ) )
			{
				pCache->m_sName = CBTClient::GetAzureusStyleUserAgent( (LPBYTE)pVersion->m_pValue, 4 );
			}

			HostCache.BitTorrent.m_nCookie++;
		}
	}

	const CBENode* pYourIP = m_pNode->GetNode( BT_DICT_YOURIP );
	if ( pYourIP && pYourIP->IsType( CBENode::beString ) )
	{
		if ( pYourIP->m_nValue == 4 )
		{
			// IPv4
			Network.AcquireLocalAddress( *(const IN_ADDR*)pYourIP->m_pValue, 0, &pHost->sin_addr );
		}
	}

	DHT.OnPacket( pHost, this );

	return TRUE;
}

BOOL CBTPacket::OnPacket(const SOCKADDR_IN6* pHost)
{
	assert( m_nType == BT_PACKET_EXTENSION );
	assert( m_nExtension == BT_EXTENSION_NOP );

	SmartDump( pHost, TRUE, FALSE );

	if ( ! m_pNode->IsType( CBENode::beDict ) )
		return FALSE;

	if ( ! Settings.BitTorrent.EnableToday || ! Settings.BitTorrent.EnableDHT )
		return TRUE;

	{
		std::lock_guard< decltype(HostCache.BitTorrent.m_pSection) > oLock( HostCache.BitTorrent.m_pSection );

		if ( CHostCacheHostPtr pCache = HostCache.BitTorrent.OnSuccess( &pHost->sin6_addr, htons( pHost->sin6_port ) ) )
		{
			// Get version
			const CBENode* pVersion = m_pNode->GetNode( BT_DICT_VENDOR );
			if ( pVersion && pVersion->IsType( CBENode::beString ) )
			{
				pCache->m_sName = CBTClient::GetAzureusStyleUserAgent( (LPBYTE)pVersion->m_pValue, 4 );
			}

			HostCache.BitTorrent.m_nCookie++;
		}
	}

	const CBENode* pYourIPPort = m_pNode->GetNode( BT_DICT_YOURIPPORT );
	if ( pYourIPPort && pYourIPPort->IsType( CBENode::beString ) )
	{
		if ( pYourIPPort->m_nValue == 18 )
		{
			// IPv6
			Network.AcquireLocalAddress( *(const IN6_ADDR*)pYourIPPort->m_pValue, 0, &pHost->sin6_addr );

			// Port
			u_short* pPort = ( (u_short*) pYourIPPort->m_pValue ) + 8;

			assert( *pPort == Network.m_pHostIPv6.sin6_port );
		}
	}

	const CBENode* pYourIP = m_pNode->GetNode( BT_DICT_YOURIP );
	if ( pYourIP && pYourIP->IsType( CBENode::beString ) )
	{
		if ( pYourIP->m_nValue == 16 )
		{
			// IPv6
			Network.AcquireLocalAddress( *(const IN6_ADDR*)pYourIP->m_pValue, 0, &pHost->sin6_addr );
		}
	}

	Datagrams.SetStableIPv6();

	DHT.OnPacket( pHost, this );

	return TRUE;
}

