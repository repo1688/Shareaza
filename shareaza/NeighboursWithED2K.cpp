#include "StdAfx.h"
#include "Shareaza.h"
#include "NeighboursWithED2K.h"
#include "EDNeighbour.h"
#include "EDPacket.h"
#include "Datagrams.h"
#include "HostCache.h"
#include "Network.h"
#include "Settings.h"

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K construction

CNeighboursWithED2K::CNeighboursWithED2K()
	: m_tEDSources			()
	, m_oEDSources			()
	, m_tLastED2KServerHop	( 0 )
	, m_nLowIDCount			( 0 )
{
}

CNeighboursWithED2K::~CNeighboursWithED2K()
{
}

void CNeighboursWithED2K::OnRun()
{
	CNeighboursWithG2::OnRun();

	if ( Settings.eDonkey.EnableToday && Settings.eDonkey.ServerWalk && Network.IsConnected() )
	{
		RunGlobalStatsRequests();
	}
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K send/time out UDP global server status packets

void CNeighboursWithED2K::RunGlobalStatsRequests()
{
	uint32_t tSecs	= static_cast< uint32_t >( time( nullptr ) );

	std::lock_guard< decltype(HostCache.eDonkey.m_pSection) > oLock( HostCache.eDonkey.m_pSection );

	// Loop through servers in the host cache
	for ( CHostCacheIterator i = HostCache.eDonkey.Begin() ; i != HostCache.eDonkey.End(); ++i )
	{
		CHostCacheHostPtr pHost = (*i);

		// Check if this server could be asked for stats
		if ( pHost->CanQuery( tSecs ) && ( tSecs > pHost->m_tStats + Settings.eDonkey.StatsServerThrottle ) )
		{
			pHost->m_tStats = tSecs;
			pHost->m_tAck = Network.IsFirewalled( CHECK_UDP ) ? 0 : tSecs;		// Don't count failures when UDP status is uncertain
			pHost->m_nKeyValue = 0x55AA0000 + GetRandomNum( uint16_t(0), std::numeric_limits< uint16_t >::max() );
			pHost->m_nUDPPort = pHost->m_nPort + 4;

			if ( CEDPacket* pPacket = CEDPacket::New( ED2K_C2SG_SERVERSTATUSREQUEST ) )
			{
				pPacket->WriteLongLE( pHost->m_nKeyValue );
				Datagrams.Send( &pHost->m_pAddress, pHost->m_nUDPPort, pPacket );
			}
			return;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K server lookup

// Looks in the neighbours list for an eDonkey2000 computer that we've finished the handshake with and that has a client ID
// Returns a pointer to the first one found, or null if none found in the list
CEDNeighbour* CNeighboursWithED2K::GetDonkeyServer() const
{
	// Loop through the list of neighbours
	for ( const auto& entry : GetIndex() )
	{
		// Get the neighbour under the current position, and move to the next position
		CEDNeighbour* pNeighbour = (CEDNeighbour*)entry.second;

		// This neighbour really is running eDonkey2000
		if ( pNeighbour->m_nProtocol == PROTOCOL_ED2K )
		{
			// And, we've finished the handshake with it, and it has a client ID
			if ( pNeighbour->m_nState == nrsConnected &&
				 pNeighbour->m_nClientID != 0 )
			{
				// Return a pointer to it
				return pNeighbour;
			}
		}
	}

	// We couldn't find a connected eDonkey2000 computer that we've finished the handshake with and that has a client ID
	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K server lookup

// Calls Close() on all the eDonkey2000 computers in the list of neighbours we're connected to
void CNeighboursWithED2K::CloseDonkeys()
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection );

	// Collect eDonkey2000 neighbours first: Close() erases from the index
	std::list< CEDNeighbour* > pToClose;
	for ( const auto& entry : GetIndex() )
	{
		CEDNeighbour* pNeighbour = (CEDNeighbour*)entry.second;
		if ( pNeighbour->m_nProtocol == PROTOCOL_ED2K ) pToClose.push_back( pNeighbour );
	}
	for ( CEDNeighbour* pNeighbour : pToClose )
		pNeighbour->Close();
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K advertise a new download

// Takes a pointer to a CDownload object (do)
// Tells all the eDonkey2000 computers we're connected to about it
void CNeighboursWithED2K::SendDonkeyDownload(const CDownloadWithTiger* pDownload)
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection );

	// Loop through the list of neighbours
	for ( const auto& entry : GetIndex() )
	{
		// Get the neighbour under the current position, and move to the next position
		CEDNeighbour* pNeighbour = (CEDNeighbour*)entry.second;

		// If this neighbour is running eDonkey2000 software
		if ( pNeighbour->m_nProtocol == PROTOCOL_ED2K )
		{
			// Tell it about this download
			pNeighbour->SendSharedDownload( pDownload );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K server push

// Takes a client ID (do), the IP address of an eDonkey2000 computer we're connected to, nServerPort unused (do)
// Finds the computer we're connected to with that IP address, and sends it a call back request with the client ID
// Returns true if we sent the packet, false if we couldn't find the computer
bool CNeighboursWithED2K::PushDonkey(uint32_t nClientID, const in_addr& pServerAddress, uint16_t) // Was named nServerPort (do)
{
	std::unique_lock< decltype(Network.m_pSection) > oNetworkLock( Network.m_pSection, std::defer_lock );
	if ( !oNetworkLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	// If we don't have a socket listening for incoming connections, leave now
	if ( !Network.IsListening() )
		return false;

	// Get the neighbour with the given IP address, and look at it as an eDonkey2000 computer
	CEDNeighbour* pNeighbour = static_cast< CEDNeighbour* >( Get( pServerAddress ) );

	// If we found it, and it really is running eDonkey2000
	if ( ( pNeighbour != nullptr ) && ( pNeighbour->m_nProtocol == PROTOCOL_ED2K ) && ( ! CEDPacket::IsLowID( pNeighbour->m_nClientID ) ) )
	{
		// Make a new eDonkey2000 call back request packet, write in the client ID, and send it to the eDonkey2000 computer
		CEDPacket* pPacket = CEDPacket::New( ED2K_C2S_CALLBACKREQUEST );
		pPacket->WriteLongLE( nClientID );
		pNeighbour->Send( pPacket );

		// Report we found the computer and sent the packet
		return true;
	}

	/*
	lugdunum requests no more of this
	CEDPacket* pPacket = CEDPacket::New( ED2K_C2SG_CALLBACKREQUEST );
	pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
	pPacket->WriteShortLE( htons( Network.m_pHost.sin_port ) );
	pPacket->WriteLongLE( nClientID );
	Datagrams.Send( pServerAddress, nServerPort + 4, pPacket );
	return TRUE;
	*/

	return false;
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithED2K quick source lookup

// Takes the MD4 hash, IP address, and port number from a query hit (do), nServerPort unused (do)
// Updates the hash in the hash and time arrays, and sends an eDonkey2000 get sources packet to the given IP address
// Returns true if we sent a packet, false if we didn't because of the arrays (do)
bool CNeighboursWithED2K::FindDonkeySources(const Hashes::Ed2kHash& oED2K, in_addr* pServerAddress, uint16_t nServerPort)
{
	// If we don't have a socket listening for incoming connections, leave now
	if ( ! Network.IsListening() ) return false;

	// Start out nHash as the lowest byte 0xff of the IP address
	int32_t nHash = (int32_t)RazaIpv4Octet( *pServerAddress, 4 ) & 255;

	// Nanoseconds since boot (uv_hrtime)
	uint64_t tNow = uv_hrtime();

	// Make sure nHash is between 0 and 255
	if ( nHash < 0 ) nHash = 0;
	else if ( nHash > 255 ) nHash = 255;

	// Lookup the MD4 hash at nHash in the m_pEDSources array of them, if it's equal to the given hash
	if ( validAndEqual( m_oEDSources[ nHash ], oED2K ) )
	{
		// If the hash in the array is less than an hour old, don't do anything and return false
		if ( tNow - m_tEDSources[ nHash ] < 3600000ull * 1000000ull ) return false; // 3600000 milliseconds is 1 hour

	} // The m_pEDSources array doesn't have pED2K at position nHash
	else
	{
		// If that spot in the array was added in the last 15 seconds, don't do anything and return false
		if ( tNow - m_tEDSources[ nHash ] < 15000ull * 1000000ull ) return false; // 15000 milliseconds is 15 seconds

		// That spot in the array is more than 15 seconds old, put the hash there
		m_oEDSources[ nHash ] = oED2K;
	}

	// Record that we visited this spot in the array now
	m_tEDSources[ nHash ] = tNow;

	// Make a eDonkey2000 get sources packet, write in the MD4 hash, and send it to the given address
	CEDPacket* pPacket = CEDPacket::New( ED2K_C2SG_GETSOURCES );
	pPacket->Write( oED2K );
	Datagrams.Send( pServerAddress, nServerPort + 4, pPacket );

	// Report that we sent a packet
	return true;
}
