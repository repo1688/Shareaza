#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "HostCache.h"
#include "G2Packet.h"
#include "ManagedSearch.h"
#include "Neighbour.h"
#include "Neighbours.h"
#include "Network.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "SearchManager.h"

CSearchManager SearchManager;

//////////////////////////////////////////////////////////////////////
// CSearchManager construction

CSearchManager::CSearchManager()
	: m_tLastTick( 0 )
	, m_nPriorityClass( 0 )
	, m_nPriorityCount( 0 )
{
}

CSearchManager::~CSearchManager()
{
	assert( m_pList.empty() );
}

//////////////////////////////////////////////////////////////////////
// CSearchManager add and remove

bool CSearchManager::Add(CManagedSearch* pSearch)
{
	if ( std::find( m_pList.begin(), m_pList.end(), pSearch ) != m_pList.end() )
		// Already started
		return false;

	pSearch->ComAddRef();
	m_pList.push_front( pSearch );

	return true;
}

bool CSearchManager::Remove(CManagedSearch* pSearch)
{
	auto it = std::find( m_pList.begin(), m_pList.end(), pSearch );
	if ( it == m_pList.end() )
		// Already stopped
		return false;

	m_pList.erase( it );
	pSearch->ComRelease();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager list access

CSearchPtr CSearchManager::Find(const Hashes::Guid& oGUID) const
{
	for ( CManagedSearch* pManaged : m_pList )
	{

		if ( pManaged->IsEqualGUID( oGUID ) )
			return pManaged;
	}

	return CSearchPtr();
}

//////////////////////////////////////////////////////////////////////
// CSearchManager run event (FROM CNetwork THREAD)

void CSearchManager::OnRun()
{
	// Don't run too often to avoid excess CPU use (and router flooding)
	uint64_t tNow = uv_hrtime();
	if ( ( tNow - m_tLastTick ) < 125ull * 1000000ull ) return;
	m_tLastTick = tNow;

	// Don't run if we aren't connected
	if ( ! Network.IsWellConnected() ) return;

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(100) ) )
		return;

	const int32_t nPriorityFactor[ 3 ] = { 8, 4, 1 };

	if ( m_nPriorityCount >= nPriorityFactor[ m_nPriorityClass ] )
	{
		m_nPriorityCount = 0;
		m_nPriorityClass = ( m_nPriorityClass + 1 ) % CManagedSearch::spMax;
	}

	for ( int32_t nClass = 0 ; nClass <= CManagedSearch::spMax ; nClass++ )
	{
		for ( auto it = m_pList.begin(); it != m_pList.end(); ++it )
		{
			CManagedSearch* pSearch = *it;

			if ( pSearch->Execute( m_nPriorityClass ) )
			{
				m_pList.erase( it );
				m_pList.push_back( pSearch );
				m_nPriorityCount++;
				return;
			}
		}

		m_nPriorityCount = 0;
		m_nPriorityClass = ( m_nPriorityClass + 1 ) % CManagedSearch::spMax;
	}
}

//////////////////////////////////////////////////////////////////////
// CSearchManager query acknowledgment

