#pragma once

#include "Connection.h"


enum MessageType
{
	cmtNull,
	cmtMessage,	// Chat message
	cmtAction,	// Chat action
	cmtStatus,	// Regular status message (gray)
	cmtError,	// Error message (red)
	cmtInfo,	// Informational message (black)
	cmtProfile,	// Profile received
	cmtCaption	// Set chat window caption
};

enum UserType
{
	cutMe,
	cutUser,
	cutOperator
};

#define WM_CHAT_MESSAGE				(WM_APP+70)
#define WM_CHAT_ADD_USER			(WM_APP+71)
#define WM_CHAT_DELETE_USER			(WM_APP+72)


class CChatMessage
{
public:
	inline CChatMessage(MessageType bType = cmtNull, const CString& sFrom = CString(), const CString& sMessage = CString(), HBITMAP hBitmap = NULL)
		: m_bType( bType ), m_sFrom( sFrom ), m_sMessage( sMessage ), m_hBitmap( hBitmap ) {}

	inline CChatMessage(const CChatMessage& pMsg)
		: m_bType( pMsg.m_bType ), m_sFrom( pMsg.m_sFrom ), m_sMessage( pMsg.m_sMessage ), m_hBitmap( pMsg.m_hBitmap ) {}

	inline CChatMessage& operator=(const CChatMessage& pMsg)
		{ m_bType = pMsg.m_bType; m_sFrom = pMsg.m_sFrom; m_sMessage = pMsg.m_sMessage; m_hBitmap = pMsg.m_hBitmap; return *this; }

	MessageType	m_bType;
	CString		m_sFrom;
	CString		m_sMessage;
	HBITMAP		m_hBitmap;
};


class CChatUser
{
public:
	inline CChatUser(UserType bType = cutUser, const CString& sNick = CString(), const CString& sDescription = CString())
		: m_bType( bType ), m_sNick( sNick ), m_sDescription( sDescription ) {}

	inline CChatUser(const CChatUser& pUser)
		: m_bType( pUser.m_bType ), m_sNick( pUser.m_sNick ), m_sDescription( pUser.m_sDescription ), m_sUserAgent( pUser.m_sUserAgent ) {}

	inline CChatUser& operator=(const CChatUser& pUser)
		{ m_bType = pUser.m_bType; m_sNick = pUser.m_sNick; m_sDescription = pUser.m_sDescription; m_sUserAgent = pUser.m_sUserAgent; return *this;}

	typedef CMap< CString, const CString&, CChatUser*, CChatUser* > Map;
	typedef CList< CChatUser > List;

	UserType	m_bType;
	CString		m_sNick;
	CString		m_sDescription;
	CString		m_sUserAgent;
};


class CDCPacket;
class CDCClient;
class CEDPacket;
class CEDClient;
class CG2Packet;
class CGProfile;


class CChatSession : public CConnection
{
public:
	CChatSession(PROTOCOLID nProtocol = PROTOCOL_ANY);
	virtual ~CChatSession();

	enum
	{
		cssNull, cssConnecting, cssRequest1, cssHeaders1, cssRequest2, cssHeaders2,
		cssRequest3, cssHeaders3, cssHandshake, cssActive
	};

	Hashes::Guid	m_oGUID;
	BOOL			m_bMustPush;
	CString			m_sNick;
	BOOL			m_bUnicode;		// ED2K Client in UTF-8 format
	DWORD			m_nClientID;	// ED2K Client ID (if appropriate)
	SOCKADDR_IN		m_pServer;		// ED2K server (if appropriate)

	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(UINT nError = 0);
	virtual void	OnDropped();
	virtual void	AddUser(CChatUser* pUser);
	virtual void	DeleteUser(CString* pUser);

	BOOL			Connect();
	TRISTATE		GetConnectedState() const;
	void			MakeActive(BOOL bAddUsers = TRUE);
	void			OnMessage(CPacket* pPacket);
	BOOL			SendPush(BOOL bAutomatic);
	BOOL			OnPush(const Hashes::Guid& oGUID, CConnection* pConnection);
	BOOL			SendPrivateMessage(bool bAction, const CString& strText);
	void			OnOpenWindow();
	void			OnCloseWindow();
	inline bool		IsOnline() const
	{
		return ( m_nState > cssConnecting );
	}

protected:
	int				m_nState;
	TRISTATE		m_bOld;			// Chat version: TRI_TRUE = CHAT/0.1
	DWORD			m_tPushed;
	CGProfile*		m_pProfile;
	CList< MSG >	m_pMessages;	// Undelivered messages queue

	virtual BOOL	OnRun();
	virtual BOOL	OnConnected();
	virtual BOOL	OnRead();
	virtual BOOL	OnHeaderLine(CString& strHeader, CString& strValue);
	virtual BOOL	OnHeadersComplete();

	void	Command(UINT nCommand);
	void	StatusMessage(MessageType bType, UINT nID, ...);
	void	NotifyMessage(MessageType bType, const CString& sFrom, const CString& sMessage = CString(), HBITMAP hBitmap = NULL);
	void	ProcessMessages();
	void	ClearMessages();

	// G1/G2

	BOOL	ReadHandshake();
	BOOL	ReadG2();
	void	Send(CG2Packet* pPacket);
	BOOL	OnEstablished();
	BOOL	OnProfileChallenge(CG2Packet* pPacket);
	BOOL	OnProfileDelivery(CG2Packet* pPacket);
	BOOL	OnChatRequest(CG2Packet* pPacket);
	BOOL	OnChatAnswer(CG2Packet* pPacket);
	BOOL	OnChatMessage(CG2Packet* pPacket);

	BOOL	ReadG1();
	void	OnChatMessage(const CString& sFrom, const CString& sMessage);

	// DC++

	BOOL	ReadDC();
	BOOL	SendDC();
	BOOL	Send(CDCPacket* pPacket);
	BOOL	OnChatMessage(CDCPacket* pPacket);

	// ED2K

	BOOL	ReadED2K();
	BOOL	SendED2K();
	BOOL	Send(CEDPacket* pPacket);
	BOOL	OnChatMessage(CEDPacket* pPacket);
	BOOL	OnCaptchaRequest(CEDPacket* pPacket);
	BOOL	OnCaptchaResult(CEDPacket* pPacket);
};
