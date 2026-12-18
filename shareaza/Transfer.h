#pragma once

#include "Connection.h"

class CBuffer;


class CTransfer abstract : public CConnection
{
public:
	CTransfer(PROTOCOLID nProtocol = PROTOCOL_ANY);
	virtual ~CTransfer();

	SOCKADDR_IN			m_pServer;			// Reference server (ED2K, DC++)
	CString				m_sRemoteNick;		// Remote user nick
	DWORD				m_nRunCookie;
	CList< CString >	m_pSourcesSent;
	// Phase 3: CArray<CString> → std::vector<CString>（无需 POSITION/Find 语义）
	std::vector< CString >	m_pHeaderName;
	std::vector< CString >	m_pHeaderValue;
	int					m_nState;			// Common state code
	DWORD				m_nBandwidth;		// Bandwidth allocated
	QWORD				m_nOffset;			// Fragment offset
	QWORD				m_nLength;			// Fragment length
	QWORD				m_nPosition;		// Fragment position
	DWORD				m_tRequest;			// The time a request was sent

	virtual BOOL	ConnectTo(const IN_ADDR* pAddress, WORD nPort);
	virtual BOOL	ConnectToIPv6(const IN6_ADDR* pAddress, WORD nPort);
	virtual BOOL	SSLConnectTo(const IN_ADDR* pAddress, WORD nPort);
	virtual BOOL	SSLConnectToIPv6(const IN6_ADDR* pAddress, WORD nPort);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(UINT nError = 0);

protected:
	void			ClearHeaders();
	virtual BOOL	OnHeaderLine(CString& strHeader, CString& strValue);
};
