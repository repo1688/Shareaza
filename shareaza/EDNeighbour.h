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
	CListCompat< Hashes::Guid > m_pQueries;
	uint32_t		m_nFilesSent;

// Operations
public:
	BOOL	SendSharedDownload(const CDownloadWithTiger* pDownload);
	uint32_t	GetID() const;
private:
	BOOL	OnPacket(CEDPacket* pPacket);
	BOOL	OnRejected(CEDPacket* pPacket);
	BOOL	OnServerMessage(CEDPacket* pPacket);
	BOOL	OnIdChange(CEDPacket* pPacket);
	BOOL	OnServerList(CEDPacket* pPacket);
	BOOL	OnServerStatus(CEDPacket* pPacket);
	BOOL	OnServerIdent(CEDPacket* pPacket);
	BOOL	OnCallbackRequested(CEDPacket* pPacket);
	BOOL	OnSearchResults(CEDPacket* pPacket);
	BOOL	OnFoundSources(CEDPacket* pPacket);
	BOOL	SendSharedFiles();
	bool	IsGoodSize(QWORD nFileSize) const;			// Is file has good size for current ed2k-server?
	BOOL	SendLogin();

// Overrides
public:
	virtual BOOL	ConnectTo(const IN_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	ConnectTo(const IN6_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic);
	virtual BOOL	Send(CPacket* pPacket, BOOL bRelease = TRUE, BOOL bBuffered = FALSE);
	virtual uint32_t	GetUserCount() const { return m_nUserCount; }
	virtual uint32_t	GetUserLimit() const { return m_nUserLimit; }

	// Process packets from input buffer
	virtual BOOL	ProcessPackets(CBuffer* pInput);

protected:
	// Process packets from internal input buffer
	virtual BOOL	ProcessPackets();

	virtual BOOL	SendQuery(const CQuerySearch* pSearch, CPacket* pPacket, BOOL bLocal);
	virtual BOOL	OnRun();
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnRead();
};
