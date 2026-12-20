#pragma once

#define ROUTE_HASH_SIZE		1024
#define ROUTE_HASH_MASK		1023

class CNeighbour;


class CRouteCacheItem
{
public:
	CRouteCacheItem();

	CRouteCacheItem*	m_pNext;
	uint32_t				m_tAdded;
	Hashes::Guid		m_oGUID;
	const CNeighbour*	m_pNeighbour;
	SOCKADDR_IN			m_pEndpoint;
	SOCKADDR_IN6		m_pEndpointIPv6;
};


class CRouteCacheTable
{
// Construction
public:
	CRouteCacheTable();
	virtual ~CRouteCacheTable();

// Attributes
protected:
	CRouteCacheItem*	m_pHash[ ROUTE_HASH_SIZE ];
	CRouteCacheItem*	m_pFree;
	CRouteCacheItem*	m_pBuffer;
	uint32_t				m_nBuffer;
	uint32_t				m_nUsed;
	uint32_t				m_tFirst;
	uint32_t				m_tLast;

// Operations
public:
	CRouteCacheItem*	Find(const Hashes::Guid& oGUID);
	CRouteCacheItem*	Add(const Hashes::Guid& oGUID, const CNeighbour* pNeighbour, const SOCKADDR* pEndpoint, uint32_t nTime = 0);
	void				Remove(CNeighbour* pNeighbour);
	void				Resize(uint32_t nSize);
	uint32_t				GetNextSize(uint32_t nDesired);
	void				Clear();

	inline BOOL IsFull() const
	{
		return m_nUsed == m_nBuffer;
	}
};


class CRouteCache
{
// Construction
public:
	CRouteCache();
	virtual ~CRouteCache();

// Attributes
protected:
	uint32_t				m_nSeconds;
	CRouteCacheTable	m_pTable[2];
	CRouteCacheTable*	m_pRecent;
	CRouteCacheTable*	m_pHistory;

	CRouteCacheItem*	Add(const Hashes::Guid& oGUID, const CNeighbour* pNeighbour, const SOCKADDR* pEndpoint, uint32_t tAdded);

// Operations
public:
	void		SetDuration(uint32_t nSeconds);
	BOOL		Add(const Hashes::Guid& oGUID, const CNeighbour* pNeighbour);
	BOOL		Add(const Hashes::Guid& oGUID, const SOCKADDR* pEndpoint);
	void		Remove(CNeighbour* pNeighbour);
	void		Clear();

	CRouteCacheItem*	Lookup(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour = NULL, SOCKADDR_IN* pEndpoint = NULL, SOCKADDR_IN6* pEndpointIPv6 = NULL);
};
