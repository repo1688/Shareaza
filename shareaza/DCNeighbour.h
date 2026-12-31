#pragma once

#include "Neighbour.h"

class CDCPacket;


class CDCNeighbour : public CNeighbour
{
public:
	CDCNeighbour();
	virtual ~CDCNeighbour();

	virtual BOOL	ConnectTo(const in_addr* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	ConnectTo(const in6_addr* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	Send(CPacket* pPacket, BOOL bRelease = TRUE, BOOL bBuffered = FALSE);

	// Process packets from input buffer
	virtual BOOL	ProcessPackets(CBuffer* pInput);

	// Send $ConnectToMe command
	BOOL			ConnectToMe(const std::wstring& sNick);

	std::wstring			m_sNick;		// User nick on this hub
	BOOL			m_bNickValid;	// User nick was accepted
	in_addr			m_nMyAddress;	// IP on this hub
	BOOL			m_bExtended;	// Using extended protocol
	std::list< std::wstring >		m_oFeatures;	// Remote client supported features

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
	BOOL			OnLock(char* szParams);
	// Got $Supports command
	BOOL			OnSupports(char* szParams);
	// Got $Hello command
	BOOL			OnHello(char* szNick);
	// Got $HubName command
	BOOL			OnHubName(CDCPacket* pPacket);
	// Got $HubTopic command
	BOOL			OnHubTopic(CDCPacket* pPacket);
	// Got $OpList command
	BOOL			OnOpList(char* szParams);
	// Got $MyINFO command
	BOOL			OnUserInfo(char* szInfo);
	// Got $Quit command
	BOOL			OnQuit(char* szNick);
	// Got $UserIP command
	BOOL			OnUserIP(char* szIP);
	// Got $ConnectToMe command
	BOOL			OnConnectToMe(char* szParams);
	// Got $ForceMove command
	BOOL			OnForceMove(char* szParams);
	// Got $RevConnectToMe command
	BOOL			OnRevConnectToMe(char* szParams);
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
