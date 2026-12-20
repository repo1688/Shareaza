#pragma once

class CNeighbour;

class CNeighboursBase
{
protected:
	CNeighboursBase();
	virtual ~CNeighboursBase();

	virtual void Connect(); // Does nothing, but inheriting classes have Connect methods with code in them
	virtual void Close();   // Calls Close on all the neighbours in the list, and resets member variables back to 0
	virtual void OnRun();   // Calls DoRun on each neighbour in the list, making them send and receive data

public:
	POSITION    GetIterator()          const;	// Call GetIterator to get the POSITION value
	CNeighbour* GetNext(POSITION& pos) const;	// Give the POSITION to GetNext to get the neighbour beneath it and move to the next one
	CNeighbour* Get(DWORD_PTR nUnique) const;	// Lookup a neighbour by its unique number, like 2, 3, 4, and so on
	CNeighbour* Get(const IN_ADDR& pAddress) const;	// Lookup a neighbour by the remote computer's IP address
	CNeighbour* Get(const IN6_ADDR& pAddress) const;	// Lookup a neighbour by the remote computer's IPv6 address
	CNeighbour* GetNewest(PROTOCOLID nProtocol, int32_t nState, int32_t nNodeType) const;	// Finds the newest neighbour object

	// Count how many computers we are connected to, specifying various filtering characteristics
	// pass -1 to not filter by protocol, state, or node type
	uint32_t GetCount(PROTOCOLID nProtocol, int32_t nState, int32_t nNodeType) const;
	//BOOL NeighbourExists(PROTOCOLID nProtocol, int nState, int nNodeType) const; // Use this if you just want to know if there are any or not

	// Add and remove neighbour objects from the list
	virtual void Add(CNeighbour* pNeighbour);
	virtual void Remove(CNeighbour* pNeighbour);

private:

	struct ipv6_compare {
		inline bool operator()(const IN6_ADDR& _Left, const IN6_ADDR& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( IN6_ADDR ) ) > 0 );
		}
	};

	// Phase 3: CMap → STL
	// CAMap (IN_ADDR) 用 std::map + IN_ADDR 比较器（与 CA6Map 风格一致）
	struct in_addr_compare {
		inline bool operator()(const IN_ADDR& _Left, const IN_ADDR& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( IN_ADDR ) ) > 0 );
		}
	};
	typedef std::map< IN_ADDR, CNeighbour*, in_addr_compare > CAMap;
	typedef std::map< IN6_ADDR, CNeighbour*, ipv6_compare > CA6Map;
	typedef std::unordered_map< DWORD_PTR, CNeighbour* > CNMap;

	CAMap	m_pNeighbours;	// The list of remote computers we are connected to
	CA6Map	m_pNeighboursIPv6;// The list of remote computers we are connected to
	CNMap	m_pIndex;		// Additional index
	uint32_t	m_nRunCookie;	// OnRun uses this to run each neighbour once even if GetNext returns the same one more than once in the loop
};