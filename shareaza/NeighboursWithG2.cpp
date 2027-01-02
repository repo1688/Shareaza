#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Network.h"
#include "NeighboursWithG2.h"
#include "G2Neighbour.h"
#include "G2Packet.h"
#include "HubHorizon.h"
#include "RouteCache.h"
#include "HostCache.h"

//////////////////////////////////////////////////////////////////////
// CNeighboursWithG2 construction

// Nothing that CNeighboursWithG2 adds to CNeighbours needs to be setup
CNeighboursWithG2::CNeighboursWithG2()
{
}

// Nothing that CNeighboursWithG2 adds to CNeighbours needs to be put away
CNeighboursWithG2::~CNeighboursWithG2()
{
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithG2 connect

// Set the ping route cache duration from Gnutella settings, and setup the Gnutella2 hub horizon pool
void CNeighboursWithG2::Connect()
{
	// Set the ping route cache duration from the program settings for Gnutella
	CNeighboursWithG1::Connect();

	// Setup the Gnutella 2 hub horizon pool
	HubHorizonPool.Setup();
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithG2 create query web packet

CG2Packet* CNeighboursWithG2::CreateQueryWeb(const Hashes::Guid& oGUID, bool bWithHubs, CNeighbour* pExcept, bool bDone)
{
	// Make a new Gnutella2 Query Ack packet
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_QUERY_ACK, true );
	if ( ! pPacket )
		return nullptr;

	// Start it with the text "TS" and the time now
	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) ); // Number of seconds since 1970
	pPacket->WritePacket( G2_PACKET_TIMESTAMP, 4 );
	pPacket->WriteLongBE( tNow );

	// Write in header information about us
	pPacket->WritePacket( G2_PACKET_FROM_ADDRESS, 4 );
	pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
	pPacket->WritePacket( G2_PACKET_RETRY_AFTER, 4 );
	pPacket->WriteLongBE( Settings.Gnutella2.QueryThrottle );

	if ( bDone )
	{
		pPacket->WritePacket( G2_PACKET_QUERY_DONE, 8 );
		pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
		pPacket->WriteShortBE( htons( Network.m_pHost.sin_port ) );

		if ( bWithHubs )
		{
			uint16_t nLeafs = (uint16_t)GetCount( PROTOCOL_G2, nrsConnected, ntLeaf );
			pPacket->WriteShortBE( nLeafs );

			// Loop through the connected computers
			for ( const auto& entry : GetIndex() )
			{
				// Get the neighbour object at this position, and move pos to the next one
				CG2Neighbour* pNeighbour = (CG2Neighbour*)entry.second;

				// If this neighbour is running Gnutella2 software
				if ( pNeighbour->m_nProtocol == PROTOCOL_G2 && // The remote computer is running Gnutella2 software, and
					 pNeighbour->m_nNodeType != ntLeaf      && // Our connection to it is not down to a leaf, and
					 pNeighbour->m_nState >= nrsConnected   && // We've finished the handshake with it, and
					 pNeighbour != pExcept )                   // This isn't the computer the caller warned us to except
				{
					// Write information about this connected computer into the packet
					pPacket->WritePacket( G2_PACKET_QUERY_DONE, 8 );
					pPacket->WriteLongLE( pNeighbour->m_pHost.sin_addr.s_addr );
					pPacket->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );
					pPacket->WriteShortBE( (uint16_t)pNeighbour->m_nLeafCount );
				}
			}

			// If the caller didn't give us a computer to ignore, make nCount 3, if it did give us an except, make nCount 25
			int32_t nCount = ( pExcept == nullptr ) ? 3 : 25; // Will put up to 3 or 25 IP addresses in the packet

			std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );

			// Loop, starting with the newest entry in the Gnutella2 host cache, then stepping to the one before that
			for ( CHostCacheIterator i = HostCache.Gnutella2.Begin() ; i != HostCache.Gnutella2.End() ; ++i )
			{
				CHostCacheHostPtr pHost = (*i);

				// If this host cache entry is good
				if ( pHost->CanQuote( tNow ) &&								// If this host cache entry hasn't expired, and
					 Get( pHost->m_pAddress ) == nullptr &&					// We're connected to that IP address right now, and
					 HubHorizonPool.Find( &pHost->m_pAddress ) == nullptr )	// The IP address is also in the hub horizon pool
				{
					// Add the IP address to the packet we're making
					pPacket->WritePacket( G2_PACKET_QUERY_SEARCH, 10 );
					pPacket->WriteLongLE( pHost->m_pAddress.s_addr );
					pPacket->WriteShortBE( pHost->m_nPort );
					pPacket->WriteLongBE( pHost->Seen() );

					// Lower the count, if it is then 0, leave the loop
					if ( ! --nCount ) break;
				}
			}

			// Give the packet we're making to our own hub horizon pool
			HubHorizonPool.AddHorizonHubs( pPacket );
		}
		else
		{
			pPacket->WriteShortBE( 0 );
		}
	}

	// Finish the packet with a 0 byte and the guid the caller gave us, and return it
	pPacket->WriteByte( 0 );
	pPacket->Write( oGUID );

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CNeighboursWithG2 random hub selector

// Takes a connected computer to ignore, and a GUID (do)
// Randomly chooses a neighbour from amongst those that are connected, running Gnutella2, hubs, and don't know about the GUID
// Returns a pointer to that randomly selected neighbour
CG2Neighbour* CNeighboursWithG2::GetRandomHub(CG2Neighbour* pExcept, const Hashes::Guid& oGUID)
{
	// Make a new local empty list that will hold pointers to neighbours
	std::vector< CG2Neighbour* > pRandom;

	// Loop through each computer we're connected to
	for ( const auto& entry : GetIndex() )
	{
		// Get the neighbour under the current position, and move to the next one in the list
		CNeighbour* pNeighbour = entry.second;

		// If this is a Gnutella2 hub
		if ( pNeighbour->m_nState == nrsConnected   && // We've finished the handshake with this computer, and
			 pNeighbour->m_nProtocol == PROTOCOL_G2 && // It's running Gnutella2 software, and
			 pNeighbour->m_nNodeType != ntLeaf      && // Our connection to it isn't down to a leaf, and
			 pNeighbour != pExcept                  && // It's not the one the caller told us to avoid
			 pNeighbour->IsIPv6Host() == pExcept->IsIPv6Host() ) // Same IP version
		{
			// And, it doesn't know about the given GUID
			if ( static_cast< CG2Neighbour* >( pNeighbour )->m_pGUIDCache->Lookup( oGUID ) == nullptr )
			{
				// Add it to the random list
				pRandom.push_back( static_cast< CG2Neighbour* >( pNeighbour ) );
			}
		}
	}

	// If we didn't find any neighbours to put in the list, return null
	intptr_t nSize = pRandom.size();
	if ( ! nSize ) return nullptr;

	// Choose a random number between 0 and nSize - 1, use it as an index, and return the neighbour at it
	nSize = (intptr_t)GetRandomNum( 0, nSize - 1 );
	return pRandom[nSize];
}
