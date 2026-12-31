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
	const std::unordered_map< uintptr_t, CNeighbour* >& GetIndex() const;
	CNeighbour* Get(uintptr_t nUnique) const;	// Lookup a neighbour by its unique number, like 2, 3, 4, and so on
	CNeighbour* Get(const in_addr& pAddress) const;	// Lookup a neighbour by the remote computer's IP address
	CNeighbour* Get(const in6_addr& pAddress) const;	// Lookup a neighbour by the remote computer's IPv6 address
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
		inline bool operator()(const in6_addr& _Left, const in6_addr& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( in6_addr ) ) > 0 );
		}
	};

	// Phase 3: CMap → STL
	// CAMap (in_addr) 用 std::map + in_addr 比较器（与 CA6Map 风格一致）
	struct in_addr_compare {
		inline bool operator()(const in_addr& _Left, const in_addr& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( in_addr ) ) > 0 );
		}
	};
	typedef std::map< in_addr, CNeighbour*, in_addr_compare > CAMap;
	typedef std::map< in6_addr, CNeighbour*, ipv6_compare > CA6Map;
	typedef std::unordered_map< uintptr_t, CNeighbour* > CNMap;

	CAMap	m_pNeighbours;	// The list of remote computers we are connected to
	CA6Map	m_pNeighboursIPv6;// The list of remote computers we are connected to
	CNMap	m_pIndex;		// Additional index
	uint32_t	m_nRunCookie;	// OnRun uses this to run each neighbour once even if GetNext returns the same one more than once in the loop
};