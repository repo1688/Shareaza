#include "StdAfx.h"
#include "Shareaza.h"
#include "RouteCache.h"

const uint32_t MIN_BUFFER_SIZE = 1024u;
const uint32_t MAX_BUFFER_SIZE = 40960u;
const uint32_t BUFFER_BLOCK_SIZE = 1024u;

CRouteCacheItem::CRouteCacheItem()
	: m_pNext		( nullptr )
	, m_tAdded		( 0 )
	, m_oGUID		()
	, m_pNeighbour	( nullptr )
	, m_pEndpoint	()
	, m_pEndpointIPv6 ()
{
	m_pEndpoint.sin_family = AF_INET;
	m_pEndpointIPv6.sin6_family = AF_INET6;
}

//////////////////////////////////////////////////////////////////////
// CRouteCache construction

CRouteCache::CRouteCache()
	: m_nSeconds	( 60 * 20 )
	, m_pRecent		( &m_pTable[0] )
	, m_pHistory	( &m_pTable[1] )
{
}

CRouteCache::~CRouteCache()
{
}

//////////////////////////////////////////////////////////////////////
// CRouteCache operations

void CRouteCache::SetDuration(uint32_t nSeconds)
{
	m_nSeconds = nSeconds;
	Clear();
}

bool CRouteCache::Add(const Hashes::Guid& oGUID, const CNeighbour* pNeighbour)
{
	if ( CRouteCacheItem* pItem = Lookup( oGUID ) )
	{
		pItem->m_pNeighbour = pNeighbour;
		return false;
	}

	if ( m_pRecent->IsFull() )
	{
		CRouteCacheTable* pTemp = m_pRecent;
		m_pRecent = m_pHistory;
		m_pHistory = pTemp;

		m_pRecent->Resize( m_pHistory->GetNextSize( m_nSeconds ) );
	}
	
	m_pRecent->Add( oGUID, pNeighbour, nullptr );
	
	return true;
}

bool CRouteCache::Add(const Hashes::Guid& oGUID, const sockaddr* pEndpoint)
{
	if ( CRouteCacheItem* pItem = Lookup( oGUID ) )
	{
		pItem->m_pNeighbour	= nullptr;
		if ( pEndpoint )
		{	
			if ( pEndpoint->sa_family == AF_INET6 )
				pItem->m_pEndpointIPv6 =  *(sockaddr_in6*) pEndpoint;
			else
				pItem->m_pEndpoint = *(sockaddr_in*) pEndpoint;
		}
		return false;
	}

	if ( m_pRecent->IsFull() )
	{
		CRouteCacheTable* pTemp = m_pRecent;
		m_pRecent = m_pHistory;
		m_pHistory = pTemp;

		m_pRecent->Resize( m_pHistory->GetNextSize( m_nSeconds ) );
	}
	
	m_pRecent->Add( oGUID, nullptr, pEndpoint );
	
	return true;
}

CRouteCacheItem* CRouteCache::Add(const Hashes::Guid& oGUID,		// GUID of node
								  const CNeighbour* pNeighbour,		// pointer to CNeighbour for Destination of GUID
								  const sockaddr* pEndpoint,		// pointer to sockaddr structure containing Destination
								  uint64_t tAdded)						// Time the node added ( TickCount )
{
	if ( m_pRecent->IsFull() )
	{
		CRouteCacheTable* pTemp = m_pRecent;
		m_pRecent = m_pHistory;
		m_pHistory = pTemp;

		m_pRecent->Resize( m_pHistory->GetNextSize( m_nSeconds ) );
	}

	return m_pRecent->Add( oGUID, pNeighbour, pEndpoint, tAdded );
}

