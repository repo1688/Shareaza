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

	virtual BOOL	Send(CPacket* pPacket, BOOL bRelease = TRUE, BOOL bBuffered = FALSE);
	virtual BOOL	SendQuery(const CQuerySearch* pSearch, CPacket* pPacket, BOOL bLocal);
	virtual uint32_t	GetUserCount() const { return m_nLeafCount; }
	virtual uint32_t	GetUserLimit() const { return m_nLeafLimit; }

	// Process packets from specified buffer
	virtual BOOL	ProcessPackets(CBuffer* pInput);

	BOOL			OnPing(CG2Packet* pPacket, BOOL bTCP = TRUE);
	BOOL			OnPong(CG2Packet* pPacket, BOOL bTCP = TRUE);
	BOOL			OnPacket(CG2Packet* pPacket);
	void			SendLNI();
	BOOL			OnLNI(CG2Packet* pPacket);
	void			SendKHL();
	BOOL			OnKHL(CG2Packet* pPacket);
	void			SendHAW();
	BOOL			OnHAW(CG2Packet* pPacket);
	BOOL			OnQuery(CG2Packet* pPacket);
	BOOL			OnQueryAck(CG2Packet* pPacket);
	BOOL			OnQueryKeyReq(CG2Packet* pPacket);
	BOOL			OnQueryKeyAns(CG2Packet* pPacket);
	bool			OnPush(CG2Packet* pPacket);
	BOOL			OnProfileChallenge(CG2Packet* pPacket);
	BOOL			OnProfileDelivery(CG2Packet* pPacket);

	static CG2Packet* CreateLNIPacket(CG2Neighbour* pOwner = NULL);
	static CG2Packet* CreateKHLPacket(CG2Neighbour* pOwner = NULL);
	static BOOL		ParseKHLPacket(CG2Packet* pPacket, const SOCKADDR* pHost);

public:
	uint32_t				m_nLeafCount;
	uint32_t				m_nLeafLimit;
	BOOL				m_bCachedKeys;
	CRouteCache*		m_pGUIDCache;
	CHubHorizonGroup*	m_pHubGroup;

protected:
	uint64_t				m_tLastRun;
	LONG				m_tAdjust;				// Time adjust of neighbour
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
	CListCompat< CG2Packet* >	m_pOutbound;			// Queue of outbound packets
	BOOL				m_bFirewalled;			// Is the client reporting they are firewalled from /LNI/FW

protected:
	virtual BOOL	OnRead();
	virtual BOOL	OnWrite();
	virtual BOOL	OnRun();

	void			SendStartups();

	// Process packets from internal input buffer
	virtual BOOL	ProcessPackets();
};
