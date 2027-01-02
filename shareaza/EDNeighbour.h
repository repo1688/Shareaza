#pragma once

#include "Neighbour.h"

class CEDPacket;
class CDownloadWithTiger;


class CEDNeighbour : public CNeighbour
{
// Construction
public:
	CEDNeighbour();
	virtual ~CEDNeighbour();

// Attributes
public:
	uint32_t		m_nClientID;
	uint32_t		m_nUserCount;
	uint32_t		m_nUserLimit;
	uint32_t		m_nFileLimit;
	uint32_t		m_nTCPFlags;
	uint32_t		m_nUDPFlags;
	std::list< Hashes::Guid > m_pQueries;
	uint32_t		m_nFilesSent;

// Operations
public:
	bool	SendSharedDownload(const CDownloadWithTiger* pDownload);
	uint32_t	GetID() const;
private:
	bool	OnPacket(CEDPacket* pPacket);
	bool	OnRejected(CEDPacket* pPacket);
	bool	OnServerMessage(CEDPacket* pPacket);
	bool	OnIdChange(CEDPacket* pPacket);
	bool	OnServerList(CEDPacket* pPacket);
	bool	OnServerStatus(CEDPacket* pPacket);
	bool	OnServerIdent(CEDPacket* pPacket);
	bool	OnCallbackRequested(CEDPacket* pPacket);
	bool	OnSearchResults(CEDPacket* pPacket);
	bool	OnFoundSources(CEDPacket* pPacket);
	bool	SendSharedFiles();
	bool	IsGoodSize(uint64_t nFileSize) const;			// Is file has good size for current ed2k-server?
	bool	SendLogin();

// Overrides
public:
	virtual bool	ConnectTo(const in_addr* pAddress, uint16_t nPort, bool bAutomatic);
	virtual bool	ConnectTo(const in6_addr* pAddress, uint16_t nPort, bool bAutomatic);
	virtual bool	Send(CPacket* pPacket, bool bRelease = true, bool bBuffered = false);
	virtual uint32_t	GetUserCount() const { return m_nUserCount; }
	virtual uint32_t	GetUserLimit() const { return m_nUserLimit; }

	// Process packets from input buffer
	virtual bool	ProcessPackets(CBuffer* pInput);

protected:
	// Process packets from internal input buffer
	virtual bool	ProcessPackets();

	virtual bool	SendQuery(const CQuerySearch* pSearch, CPacket* pPacket, bool bLocal);
	virtual bool	OnRun();
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnRead();
};