bool CSearchManager::OnQueryAck(CG2Packet* pPacket, const sockaddr* pAddress, Hashes::Guid& oGUID)
{
	if ( ! pPacket->m_bCompound )
		RazaThrowUserException();

	sockaddr_in* pAddressIPv4 = pAddress->sa_family == AF_INET ? ( sockaddr_in* ) pAddress: nullptr;
	sockaddr_in6* pAddressIPv6 = pAddress->sa_family == AF_INET6 ? ( sockaddr_in6* ) pAddress: nullptr;

	uint32_t nFromIP = pAddressIPv4 ? pAddressIPv4->sin_addr.s_addr: 0;
	in6_addr nFromIPv6 = {};
	if ( pAddressIPv6 )
		nFromIPv6 = pAddressIPv6->sin6_addr;

	int32_t tAdjust = 0;
	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
	uint32_t nHubs = 0, nLeaves = 0, nSuggestedHubs = 0;
	uint32_t nRetryAfter = 0;
	std::vector< uint32_t > pDone;

	G2_PACKET nType;
	uint32_t nLength;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_QUERY_DONE )
		{
			if ( nLength == 4 || nLength == 4 + 2 || nLength == 4 + 2 + 2 )
			{
				uint32_t nAddress = pPacket->ReadLongLE();
				pDone.push_back( nAddress );

				if ( nLength == 4 + 2 )
				{
					uint16_t nPort = pPacket->ReadShortBE();
					if ( nAddress )
						HostCache.Gnutella2.Add( (in_addr*)&nAddress, nPort, &pAddressIPv4->sin_addr, tNow );
				}

				if ( nLength == 4 + 2 + 2 )
					nLeaves += pPacket->ReadShortBE();

				nHubs ++;
			}

			if ( nLength == 16 || nLength == 16 + 2 || nLength == 16 + 2 + 2 || nLength == 4 + 2 + 2 + 16 )
			{
				in6_addr nAddress = {};
				pPacket->Read( &nAddress, sizeof(in6_addr) );
				pDone.push_back( CManagedSearch::Compress( nAddress ) );

				if ( nLength == 16 + 2 )
				{
					uint16_t nPort = pPacket->ReadShortBE();

					HostCache.Gnutella2.AddIPv6( &nAddress, nPort, &pAddressIPv6->sin6_addr, tNow );
				}

				if ( nLength == 16 + 2 + 2 )
					nLeaves += pPacket->ReadShortBE();

				nHubs ++;
			}
		}
		else if ( nType == G2_PACKET_QUERY_SEARCH )
		{
			if ( nLength == 6 || nLength == 6 + 4 || nLength == 6 + 18 
				|| nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 )
			{
				uint32_t nAddress	= pPacket->ReadLongLE();
				uint16_t nPort		= pPacket->ReadShortBE();
				uint32_t tSeen		= ( nLength == 6 + 4 || nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4  ) ?
					(uint32_t)( (int32_t)pPacket->ReadLongBE() + tAdjust ) : tNow;
				if ( nAddress )
					HostCache.Gnutella2.Add( (in_addr*)&nAddress, nPort, &pAddressIPv4->sin_addr, std::min( tNow, tSeen ) );
			}
			
			if ( nLength == 18 || nLength == 18 + 4 || nLength == 6 + 18 
				|| nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 )
			{
				in6_addr nAddressIPv6 = {};
				pPacket->Read( &nAddressIPv6, sizeof( in6_addr ) );
				uint16_t nPort = pPacket->ReadShortBE();
				uint32_t tSeen		= ( nLength == 18 + 4 || nLength == 6 + 4 + 18 + 4 ) ?
					(uint32_t)( (int32_t)pPacket->ReadLongBE() + tAdjust ) : tNow;
				HostCache.Gnutella2.AddIPv6( &nAddressIPv6, nPort, &pAddressIPv6->sin6_addr, std::min( tNow, tSeen ) );
			}

			nSuggestedHubs ++;
		}
		else if ( nType == G2_PACKET_TIMESTAMP && nLength >= 4 )
		{
			tAdjust = (int32_t)tNow - (int32_t)pPacket->ReadLongBE();
		}
		else if ( nType == G2_PACKET_RETRY_AFTER && nLength >= 2 )
		{
			if ( nLength >= 4 )
			{
				nRetryAfter = pPacket->ReadLongBE();
			}
			else
			{
				nRetryAfter = pPacket->ReadShortBE();
			}
		}
		else if ( nType == G2_PACKET_FROM_ADDRESS )
		{
			if ( nLength == 4 || nLength == 4 + 16 )
				nFromIP = pPacket->ReadLongLE();

			if ( nLength == 16 || nLength == 4 + 16 )
				pPacket->Read( &nFromIPv6, sizeof(in6_addr) );
		}

		pPacket->m_nPosition = nOffset;
	}

	if ( pPacket->GetRemaining() < 16 )
		RazaThrowUserException();

	pPacket->Read( oGUID );

	// Update host cache
	if ( nFromIP && nRetryAfter )
	{
		std::lock_guard< decltype(HostCache.Gnutella2.m_pSection) > oLock( HostCache.Gnutella2.m_pSection );
		if ( CHostCacheHostPtr pHost = HostCache.Gnutella2.Find( (in_addr*)&nFromIP ) )
		{
			pHost->m_tRetryAfter = tNow + nRetryAfter;
		}
	}

	// Update neighbours
	if ( nFromIP && nRetryAfter )
	{
		std::lock_guard< decltype(Network.m_pSection) > oLock( Network.m_pSection );
		if ( CNeighbour* pNeighbour = Neighbours.Get( *(in_addr*)&nFromIP ) )
		{
			pNeighbour->m_tLastQuery = std::max( pNeighbour->m_tLastQuery, tNow + nRetryAfter );
		}
	}
	
	std::unique_lock< decltype(m_pSection) > oLock( m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )
	{
		return false;
	}

	// Is it our search?
	if ( CSearchPtr pSearch = Find( oGUID ) )
	{
		pSearch->m_nLeaves += nLeaves;

		// (technically not required, but..)
		pSearch->OnHostAcknowledge( nFromIP ? nFromIP : CManagedSearch::Compress( nFromIPv6 ) );

		for ( int32_t nItem = 0 ; nItem < pDone.size() ; nItem++ )
		{
			uint32_t nAddress = pDone[nItem];
			pSearch->OnHostAcknowledge( nAddress );
		}

		return false;
	}

	// Route it!
	return true;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager query hits

bool CSearchManager::OnQueryHits(const CQueryHit* pHits)
{
	std::unique_lock< decltype(m_pSection) > oLock( m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )
	{
		return false;
	}

	if ( CSearchPtr pSearch = Find( pHits->m_oSearchID ) )
	{
		if ( pHits->IsIPv6Hit() )
			pSearch->OnHostAcknowledge( CManagedSearch::Compress( pHits->m_pAddressIPv6 ) );
		else
			pSearch->OnHostAcknowledge( *(uint32_t*)&pHits->m_pAddress );

		while ( pHits != nullptr )
		{
			++pSearch->m_nHits;
			pHits = pHits->m_pNext;
		}

		return false;
	}

	// Route it!
	return true;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager query status request

uint16_t CSearchManager::OnQueryStatusRequest(const Hashes::Guid& oGUID)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( pLock.try_lock_for( std::chrono::milliseconds(100) ) )
	{
		if ( CSearchPtr pSearch = Find( oGUID ) )
		{
			return (uint16_t)std::min( uint32_t(0xFFFE), pSearch->m_nHits );
		}
	}
	return 0xFFFF;
}
