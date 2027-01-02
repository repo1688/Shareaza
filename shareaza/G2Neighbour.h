#pragma once

#include "Neighbour.h"

class CPacket;
class CG2Packet;
class CHubHorizonGroup;
class CQuerySearch;
class CRouteCache;


class CG2Neighbour : public CNeighbour
{
public:
	CG2Neighbour(CNeighbour* pBase);
	virtual ~CG2Neighbour();

	virtual bool	Send(CPacket* pPacket, bool bRelease = true, bool bBuffered = false);
	virtual bool	SendQuery(const CQuerySearch* pSearch, CPacket* pPacket, bool bLocal);
	virtual uint32_t	GetUserCount() const { return m_nLeafCount; }
	virtual uint32_t	GetUserLimit() const { return m_nLeafLimit; }

	// Process packets from specified buffer
	virtual bool	ProcessPackets(CBuffer* pInput);

	bool			OnPing(CG2Packet* pPacket, bool bTCP = true);
	bool			OnPong(CG2Packet* pPacket, bool bTCP = true);
	bool			OnPacket(CG2Packet* pPacket);
	void			SendLNI();
	bool			OnLNI(CG2Packet* pPacket);
	void			SendKHL();
	bool			OnKHL(CG2Packet* pPacket);
	void			SendHAW();
	bool			OnHAW(CG2Packet* pPacket);
	bool			OnQuery(CG2Packet* pPacket);
	bool			OnQueryAck(CG2Packet* pPacket);
	bool			OnQueryKeyReq(CG2Packet* pPacket);
	bool			OnQueryKeyAns(CG2Packet* pPacket);
	bool			OnPush(CG2Packet* pPacket);
	bool			OnProfileChallenge(CG2Packet* pPacket);
	bool			OnProfileDelivery(CG2Packet* pPacket);

	static CG2Packet* CreateLNIPacket(CG2Neighbour* pOwner = nullptr);
	static CG2Packet* CreateKHLPacket(CG2Neighbour* pOwner = nullptr);
	static bool		ParseKHLPacket(CG2Packet* pPacket, const sockaddr* pHost);

public:
	uint32_t				m_nLeafCount;
	uint32_t				m_nLeafLimit;
	bool				m_bCachedKeys;
	CRouteCache*		m_pGUIDCache;
	CHubHorizonGroup*	m_pHubGroup;

protected:
	uint64_t				m_tLastRun;
	int32_t				m_tAdjust;				// Time adjust of neighbour
	uint64_t				m_tLastPingIn;			// Time when /PI packet recievied
	uint64_t				m_tLastPingOut;			// Time when /PI packet sent
	uint64_t				m_tLastRelayPingIn;		// Time when /PI/UDP packet recievied
	uint64_t				m_tLastRelayPingOut;	// Time when /PI/UDP packet sent
	uint32_t				m_nCountRelayPingOut;	// Number of /PI/UDP packets sent
	uint64_t				m_tLastRelayedPingIn;	// Time when /PI/RELAY/UDP packet recievied
	uint64_t				m_tLastRelayedPingOut;	// Time when /PI/RELAY/UDP packet sent
	uint64_t				m_tLastKHLOut;			// Time when KHL packet sent
	uint64_t				m_tLastLNIOut;			// Time when LNI packet sent
	uint32_t				m_nCountLNIIn;			// Number of LNI packets recievied
	uint64_t				m_tLastHAWOut;			// Time when HAW packet sent
	uint64_t				m_tLastQueryIn;			// Time when Q2 packet recievied
	std::list< CG2Packet* >	m_pOutbound;			// Queue of outbound packets
	bool				m_bFirewalled;			// Is the client reporting they are firewalled from /LNI/FW

protected:
	virtual bool	OnRead();
	virtual bool	OnWrite();
	virtual bool	OnRun();

	void			SendStartups();

	// Process packets from internal input buffer
	virtual bool	ProcessPackets();
};