CRouteCacheItem* CRouteCache::Lookup(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour, sockaddr_in* pEndpoint, sockaddr_in6* pEndpointIPv6)
{
	CRouteCacheItem* pItem = m_pRecent->Find( oGUID );

	if ( pItem == nullptr )
	{
		pItem = m_pHistory->Find( oGUID );

		if ( pItem == nullptr )
		{
			if ( ppNeighbour ) *ppNeighbour = nullptr;
			if ( pEndpoint ) std::memset( pEndpoint, 0,  sizeof(sockaddr_in) );
			if ( pEndpointIPv6 ) std::memset( pEndpointIPv6, 0,  sizeof(sockaddr_in6) );

			return nullptr;
		}

		assert( oGUID.isValid() );
		assert( pItem->m_oGUID.isValid() );
		assert( validAndEqual( oGUID, pItem->m_oGUID ) );

		// This needs to be done, because CRouteCache::Add() can cause m_pHistory cache table deleted.
		// thus need to copy data member of CRouteCacheItem if it is in m_pHistory, before it gets deleted.
		Hashes::Guid oTempGUID( pItem->m_oGUID);
		CNeighbour* pTempNeighbour = const_cast<CNeighbour*>(pItem->m_pNeighbour);
		sockaddr_in pTempEndPoint = pItem->m_pEndpoint;
		sockaddr_in6 pTempEndPointIPv6 = pItem->m_pEndpointIPv6;
		uint64_t tTempAddTime = pItem->m_tAdded;

		pItem = Add( oTempGUID, pTempNeighbour, pTempEndPoint.sin_addr.s_addr ? (sockaddr*)&pTempEndPoint : (sockaddr*)&pTempEndPointIPv6, tTempAddTime );
	}

	if ( ppNeighbour ) *ppNeighbour = (CNeighbour*)pItem->m_pNeighbour;
	if ( pEndpoint ) *pEndpoint = pItem->m_pEndpoint;
	if ( pEndpointIPv6 ) *pEndpointIPv6 = pItem->m_pEndpointIPv6;

	return pItem;
}

void CRouteCache::Remove(CNeighbour* pNeighbour)
{
	m_pTable[0].Remove( pNeighbour );
	m_pTable[1].Remove( pNeighbour );
}

void CRouteCache::Clear()
{
	m_pTable[0].Clear();
	m_pTable[1].Clear();
}

//////////////////////////////////////////////////////////////////////
// CRouteCacheTable construction

CRouteCacheTable::CRouteCacheTable()
	: m_pHash	()
	, m_pFree	( nullptr )
	, m_pBuffer	( nullptr )
	, m_nBuffer	( 0 )
	, m_nUsed	( 0 )
	, m_tFirst	( 0 )
	, m_tLast	( 0 )
{
	Clear();
}

CRouteCacheTable::~CRouteCacheTable()
{
	if ( m_pBuffer && m_nBuffer ) delete [] m_pBuffer;
}

//////////////////////////////////////////////////////////////////////
// CRouteCacheTable operations

CRouteCacheItem* CRouteCacheTable::Find(const Hashes::Guid& oGUID)
{
	uint16_t nGUID = 0, *ppGUID = (uint16_t*)&oGUID[ 0 ];
	for ( int32_t nIt = 8 ; nIt ; nIt-- ) nGUID = uint16_t( ( nGUID + *ppGUID++ ) & 0xffff );

	CRouteCacheItem* pItem = *( m_pHash + ( nGUID & ROUTE_HASH_MASK ) );

	for ( ; pItem ; pItem = pItem->m_pNext )
	{
		if ( validAndEqual( oGUID, pItem->m_oGUID ) ) return pItem;
	}

	return nullptr;
}

