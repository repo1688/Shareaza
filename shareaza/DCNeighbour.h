#pragma once

#include "Neighbour.h"

class CDCPacket;


class CDCNeighbour : public CNeighbour
{
public:
	CDCNeighbour();
	virtual ~CDCNeighbour();

	virtual bool	ConnectTo(const in_addr* pAddress, uint16_t nPort, bool bAutomatic);
	virtual bool	ConnectTo(const in6_addr* pAddress, uint16_t nPort, bool bAutomatic);
	virtual bool	Send(CPacket* pPacket, bool bRelease = true, bool bBuffered = false);

	// Process packets from input buffer
	virtual bool	ProcessPackets(CBuffer* pInput);

	// Send $ConnectToMe command
	bool			ConnectToMe(const std::wstring& sNick);

	std::wstring			m_sNick;		// User nick on this hub
	bool			m_bNickValid;	// User nick was accepted
	in_addr			m_nMyAddress;	// IP on this hub
	bool			m_bExtended;	// Using extended protocol
	std::list< std::wstring >		m_oFeatures;	// Remote client supported features

protected:
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnRead();

	// Process packets from internal input buffer
	virtual bool	ProcessPackets();

	// Got DC++ command
	bool			OnPacket(CDCPacket* pPacket);
	// Got ping
	bool			OnPing();
	// Got search request
	bool			OnQuery(CDCPacket* pPacket);
	// Got $Lock command
	bool			OnLock(char* szParams);
	// Got $Supports command
	bool			OnSupports(char* szParams);
	// Got $Hello command
	bool			OnHello(char* szNick);
	// Got $HubName command
	bool			OnHubName(CDCPacket* pPacket);
	// Got $HubTopic command
	bool			OnHubTopic(CDCPacket* pPacket);
	// Got $OpList command
	bool			OnOpList(char* szParams);
	// Got $MyINFO command
	bool			OnUserInfo(char* szInfo);
	// Got $Quit command
	bool			OnQuit(char* szNick);
	// Got $UserIP command
	bool			OnUserIP(char* szIP);
	// Got $ConnectToMe command
	bool			OnConnectToMe(char* szParams);
	// Got $ForceMove command
	bool			OnForceMove(char* szParams);
	// Got $RevConnectToMe command
	bool			OnRevConnectToMe(char* szParams);
	// Got $ZOn command
	bool			OnZOn();
	// Got $ValidateDenide command
	bool			OnValidateDenide();
	// Got $GetPass command
	bool			OnGetPass();
	// Got unknown message
	bool			OnUnknown(CDCPacket* pPacket);

	// Send $MyINFO command
	bool			SendUserInfo();
};
