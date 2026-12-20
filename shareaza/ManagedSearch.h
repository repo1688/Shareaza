#pragma once

#include "QuerySearch.h"

class CPacket;
class CNeighbour;
class CManagedSearch;


typedef CComObjectPtr< CManagedSearch > CSearchPtr;


class CManagedSearch : public CComObject
{

public:
	CManagedSearch(CQuerySearch* pSearch = NULL, int32_t nPriority = 0);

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
		return m_pSearch ? m_pSearch->m_pSchema : NULL;
	}

	inline bool IsActive() const
	{
		return ( m_bActive != FALSE );
	}

	inline void SetActive(BOOL bActive)
	{
		InterlockedExchange( (LONG*)&m_bActive, bActive );
	}

	inline void SetPriority(int32_t nPriority)
	{
		InterlockedExchange( (LONG*)&m_nPriority, nPriority );
	}

	inline int32_t GetPriority()
	{
		return m_nPriority;
	}

	inline static uint32_t Compress(const IN6_ADDR nAddress)
	{
		const uint32_t* n = (uint32_t*) &nAddress;
		return n[0] ^ n[1] ^ n[2] ^ n[3];
	}

	void	Start();
	void	Stop();
	BOOL	Execute(int32_t nPriorityClass);		// Run search of specified priority class
	void	OnHostAcknowledge(uint32_t nAddress);
	BOOL	IsLastSearch();						// Check GUID of latest text search on ED2K and DC++ networks
	void	CreateGUID();

	BOOL			m_bAllowG1;					// Gnutella search enabled
	BOOL			m_bAllowG2;					// Gnutella2 search enabled
	BOOL			m_bAllowED2K;				// eDonkey2000 search enabled
	BOOL			m_bAllowDC;					// DC++ search enabled
	BOOL			m_bReceive;
	uint32_t			m_nHits;					// Total hits
	uint32_t			m_nHubs;					// Number of G2 hubs searched
	uint32_t			m_nLeaves;					// Number of G2 leaves searched
	uint32_t			m_nQueryCount;				// Total Gnutella2 queries sent
	uint32_t			m_tLastED2K;				// Time an ed2k server was last searched
	uint32_t			m_tMoreResults;				// Time more results were requested from an ed2k server

protected:
	virtual ~CManagedSearch();

	int32_t				m_nPriority;
	BOOL			m_bActive;
	uint32_t			m_tLastG1;					// Time a G1 multicast search was sent
	uint32_t			m_tLastG2;					// Time a G2 hub was last searched
	CQuerySearchPtr m_pSearch;					// Search handler	
	CDwordDwordMap	m_pNodes;					// Pair of IPv4 or Compress( IPv6 ) and query time (s)
	CDwordDwordMap	m_pG1Nodes;					// Pair of IP and last sent packet TTL
	uint32_t			m_tExecute;					// Search execute time (ticks)

	BOOL	ExecuteNeighbours(const uint32_t tTicks, const uint32_t tSecs);
	BOOL	ExecuteSources(const uint32_t tTicks, const uint32_t tSecs);
	BOOL	ExecuteG1Mesh(const uint32_t tTicks, const uint32_t tSecs);
	BOOL	ExecuteG2Mesh(const uint32_t tTicks, const uint32_t tSecs);
	BOOL	ExecuteDonkeyMesh(const uint32_t tTicks, const uint32_t tSecs);

private:
	CManagedSearch(const CManagedSearch&);
	CManagedSearch& operator=(const CManagedSearch&);
};
