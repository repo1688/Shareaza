#pragma once

#include "NeighboursWithED2K.h"

class CPacket;
class CQuerySearch;

class CNeighboursWithRouting : public CNeighboursWithED2K
{
protected:
	CNeighboursWithRouting();
	virtual ~CNeighboursWithRouting();

	typedef struct
	{
		uint64_t	m_nTime;
		in_addr	m_pAddress;
		in6_addr m_pAddressIPv6;
	} CIPTime;

	std::list< CIPTime > m_pQueries;

public:
	virtual void Connect();

	// Send a packet to all the computers we're connected to
	int32_t Broadcast(CPacket* pPacket, CNeighbour* pExcept = nullptr, bool bGGEP = false);

	// Limit queries by endpoint addresses
	bool CheckQuery(const CQuerySearch* pSearch);

	// Send a query packet to all the computers we're connected to, translating it to Gnutella and Gnutella2 for computers running that software
	int32_t RouteQuery(const CQuerySearch* pSearch, CPacket* pPacket, CNeighbour* pFrom, bool bToHubs);
};
