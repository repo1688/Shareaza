#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Transfers.h"
#include "EDClient.h"
#include "EDClients.h"
#include "EDPacket.h"

#include "Network.h"
#include "Security.h"
#include "Datagrams.h"
#include "Downloads.h"
#include "QueryHit.h"
#include "SearchManager.h"

#include "HostCache.h"

CEDClients EDClients;

//////////////////////////////////////////////////////////////////////
// CEDClients construction

CEDClients::CEDClients() :
	m_pFirst			( nullptr )
,	m_pLast				( nullptr )
,	m_nCount			( 0 )
,	m_tLastRun			( 0ul )
,	m_tLastMaxClients	( 0ul )
{
}

CEDClients::~CEDClients()
{
	Clear();
}

void CEDClients::Add(CEDClient* pClient)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( pClient->m_pEdPrev == nullptr );
	assert( pClient->m_pEdNext == nullptr );

	pClient->m_pEdPrev = m_pLast;
	pClient->m_pEdNext = nullptr;

	if ( m_pLast != nullptr )
	{
		m_pLast->m_pEdNext = pClient;
		m_pLast = pClient;
	}
	else
	{
		m_pFirst = m_pLast = pClient;
	}

	++m_nCount;
}

void CEDClients::Remove(CEDClient* pClient)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( m_nCount > 0 );

	if ( pClient->m_pEdPrev != nullptr )
		pClient->m_pEdPrev->m_pEdNext = pClient->m_pEdNext;
	else
		m_pFirst = pClient->m_pEdNext;

	if ( pClient->m_pEdNext != nullptr )
		pClient->m_pEdNext->m_pEdPrev = pClient->m_pEdPrev;
	else
		m_pLast = pClient->m_pEdPrev;

	--m_nCount;
}

void CEDClients::Clear()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( CEDClient* pClient = m_pFirst ; pClient ; )
	{
		CEDClient* pNext = pClient->m_pEdNext;
		pClient->Remove();
		pClient = pNext;
	}

	assert( m_pFirst == nullptr );
	assert( m_pLast == nullptr );
	assert( m_nCount == 0 );
}

int32_t CEDClients::GetCount() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return m_nCount;
}

//////////////////////////////////////////////////////////////////////
// CEDClients push connection setup
//
// This function is a callback from the Network thread. Destruction of the
// object is called from the Tranfers thread.

bool CEDClients::PushTo(uint32_t nClientID, uint16_t nClientPort)
{
	// Lock this object until we are finished with it
	std::lock_guard< decltype(m_pSection) > oCEDClientsLock( m_pSection );

	// Set up connection object
	CEDClient* pClient = Connect( nClientID, nClientPort, nullptr, 0, Hashes::Guid() );

	// Set up failed
	if ( pClient == nullptr )
		return false;

	// Signal that this client has requested a callback
	pClient->m_bCallbackRequested = true;

	// Log request

	// Set up succeeded
	return true;
}

//////////////////////////////////////////////////////////////////////
// CEDClients connection setup

CEDClient* CEDClients::Connect(uint32_t nClientID, uint16_t nClientPort, in_addr* pServerAddress, uint16_t nServerPort, const Hashes::Guid& oGUID)
{
	CEDClient* pClient = nullptr;

	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		if ( oGUID )
		{
			pClient = GetByGUID( oGUID );
			if ( pClient )
				return pClient;
		}

		if ( IsFull() )
			return nullptr;

		if ( CEDPacket::IsLowID( nClientID ) )
		{
			if ( pServerAddress == nullptr || nServerPort == 0 )
				return nullptr;

			pClient = GetByID( nClientID, pServerAddress, oGUID );
		}
		else
		{
			if ( Security.IsDenied( (in_addr*)&nClientID ) )
				return nullptr;

			pClient = GetByID( nClientID, nullptr, oGUID );
		}
	}

	if ( pClient == nullptr )
	{
		pClient = new CEDClient();
		pClient->ConnectTo( nClientID, nClientPort, pServerAddress, nServerPort, oGUID );
	}

	return pClient;
}

