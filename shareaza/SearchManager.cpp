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
	ASSUME_LOCK( m_pSection );

	POSITION pos = m_pList.Find( pSearch );
	if ( pos )
		// Already started
		return false;

	pSearch->ComAddRef();
	m_pList.push_front( pSearch );

	return true;
}

bool CSearchManager::Remove(CManagedSearch* pSearch)
{
	ASSUME_LOCK( m_pSection );

	POSITION pos = m_pList.Find( pSearch );
	if ( ! pos )
		// Already stopped
		return false;

	m_pList.RemoveAt( pos );
	pSearch->ComRelease();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager list access

CSearchPtr CSearchManager::Find(const Hashes::Guid& oGUID) const
{
	ASSUME_LOCK( m_pSection );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CSearchPtr pManaged = m_pList.GetNext( pos );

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
	uint32_t tNow = GetTickCount();
	if ( ( tNow - m_tLastTick ) < 125 ) return;
	m_tLastTick = tNow;

	// Don't run if we aren't connected
	if ( ! Network.IsWellConnected() ) return;

	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 100 ) )
		return;

	const int32_t nPriorityFactor[ 3 ] = { 8, 4, 1 };

	if ( m_nPriorityCount >= nPriorityFactor[ m_nPriorityClass ] )
	{
		m_nPriorityCount = 0;
		m_nPriorityClass = ( m_nPriorityClass + 1 ) % CManagedSearch::spMax;
	}

	for ( int32_t nClass = 0 ; nClass <= CManagedSearch::spMax ; nClass++ )
	{
		for ( POSITION pos = m_pList.GetHeadPosition(); pos ; )
		{
			POSITION posCur = pos;
			CManagedSearch* pSearch = m_pList.GetNext( pos );

			if ( pSearch->Execute( m_nPriorityClass ) )
			{
				m_pList.RemoveAt( posCur );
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

BOOL CSearchManager::OnQueryAck(CG2Packet* pPacket, const SOCKADDR* pAddress, Hashes::Guid& oGUID)
{
	if ( ! pPacket->m_bCompound )
		RazaThrowUserException();

	SOCKADDR_IN* pAddressIPv4 = pAddress->sa_family == AF_INET ? ( SOCKADDR_IN* ) pAddress: NULL;
	SOCKADDR_IN6* pAddressIPv6 = pAddress->sa_family == AF_INET6 ? ( SOCKADDR_IN6* ) pAddress: NULL;

	uint32_t nFromIP = pAddressIPv4 ? pAddressIPv4->sin_addr.S_un.S_addr: 0;
	IN6_ADDR nFromIPv6 = {};
	if ( pAddressIPv6 )
		nFromIPv6 = pAddressIPv6->sin6_addr;

	LONG tAdjust = 0;
	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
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
						HostCache.Gnutella2.Add( (IN_ADDR*)&nAddress, nPort, &pAddressIPv4->sin_addr, tNow );
				}

				if ( nLength == 4 + 2 + 2 )
					nLeaves += pPacket->ReadShortBE();

				nHubs ++;
			}

			if ( nLength == 16 || nLength == 16 + 2 || nLength == 16 + 2 + 2 || nLength == 4 + 2 + 2 + 16 )
			{
				IN6_ADDR nAddress = {};
				pPacket->Read( &nAddress, sizeof(IN6_ADDR) );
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
					(uint32_t)( (LONG)pPacket->ReadLongBE() + tAdjust ) : tNow;
				if ( nAddress )
					HostCache.Gnutella2.Add( (IN_ADDR*)&nAddress, nPort, &pAddressIPv4->sin_addr, min( tNow, tSeen ) );
			}
			
			if ( nLength == 18 || nLength == 18 + 4 || nLength == 6 + 18 
				|| nLength == 6 + 4 + 18 || nLength == 6 + 4 + 18 + 4 )
			{
				IN6_ADDR nAddressIPv6 = {};
				pPacket->Read( &nAddressIPv6, sizeof( IN6_ADDR ) );
				uint16_t nPort = pPacket->ReadShortBE();
				uint32_t tSeen		= ( nLength == 18 + 4 || nLength == 6 + 4 + 18 + 4 ) ?
					(uint32_t)( (LONG)pPacket->ReadLongBE() + tAdjust ) : tNow;
				HostCache.Gnutella2.AddIPv6( &nAddressIPv6, nPort, &pAddressIPv6->sin6_addr, min( tNow, tSeen ) );
			}

			nSuggestedHubs ++;
		}
		else if ( nType == G2_PACKET_TIMESTAMP && nLength >= 4 )
		{
			tAdjust = (LONG)tNow - (LONG)pPacket->ReadLongBE();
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
				pPacket->Read( &nFromIPv6, sizeof(IN6_ADDR) );
		}

		pPacket->m_nPosition = nOffset;
	}

	if ( pPacket->GetRemaining() < 16 )
		RazaThrowUserException();

	pPacket->Read( oGUID );

	theApp.Message( MSG_DEBUG | MSG_FACILITY_SEARCH,
		_T("Processing query acknowledge from %s (time adjust %+d seconds): %d hubs, %d leaves, %d suggested hubs, retry after %d seconds."),
		(LPCTSTR)CString( inet_ntoa( pAddressIPv4->sin_addr ) ), tAdjust,
		nHubs, nLeaves, nSuggestedHubs, nRetryAfter );

	// Update host cache
	if ( nFromIP && nRetryAfter )
	{
		CQuickLock oLock( HostCache.Gnutella2.m_pSection );
		if ( CHostCacheHostPtr pHost = HostCache.Gnutella2.Find( (IN_ADDR*)&nFromIP ) )
		{
			pHost->m_tRetryAfter = tNow + nRetryAfter;
		}
	}

	// Update neighbours
	if ( nFromIP && nRetryAfter )
	{
		CQuickLock oLock( Network.m_pSection );
		if ( CNeighbour* pNeighbour = Neighbours.Get( *(IN_ADDR*)&nFromIP ) )
		{
			pNeighbour->m_tLastQuery = max( pNeighbour->m_tLastQuery, tNow + nRetryAfter );
		}
	}
	
	CRazaSingleLock oLock( &m_pSection );
	if ( ! oLock.Lock( 100 ) )
	{
		theApp.Message( MSG_ERROR | MSG_FACILITY_SEARCH,
			_T("Rejecting query ack operation, search manager overloaded.") );
		return FALSE;
	}

	// Is it our search?
	if ( CSearchPtr pSearch = Find( oGUID ) )
	{
		pSearch->m_nHubs += nHubs;
		pSearch->m_nLeaves += nLeaves;


		// (technically not required, but..)
		pSearch->OnHostAcknowledge( nFromIP ? nFromIP : CManagedSearch::Compress( nFromIPv6 ) );

		for ( int32_t nItem = 0 ; nItem < pDone.size() ; nItem++ )
		{
			uint32_t nAddress = pDone[nItem];
			pSearch->OnHostAcknowledge( nAddress );
		}

		return FALSE;
	}

	// Route it!
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager query hits