CRouteCacheItem* CRouteCacheTable::Add(const Hashes::Guid& oGUID, const CNeighbour* pNeighbour, const sockaddr* pEndpoint, uint64_t nTime)
{
	if ( m_nUsed == m_nBuffer || ! m_pFree ) return nullptr;
	
	if ( !oGUID.isValid() ) // There seem to be packets with oGUID == NULL (on heavy load) -> return NULL
		return nullptr;
	
	uint16_t nGUID = 0;
	uint16_t *ppGUID = (uint16_t*)&oGUID[ 0 ];
	for ( int32_t nIt = 8 ; nIt ; nIt-- ) nGUID = uint16_t( ( nGUID + *ppGUID++ ) & 0xffff );

	CRouteCacheItem** pHash = m_pHash + ( nGUID & ROUTE_HASH_MASK );

	CRouteCacheItem* pItem = m_pFree;
	m_pFree = m_pFree->m_pNext;

	pItem->m_pNext = *pHash;
	*pHash = pItem;

	pItem->m_oGUID			= oGUID;
	pItem->m_tAdded			= nTime ? nTime : uv_hrtime();
	pItem->m_pNeighbour		= pNeighbour;
	if ( pEndpoint )
	{	
		if ( pEndpoint->sa_family == AF_INET6 )
			pItem->m_pEndpointIPv6 =  * (sockaddr_in6*) pEndpoint;
		else
			pItem->m_pEndpoint = * (sockaddr_in*)pEndpoint;
	}

	if ( ! m_nUsed++ )
	{
		m_tFirst = uv_hrtime();
	}
	else if ( m_nUsed == m_nBuffer )
	{
		m_tLast = uv_hrtime();
	}

	return pItem;
}

void CRouteCacheTable::Remove(CNeighbour* pNeighbour)
{
	CRouteCacheItem** pHash = m_pHash;

	for ( int32_t nHash = 0 ; nHash < ROUTE_HASH_SIZE ; nHash++, pHash++ )
	{
		CRouteCacheItem** pLast = pHash;

		for ( CRouteCacheItem* pItem = *pLast ; pItem ; )
		{
			CRouteCacheItem* pNext = pItem->m_pNext;

			if ( pItem->m_pNeighbour == pNeighbour )
			{
				*pLast = pNext;
				pItem->m_pNext = m_pFree;
				m_pFree = pItem;
				m_nUsed--;
			}
			else
			{
				pLast = &pItem->m_pNext;
			}

			pItem = pNext;
		}
	}
}

void CRouteCacheTable::Resize(uint32_t nSize)
{
	uint32_t nPrevSize = m_nBuffer;

	nSize = std::min( std::max( nSize, MIN_BUFFER_SIZE ), MAX_BUFFER_SIZE );
	nSize = ( ( nSize + BUFFER_BLOCK_SIZE - 1 ) / BUFFER_BLOCK_SIZE * BUFFER_BLOCK_SIZE );

	if ( nSize != m_nBuffer )
	{
		if ( m_pBuffer && m_nBuffer ) delete [] m_pBuffer;
		m_pBuffer = nullptr;

		m_nBuffer = nSize;
		m_pBuffer = nSize ? ( new CRouteCacheItem[ m_nBuffer ] ) : nullptr;
		assert( m_pBuffer != nullptr );
		if ( m_pBuffer == nullptr )
		{
			m_nBuffer = nPrevSize;
			m_pBuffer = new CRouteCacheItem[ m_nBuffer ];
			assert( m_pBuffer != nullptr );
			if ( m_pBuffer == nullptr )
			{
				m_nBuffer = ( ( MIN_BUFFER_SIZE + BUFFER_BLOCK_SIZE - 1 ) / BUFFER_BLOCK_SIZE * BUFFER_BLOCK_SIZE );
				m_pBuffer = new CRouteCacheItem[ m_nBuffer ];
				assert( m_pBuffer != nullptr ); // Buffer memory Allocation error (serious problem should abort running and restart)
			}
		}
	}

	std::memset( m_pHash, 0,  sizeof( m_pHash ) );

	m_pFree		= m_pBuffer;
	m_nUsed		= 0;
	m_tFirst	= 0;
	m_tLast		= 0;

	CRouteCacheItem* pItem = m_pBuffer;

	for ( uint32_t nPos = m_nBuffer ; nPos ; nPos--, pItem++ )
	{
		if ( nPos == 1 )
		{
			pItem->m_pNext = nullptr;
		}
		else
		{
			pItem->m_pNext = pItem + 1;
		}
	}
}

uint32_t CRouteCacheTable::GetNextSize(uint32_t nDesired)
{
	uint32_t nSeconds = (uint32_t)( ( m_tLast - m_tFirst ) / 1000000000ull );
	if ( ! nSeconds ) nSeconds = 1;

	return m_nBuffer * nDesired / nSeconds;
}

void CRouteCacheTable::Clear()
{
	Resize( 0 );
}