//////////////////////////////////////////////////////////////////////
// CEDClients find by client ID and/or GUID

CEDClient* CEDClients::GetByIP(const in_addr* pAddress) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if ( pClient->m_pHost.sin_addr.s_addr == pAddress->s_addr )
			return pClient;
	}

	return nullptr;
}

CEDClient* CEDClients::GetByID(uint32_t nClientID, in_addr* pServer, const Hashes::Guid& oGUID) const
{
	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if ( pServer && pClient->m_pServer.sin_addr.s_addr != pServer->s_addr )
			continue;

		if ( pClient->m_nClientID == nClientID )
		{
			if ( !oGUID || validAndEqual( pClient->m_oGUID, oGUID ) )
				return pClient;
		}
	}

	return nullptr;
}

CEDClient* CEDClients::GetByGUID(const Hashes::Guid& oGUID) const
{
	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if ( validAndEqual( pClient->m_oGUID, oGUID ) ) return pClient;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CEDClients merge

bool CEDClients::Merge(CEDClient* pClient)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( pClient != nullptr );

	for ( CEDClient* pOther = m_pFirst ; pOther ; pOther = pOther->m_pEdNext )
	{
		if ( pOther != pClient && pOther->Equals( pClient ) )
		{
			pClient->Merge( pOther );
			pOther->Remove();
			return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CEDClients full test

bool CEDClients::IsFull(const CEDClient* pCheckThis)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// Count the number of connected clients
	uint32_t nCount = 0;
	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if ( pClient->IsValid() )
			++nCount;
	}

	// Get the current time
	uint64_t tNow = uv_hrtime();

	// If there are more clients current connected than there should be, set the full timer
	if ( nCount >= Settings.eDonkey.MaxLinks )
		m_tLastMaxClients = tNow;

	// If we have not been full in the past 2 seconds, then we're okay to start new connections
	if ( tNow - m_tLastMaxClients > 2000ull * 1000000ull )
		return false;

	// If we're checking a client that's already connected, say we aren't full. (don't drop it)
	if ( pCheckThis && pCheckThis->IsValid() )
		return false;

	// We're too full to start new connections
	return true;
}

bool CEDClients::IsOverloaded() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t nCount = 0;

	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if ( pClient->IsValid() ) nCount++;
	}

	return ( nCount >= ( Settings.eDonkey.MaxLinks + 25 ) );
}

bool CEDClients::IsMyDownload(const CDownloadTransferED2K* pDownload) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( CEDClient* pClient = m_pFirst ; pClient ; pClient = pClient->m_pEdNext )
	{
		if( pClient->m_pDownloadTransfer == pDownload )
			return true;
	}
	return false;
}

//////////////////////////////////////////////////////////////////////
// CEDClients run

