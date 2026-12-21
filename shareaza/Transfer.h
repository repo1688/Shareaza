#pragma once

#include "Connection.h"

class CBuffer;


class CTransfer abstract : public CConnection
{
public:
	CTransfer(PROTOCOLID nProtocol = PROTOCOL_ANY);
	virtual ~CTransfer();

	SOCKADDR_IN			m_pServer;			// Reference server (ED2K, DC++)
	std::wstring				m_sRemoteNick;		// Remote user nick
	uint32_t				m_nRunCookie;
	CListCompat< std::wstring >	m_pSourcesSent;
	// Phase 3: vector<CString> 替代原 MFC 动态数组（无需 POSITION/Find 语义）
	std::vector< std::wstring >	m_pHeaderName;
	std::vector< std::wstring >	m_pHeaderValue;
	int32_t					m_nState;			// Common state code
	uint32_t				m_nBandwidth;		// Bandwidth allocated
	QWORD				m_nOffset;			// Fragment offset
	QWORD				m_nLength;			// Fragment length
	QWORD				m_nPosition;		// Fragment position
	uint32_t				m_tRequest;			// The time a request was sent

	virtual BOOL	ConnectTo(const IN_ADDR* pAddress, uint16_t nPort);
	virtual BOOL	ConnectToIPv6(const IN6_ADDR* pAddress, uint16_t nPort);
	virtual BOOL	SSLConnectTo(const IN_ADDR* pAddress, uint16_t nPort);
	virtual BOOL	SSLConnectToIPv6(const IN6_ADDR* pAddress, uint16_t nPort);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(UINT nError = 0);

protected:
	void			ClearHeaders();
	virtual BOOL	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
};
