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
		uint32_t	m_nTime;
		IN_ADDR	m_pAddress;
		IN6_ADDR m_pAddressIPv6;
	} CIPTime;

	CListCompat< CIPTime > m_pQueries;

public:
	virtual void Connect();

	// Send a packet to all the computers we're connected to
	int32_t Broadcast(CPacket* pPacket, CNeighbour* pExcept = NULL, BOOL bGGEP = FALSE);

	// Limit queries by endpoint addresses
	bool CheckQuery(const CQuerySearch* pSearch);

	// Send a query packet to all the computers we're connected to, translating it to Gnutella and Gnutella2 for computers running that software
	int32_t RouteQuery(const CQuerySearch* pSearch, CPacket* pPacket, CNeighbour* pFrom, BOOL bToHubs);
};
