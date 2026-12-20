#pragma once

#include "NeighboursWithG2.h"

class CEDNeighbour;
class CDownloadWithTiger;


// Add methods helpful for eDonkey2000 that use the list of connected neighbours
class CNeighboursWithED2K : public CNeighboursWithG2 // Continue the inheritance column CNeighbours : CNeighboursWithConnect : Routing : ED2K : G2 : G1 : CNeighboursBase
{
protected:
	CNeighboursWithED2K();
	virtual ~CNeighboursWithED2K();

public:
	uint32_t				m_tLastED2KServerHop;	// The last time the ed2k server was changed due low ID (ticks)
	uint32_t				m_nLowIDCount;			// Counts the amount of ed2k server low IDs we got (resets on high ID)

	virtual void OnRun();

	// Get an eDonkey2000 neighbour from the list that's through the handshake and has a client ID
	CEDNeighbour* GetDonkeyServer() const;

	// Do things to all the eDonkey2000 computers we're connected to
	void CloseDonkeys();                           // Disconnect from all the eDonkey2000 computers we're connected to
	void SendDonkeyDownload(const CDownloadWithTiger* pDownload); // Tell all the connected eDonkey2000 computers about pDownload

	// Send eDonkey2000 packets
	BOOL PushDonkey(uint32_t nClientID, const IN_ADDR& pServerAddress, uint16_t nServerPort); // Send a callback request packet
    BOOL FindDonkeySources(const Hashes::Ed2kHash& oED2K, IN_ADDR* pServerAddress, uint16_t nServerPort);

// Classes that inherit from this one can get to protected members, but unrelated classes can't
protected:
	// Hash arrays used by FindDonkeySources
	uint32_t				m_tEDSources[256];		// 256 MD4 hashes
    Hashes::Ed2kHash	m_oEDSources[256];

	void RunGlobalStatsRequests();
};
