#pragma once

#include "Neighbour.h"

class CDCPacket;


class CDCNeighbour : public CNeighbour
{
public:
	CDCNeighbour();
	virtual ~CDCNeighbour();

	virtual BOOL	ConnectTo(const IN_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	ConnectTo(const IN6_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	Send(CPacket* pPacket, BOOL bRelease = TRUE, BOOL bBuffered = FALSE);

	// Process packets from input buffer
	virtual BOOL	ProcessPackets(CBuffer* pInput);

	// Send $ConnectToMe command
	BOOL			ConnectToMe(const CString& sNick);

	CString			m_sNick;		// User nick on this hub
	BOOL			m_bNickValid;	// User nick was accepted
	in_addr			m_nMyAddress;	// IP on this hub
	BOOL			m_bExtended;	// Using extended protocol
	CStringList		m_oFeatures;	// Remote client supported features

protected:
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnRead();

	// Process packets from internal input buffer
	virtual BOOL	ProcessPackets();

	// Got DC++ command
	BOOL			OnPacket(CDCPacket* pPacket);
	// Got ping
	BOOL			OnPing();
	// Got search request
	BOOL			OnQuery(CDCPacket* pPacket);
	// Got $Lock command
	BOOL			OnLock(LPSTR szParams);
	// Got $Supports command
	BOOL			OnSupports(LPSTR szParams);
	// Got $Hello command
	BOOL			OnHello(LPSTR szNick);
	// Got $HubName command
	BOOL			OnHubName(CDCPacket* pPacket);
	// Got $HubTopic command
	BOOL			OnHubTopic(CDCPacket* pPacket);
	// Got $OpList command
	BOOL			OnOpList(LPSTR szParams);
	// Got $MyINFO command
	BOOL			OnUserInfo(LPSTR szInfo);
	// Got $Quit command
	BOOL			OnQuit(LPSTR szNick);
	// Got $UserIP command
	BOOL			OnUserIP(LPSTR szIP);
	// Got $ConnectToMe command
	BOOL			OnConnectToMe(LPSTR szParams);
	// Got $ForceMove command
	BOOL			OnForceMove(LPSTR szParams);
	// Got $RevConnectToMe command
	BOOL			OnRevConnectToMe(LPSTR szParams);
	// Got $ZOn command
	BOOL			OnZOn();
	// Got $ValidateDenide command
	BOOL			OnValidateDenide();
	// Got $GetPass command
	BOOL			OnGetPass();
	// Got unknown message
	BOOL			OnUnknown(CDCPacket* pPacket);

	// Send $MyINFO command
	BOOL			SendUserInfo();
};
