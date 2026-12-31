#pragma once

#include "Connection.h"

class CBuffer;


class CTransfer : public CConnection
{
public:
	CTransfer(PROTOCOLID nProtocol = PROTOCOL_ANY);
	virtual ~CTransfer();

	sockaddr_in			m_pServer;			// Reference server (ED2K, DC++)
	std::wstring				m_sRemoteNick;		// Remote user nick
	std::list< std::wstring >	m_pSourcesSent;
	std::vector< std::wstring >	m_pHeaderName;
	std::vector< std::wstring >	m_pHeaderValue;
	int32_t					m_nState;			// Common state code
	uint32_t				m_nBandwidth;		// Bandwidth allocated
	QWORD				m_nOffset;			// Fragment offset
	QWORD				m_nLength;			// Fragment length
	QWORD				m_nPosition;		// Fragment position
	uint64_t				m_tRequest;			// The time a request was sent

	virtual BOOL	ConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual BOOL	ConnectToIPv6(const in6_addr* pAddress, uint16_t nPort);
	virtual BOOL	SSLConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(const wchar_t* pszReason = NULL);
	virtual void	OnOutputQueued() throw();

protected:
	void			ClearHeaders();
	virtual BOOL	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
};