BOOL CSearchManager::OnQueryHits(const CQueryHit* pHits)
{
	CRazaSingleLock oLock( &m_pSection );
	if ( ! oLock.Lock( 100 ) )
	{
		theApp.Message( MSG_ERROR | MSG_FACILITY_SEARCH,
			_T("Rejecting query hit operation, search manager overloaded.") );
		return FALSE;
	}

	if ( CSearchPtr pSearch = Find( pHits->m_oSearchID ) )
	{
		if ( pHits->IsIPv6Hit() )
			pSearch->OnHostAcknowledge( CManagedSearch::Compress( pHits->m_pAddressIPv6 ) );
		else
			pSearch->OnHostAcknowledge( *(uint32_t*)&pHits->m_pAddress );

		while ( pHits != NULL )
		{
			++pSearch->m_nHits;
			pHits = pHits->m_pNext;
		}

		return FALSE;
	}

	// Route it!
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSearchManager query status request

uint16_t CSearchManager::OnQueryStatusRequest(const Hashes::Guid& oGUID)
{
	CRazaSingleLock pLock( &m_pSection );
	if ( pLock.Lock( 100 ) )
	{
		if ( CSearchPtr pSearch = Find( oGUID ) )
		{
			return (uint16_t)min( uint32_t(0xFFFE), pSearch->m_nHits );
		}
	}
	return 0xFFFF;
}
