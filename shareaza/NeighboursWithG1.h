#pragma once

#include "NeighboursBase.h"
#include "PongCache.h"
#include "QuerySearch.h"
#include "RouteCache.h"


class CNeighbour;
class CG1Neighbour;

// Add the ping route and pong caches to the CNeighbours object
class CNeighboursWithG1 : public CNeighboursBase
{
protected:
	CNeighboursWithG1();          // Setup the ping route and pong caches
	virtual ~CNeighboursWithG1(); // Delete the ping route and pong cache objects

	virtual void Remove(CNeighbour* pNeighbour); // Remove a neighbour from the ping route and pong caches, network object, and the list
	virtual void Connect(); // Sets the ping route duration from settings
	virtual void Close();   // Call Close on each neighbour in the list, reset member variables to 0, and clear the ping route and pong caches
	virtual void OnRun();

private:
	// The ping route and pong caches
	CRouteCache m_oPingRoute;
	CPongCache  m_oPongCache;
	uint32_t		m_tLastPingOut; // When we last sent a multicast ping packet

public:
	// Relay ping and pong packets to other neighbours
	void OnG1Ping();
	void OnG1Pong(CG1Neighbour* pFrom, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume);

	// Send multicast ping
	void SendPing();
	// Send multicast query
	void SendQuery(CQuerySearchPtr pSearch);

	BOOL AddPingRoute(const Hashes::Guid& oGUID, const CG1Neighbour* pNeighbour);
	CG1Neighbour* GetPingRoute(const Hashes::Guid& oGUID);

	CPongItem*	AddPong(CNeighbour* pNeighbour, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume);
	CPongItem*	LookupPong(CNeighbour* pNotFrom, uint8_t nHops, CListCompat< CPongItem* >* pIgnore);
};
