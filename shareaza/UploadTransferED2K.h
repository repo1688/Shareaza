#pragma once

#include "UploadTransfer.h"
#include "FileFragments.hpp"

class CEDClient;
class CEDPacket;

class CUploadTransferED2K : public CUploadTransfer
{
// Construction
public:
	CUploadTransferED2K(CEDClient* pClient);
	virtual ~CUploadTransferED2K();
	
// Attributes
public:
	CEDClient*		m_pClient;					// The remote client.
	int32_t				m_nRanking;					// The last queue position the remote client was sent.
	uint64_t			m_tRankingSent;				// The time a queue ranking packet was last sent.
	uint64_t			m_tRankingCheck;			// The time the queue position was last checked.
	uint64_t			m_tLastRun;					// The time the transfer was last run
private:
	Fragments::Queue m_oRequested;
	Fragments::Queue m_oServed;

// Operations
public:
    BOOL			Request(const Hashes::Ed2kHash& oED2K);
	virtual void	Close(const wchar_t* pszReason = NULL);
	virtual BOOL	OnRun();
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual void	OnQueueKick();
	virtual uint32_t	GetMeasuredSpeed();
public:
	BOOL	OnRunEx(uint64_t tNow);
	BOOL	OnQueueRelease(CEDPacket* pPacket);
	BOOL	OnRequestParts(CEDPacket* pPacket);
	BOOL	OnReask();
protected:
	void	Cleanup(BOOL bDequeue = TRUE);
	void	Send(CEDPacket* pPacket, BOOL bRelease = TRUE);
	BOOL	CheckRanking();		// Check the client's Q rank. Start upload or send notification if required.
	void	AddRequest(QWORD nOffset, QWORD nLength);
	BOOL	ServeRequests();
	BOOL	StartNextRequest();
	BOOL	DispatchNextChunk();
	BOOL	CheckFinishedRequest();

public:		// 64bit Large file support
	BOOL	OnRequestParts64(CEDPacket* pPacket);
};
