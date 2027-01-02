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
	uint64_t				m_nOffset;			// Fragment offset
	uint64_t				m_nLength;			// Fragment length
	uint64_t				m_nPosition;		// Fragment position
	uint64_t				m_tRequest;			// The time a request was sent

	virtual bool	ConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual bool	ConnectToIPv6(const in6_addr* pAddress, uint16_t nPort);
	virtual bool	SSLConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(const wchar_t* pszReason = nullptr);
	virtual void	OnOutputQueued() throw();

protected:
	void			ClearHeaders();
	virtual bool	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
};
