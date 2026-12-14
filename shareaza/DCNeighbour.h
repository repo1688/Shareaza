#pragma once

#include "Neighbour.h"
#include "ChatSession.h"

class CChatSession;
class CDCPacket;


class CDCNeighbour : public CNeighbour
{
public:
	CDCNeighbour();
	virtual ~CDCNeighbour();

	virtual BOOL	ConnectTo(const IN_ADDR* pAddress, WORD nPort, BOOL bAutomatic);
	virtual BOOL	ConnectTo(const IN6_ADDR* pAddress, WORD nPort, BOOL bAutomatic);
	virtual BOOL	Send(CPacket* pPacket, BOOL bRelease = TRUE, BOOL bBuffered = FALSE);
	virtual DWORD	GetUserCount() const { return (DWORD)m_oUsers.GetCount(); }

	// Process packets from input buffer
	virtual BOOL	ProcessPackets(CBuffer* pInput);

	// Send $ConnectToMe command
	BOOL			ConnectToMe(const CString& sNick);

	// Find user
	CChatUser*		GetUser(const CString& sNick) const;

	// Chat window was (re)opened
	void			OnChatOpen(CChatSession* pSession);

	CString			m_sNick;		// User nick on this hub
	BOOL			m_bNickValid;	// User nick was accepted
	in_addr			m_nMyAddress;	// IP on this hub
	BOOL			m_bExtended;	// Using extended protocol
	CStringList		m_oFeatures;	// Remote client supported features

protected:
	CChatUser::Map	m_oUsers;		// Hub user list

	void			RemoveAllUsers();

	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnRead();

	// Process packets from internal input buffer
	virtual BOOL	ProcessPackets();

	// Got DC++ command
	BOOL			OnPacket(CDCPacket* pPacket);
	// Got ping
	BOOL			OnPing();
	// Got chat message
	BOOL			OnChat(CDCPacket* pPacket);
	// Got private chat message
	BOOL			OnChatPrivate(CDCPacket* pPacket);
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
