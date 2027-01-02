#pragma once

#include "QuerySearch.h"

class CPacket;
class CNeighbour;
class CManagedSearch;


class CSearchPtr : public CComObjectPtr
{
public:
	CSearchPtr() throw() {}
	CSearchPtr(CManagedSearch* p2) throw();
	CManagedSearch* operator->() const throw();
	operator CManagedSearch*() const throw();
};


class CManagedSearch : public CComObject
{

public:
	CManagedSearch(CQuerySearch* pSearch = nullptr, int32_t nPriority = 0);

	// Phase 3: CMap<DWORD,DWORD,DWORD,DWORD> → std::unordered_map<DWORD,DWORD>
	// MFC CMap 四参数模板 (K, KRef, V, VRef) 简化为 STL 两参数
	typedef std::unordered_map< uint32_t, uint32_t > CDwordDwordMap;
	
	enum { spHighest, spMedium, spLowest, spMax };

	inline CQuerySearchPtr GetSearch() const
	{
		return m_pSearch;
	}

	inline bool IsEqualGUID(const Hashes::Guid& oGUID) const
	{
		return m_pSearch && validAndEqual( m_pSearch->m_oGUID, oGUID );
	}

	inline CSchemaPtr GetSchema() const
	{
		return m_pSearch ? m_pSearch->m_pSchema : nullptr;
	}

	inline bool IsActive() const
	{
		return ( m_bActive.load( std::memory_order_relaxed ) != false );
	}

	inline void SetActive(bool bActive)
	{
		m_bActive.store( bActive, std::memory_order_relaxed );
	}

	inline void SetPriority(int32_t nPriority)
	{
		m_nPriority.store( nPriority, std::memory_order_relaxed );
	}

	inline int32_t GetPriority()
	{
		return m_nPriority.load( std::memory_order_relaxed );
	}

	inline static uint32_t Compress(const in6_addr nAddress)
	{
		const uint32_t* n = (uint32_t*) &nAddress;
		return n[0] ^ n[1] ^ n[2] ^ n[3];
	}

	void	Start();
	void	Stop();
	bool	Execute(int32_t nPriorityClass);		// Run search of specified priority class
	void	OnHostAcknowledge(uint32_t nAddress);
	bool	IsLastSearch();						// Check GUID of latest text search on ED2K and DC++ networks
	void	CreateGUID();

	bool			m_bAllowG1;					// Gnutella search enabled
	bool			m_bAllowG2;					// Gnutella2 search enabled
	bool			m_bAllowED2K;				// eDonkey2000 search enabled
	bool			m_bAllowDC;					// DC++ search enabled
	bool			m_bReceive;
	uint32_t			m_nHits;					// Total hits
	uint32_t			m_nLeaves;					// Number of G2 leaves searched
	uint64_t			m_tLastED2K;				// Time an ed2k server was last searched
	uint64_t			m_tMoreResults;				// Time more results were requested from an ed2k server

protected:
	virtual ~CManagedSearch();

	std::atomic<int32_t>			m_nPriority;
	std::atomic<bool>			m_bActive;
	uint64_t			m_tLastG1;					// Time a G1 multicast search was sent
	uint64_t			m_tLastG2;					// Time a G2 hub was last searched
	CQuerySearchPtr m_pSearch;					// Search handler	
	CDwordDwordMap	m_pNodes;					// Pair of IPv4 or Compress( IPv6 ) and query time (s)
	CDwordDwordMap	m_pG1Nodes;					// Pair of IP and last sent packet TTL
	uint64_t			m_tExecute;					// Search execute time (ticks)

	bool	ExecuteNeighbours(const uint64_t tTicks, const uint32_t tSecs);
	bool	ExecuteSources(const uint64_t tTicks, const uint32_t tSecs);
	bool	ExecuteG1Mesh(const uint64_t tTicks, const uint32_t tSecs);
	bool	ExecuteG2Mesh(const uint64_t tTicks, const uint32_t tSecs);
	bool	ExecuteDonkeyMesh(const uint64_t tTicks, const uint32_t tSecs);

private:
	CManagedSearch(const CManagedSearch&);
};


inline CSearchPtr::CSearchPtr(CManagedSearch* p2) throw() : CComObjectPtr( p2 ) {}
inline CManagedSearch* CSearchPtr::operator->() const throw() { assert( p != nullptr ); return (CManagedSearch*)p; }
inline CSearchPtr::operator CManagedSearch*() const throw() { return (CManagedSearch*)p; }
