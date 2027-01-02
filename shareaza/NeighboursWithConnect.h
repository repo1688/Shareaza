#pragma once

#include "NeighboursWithRouting.h"

class CConnection;


class CNeighboursWithConnect : public CNeighboursWithRouting
{
protected:
	void EnableProtocolForManualConnect(PROTOCOLID nProtocol);

	CNeighboursWithConnect();
	virtual ~CNeighboursWithConnect();

public:
	// All neighbours average incoming speed (bytes/second)
	uint32_t BandwidthIn() const { return m_nBandwidthIn; }

	// All neighbours average outgoing speed (bytes/second)
	uint32_t BandwidthOut() const { return m_nBandwidthOut; }

	// Connect to a computer at an IP address, and accept a connection from a computer that has connected to us
	CNeighbour* ConnectTo(const in_addr& pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bAutomatic = false, bool bNoUltraPeer = false);
	CNeighbour* ConnectTo(const in6_addr& pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bAutomatic = false, bool bNoUltraPeer = false);
	
	bool OnAccept(CConnection* pConnection);

	virtual void Close();
	virtual void OnRun();

	// Determine our role on the Gnutella2 network
	bool  IsG2Leaf() const;							// Returns true if we are acting as a Gnutella2 leaf on at least one connection
	bool  IsG2Hub() const;							// Returns true if we are acting as a Gnutella2 hub on at least one connection
	uint32_t IsG2HubCapable(bool bIgnoreTime = false, bool bDebug = false) const; // Returns true if we have a computer and Internet connection powerful enough to become a Gnutella2 hub

	// Determine our role on the Gnutella network
	bool  IsG1Leaf() const;							// Returns true if we are acting as a Gnutella leaf on at least one connection
	bool  IsG1Ultrapeer() const;					// Returns true if we are acting as a Gnutella ultrapeer on at least one connection
	uint32_t IsG1UltrapeerCapable(bool bIgnoreTime = false, bool bDebug = false) const; // Returns true if we have a computer and Internet connection powerful enough to become a Gnutella ultrapeer

	// The number of connections we have older than 1.5 seconds and finished with the handshake
	uint32_t GetStableCount() const { return m_nStableCount; }

	// The last time a neighbour connection attempt was made (in ticks)
	uint64_t LastConnect() const { return m_tLastConnect; }

	// Determine our needs on the given network, Gnutella or Gnutella2
	bool NeedMoreHubs(PROTOCOLID nProtocol) const;	// Returns true if we need more hub connections on the given network
	bool NeedMoreLeafs(PROTOCOLID nProtocol) const;	// Returns true if we need more leaf connections on the given network
	//BOOL IsHubLoaded(PROTOCOLID nProtocol) const;	// Returns true if we have more than 75% of the number of hub connections settings says is our limit

	void PeerPrune(PROTOCOLID nProtocol);	// Close hub to hub connections when we get demoted to the leaf role (do)

private:
	uint32_t m_nBandwidthIn;					// All neighbours average incoming speed (bytes/second)
	uint32_t m_nBandwidthOut;					// All neighbours average outgoing speed (bytes/second)
	// Member variables that tell our current role on the Gnutella and Gnutella2 networks
	bool m_bG2Leaf;							// True if we are a leaf to at least one computer on the Gnutella2 network
	bool m_bG2Hub;							// True if we are a hub to at least one computer on the Gnutella2 network
	bool m_bG1Leaf;							// True if we are a leaf to at least one computer on the Gnutella network
	bool m_bG1Ultrapeer;					// True if we are an ultrapeer to at least one computer on the Gnutella network
	uint32_t m_nStableCount;					// The number of connections we have older than 1.5 seconds and finished with the handshake
	uint32_t m_tHubG2Promotion;				// Time we were promoted to a G2 hub (in seconds)
	uint32_t m_tPresent[ PROTOCOL_LAST ];		// The time when we last connected to a hub for each network (in seconds)
	uint32_t m_tPriority[ PROTOCOL_LAST ];		// The time when we last connected to priority server to make delay between priority and regular servers (in seconds)
	uint64_t m_tLastConnect;					// The last time a neighbour connection attempt was made (in ticks)

	// Make new connections and close existing ones
	void MaintainNodeStatus();				// Determine our node status
	void Maintain();						// Count how many connections we have, and initiate or close them to match the ideal numbers in settings
	uint32_t CalculateSystemPerformanceScore(bool bDebug) const;
};