void CEDClients::OnRun()
{
	uint64_t tNow = uv_hrtime();

	// Delay to limit the rate of ed2k packets being sent.
	// keep ed2k transfers under 10 KB/s per source
	if ( tNow - m_tLastRun < (uint64_t)Settings.eDonkey.PacketThrottle * 1000000ull )
		return;

	std::unique_lock< decltype(Transfers.m_pSection) > oCTranfersLock( Transfers.m_pSection, std::defer_lock );
	if ( ! oCTranfersLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return;

	std::unique_lock< decltype(m_pSection) > oCEDClientsLock( m_pSection, std::defer_lock );
	if ( ! oCEDClientsLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return;

	for ( CEDClient* pClient = m_pFirst ; pClient ; )
	{
		CEDClient* pNext = pClient->m_pEdNext;
		pClient->OnRunEx( tNow );
		pClient = pNext;
	}

	m_tLastRun = tNow;
}

//////////////////////////////////////////////////////////////////////
// CEDClients accept new connections

bool CEDClients::OnAccept(CConnection* pConnection)
{
	if ( ! Network.IsConnected() || ( Settings.Connection.RequireForTransfers && ! Settings.eDonkey.EnableToday ) )
	{
		return false;
	}

	std::unique_lock< decltype(Transfers.m_pSection) > oTransfersLock( Transfers.m_pSection, std::defer_lock );
	if ( oTransfersLock.try_lock_for( std::chrono::milliseconds(250) ) )
	{
		std::unique_lock< decltype(m_pSection) > oEDClientsLock( m_pSection, std::defer_lock );
		if ( oEDClientsLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			if ( IsFull() )
			{
				// Even if we're full, we still need to accept connections from clients we have queued, etc
				if ( ( GetByIP( &pConnection->m_pHost.sin_addr ) == nullptr ) || ( IsOverloaded() ) )
				{
					return false;
				}
				else
				{
				}
			}

			if ( CEDClient* pClient = new CEDClient() )
			{
				pClient->AttachTo( pConnection );
			}
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CEDClients process UDP Packets

bool CEDClients::OnPacket(const sockaddr_in* pHost, CEDPacket* pPacket)
{
	pPacket->SmartDump( pHost, true, false );

	if ( pPacket->m_nEdProtocol == ED2K_PROTOCOL_EDONKEY )
	{
		switch ( pPacket->m_nType )
		{
		case ED2K_S2CG_SERVERSTATUS:
			return OnServerStatus( pHost, pPacket );

		case ED2K_S2CG_SEARCHRESULT:
		case ED2K_S2CG_FOUNDSOURCES:
			return OnServerSearchResult( pHost, pPacket );

#ifdef _DEBUG
		default:
			std::wstring tmp;
			tmp = std::format( L"Unknown packet from {}:{}.",  WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(),  htons( pHost->sin_port )  );
			pPacket->Debug( tmp.c_str() );
#endif // _DEBUG
		}
	}
	else
	{
		std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
		if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			return false;
		}

		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		switch ( pPacket->m_nType )
		{
		case ED2K_C2C_UDP_REASKFILEPING:
			if ( CEDClient* pClient = GetByIP( &pHost->sin_addr ) )
			{
				pClient->m_nUDP = ntohs( pHost->sin_port );

				if ( ! pClient->OnUdpReask( pPacket ) )
				{
					Datagrams.Send( pHost, CEDPacket::New( ED2K_C2C_UDP_FILENOTFOUND, ED2K_PROTOCOL_EMULE ) );
				}
			}
			else
			{
				Datagrams.Send( pHost, CEDPacket::New( ED2K_C2C_UDP_FILENOTFOUND, ED2K_PROTOCOL_EMULE ) );
			}
			break;

		case ED2K_C2C_UDP_REASKACK:
			if ( CEDClient* pClient = GetByIP( &pHost->sin_addr ) )
			{
				pClient->m_nUDP = ntohs( pHost->sin_port );
				pClient->OnUdpReaskAck( pPacket );
			}
			break;

		case ED2K_C2C_UDP_QUEUEFULL:
			if ( CEDClient* pClient = GetByIP( &pHost->sin_addr ) )
			{
				pClient->m_nUDP = ntohs( pHost->sin_port );
				pClient->OnUdpQueueFull( pPacket );
			}
			break;

		case ED2K_C2C_UDP_FILENOTFOUND:
			if ( CEDClient* pClient = GetByIP( &pHost->sin_addr ) )
			{
				pClient->m_nUDP = ntohs( pHost->sin_port );
				pClient->OnUdpFileNotFound( pPacket );
			}
			break;

	#ifdef _DEBUG
		default:
			std::wstring tmp;
			tmp = std::format( L"Unknown packet from {}:{}.",  WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(),  htons( pHost->sin_port )  );
			pPacket->Debug( tmp.c_str() );
	#endif // _DEBUG
		}
	}
	return true;
}

bool CEDClients::OnServerStatus(const sockaddr_in* pHost, CEDPacket* pPacket)
{
	uint32_t nLen = pPacket->GetRemaining();
	if ( nLen < 4 )
		return false;

	// Read in and check the key value to make sure we requested this update
	uint32_t nKey = pPacket->ReadLongLE();

	std::lock_guard< decltype(HostCache.eDonkey.m_pSection) > oLock( HostCache.eDonkey.m_pSection );

	CHostCacheHostPtr pServer = HostCache.eDonkey.Find( &pHost->sin_addr );
	if ( pServer == nullptr )
	{
		return false;
	}
	if ( pServer->m_nKeyValue != nKey )
	{
		return false;
	}

	// Assume UDP is stable
	Datagrams.SetStable();

	// Read in the status packet
	uint32_t nUsers = 0, nMaxUsers = 0, nFileLimit = 1000, nUDPFlags = 0;
	if ( nLen >= 12 )
	{
		// Current users and files indexed
		nUsers = pPacket->ReadLongLE();
		pPacket->ReadLongLE();
	}
	if ( nLen >= 16 )
	{
		// Maximum users allowed
		nMaxUsers = pPacket->ReadLongLE();
	}
	if ( nLen >= 24 )
	{
		// Client file limit. (Maximum files you can send to the server)
		nFileLimit = pPacket->ReadLongLE();	// Soft limit. (Files over this are ignored)
		pPacket->ReadLongLE();				// 'Hard' limit. (Obey previous, it saves bandwidth)
	}
	if ( nLen >= 28 )
	{
		// UDP Flags. (This is important, it determines search types, etc)
		nUDPFlags = pPacket->ReadLongLE();
	}
	if ( nLen >= 32 )
	{
		// Low ID users.
		pPacket->ReadLongLE(); // We don't use this
	}
	if ( nLen >= 40 )
	{
		// UDP Obfuscation Port
		pPacket->ReadShortLE(); // We don't use this
		// TCP Obfuscation Port
		pPacket->ReadShortLE(); // We don't use this
		// Server Key
		pPacket->ReadLongLE(); // We don't use this
	}

	// Update the server variables
	pServer->m_tAck			= 0;
	pServer->m_nFailures	= 0;
	pServer->m_tFailure		= 0;
	pServer->m_bCheckedLocally	= true;
	pServer->m_nUserCount	= nUsers;
	pServer->m_nUserLimit	= nMaxUsers;
	pServer->m_nFileLimit	= nFileLimit;
	pServer->m_nUDPFlags	= nUDPFlags;

	if ( pServer->Seen() < pServer->m_tStats )
		HostCache.eDonkey.Update( pServer, 0, pServer->m_tStats );
	if ( nUDPFlags & ED2K_SERVER_UDP_UNICODE )
		pServer->m_nTCPFlags |= ED2K_SERVER_TCP_UNICODE;
	if ( nUDPFlags & ED2K_SERVER_UDP_GETSOURCES2 )
		pServer->m_nTCPFlags |= ED2K_SERVER_TCP_GETSOURCES2;

	HostCache.eDonkey.Update( pServer );

	return true;
}

bool CEDClients::OnServerSearchResult(const sockaddr_in* pHost, CEDPacket* pPacket)
{
	std::lock_guard< decltype(HostCache.eDonkey.m_pSection) > oLock( HostCache.eDonkey.m_pSection );

	CHostCacheHostPtr pServer = HostCache.eDonkey.Find( &pHost->sin_addr );
	if ( pServer == nullptr )
	{
		return false;
	}

	sockaddr_in pAddress = {};
	pAddress.sin_addr = pServer->m_pAddress;
	pAddress.sin_port = htons( pServer->m_nPort + 4 );

	// Check server details in host cache
	uint32_t nServerFlags = ( pServer && pServer->m_nUDPFlags ) ? pServer->m_nUDPFlags : Settings.eDonkey.DefaultServerFlags;

	// Decode packet and create hits
	if ( CQueryHit* pHits = CQueryHit::FromEDPacket( pPacket, &pAddress, nServerFlags ) )
	{
		// Assume UDPis stable
		Datagrams.SetStable();

		// Update the server variables
		pServer->m_tAck			= 0;
		pServer->m_nFailures	= 0;
		pServer->m_tFailure		= 0;
		pServer->m_bCheckedLocally	= true;

		HostCache.eDonkey.Update( pServer );

		if ( pPacket->m_nType == ED2K_S2CG_SEARCHRESULT )
			Network.OnQueryHits( pHits );
		else
		{
			Downloads.OnQueryHits( pHits );
			pHits->Delete();
		}

		return true;
	}

	return false;
}
