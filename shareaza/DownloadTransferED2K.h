#pragma once

#include "DownloadTransfer.h"
#include "ZLibWarp.h"

class CEDClient;
class CEDPacket;

class CDownloadTransferED2K : public CDownloadTransfer  
{
// Construction
public:
	CDownloadTransferED2K(CDownloadSource* pSource);
	virtual ~CDownloadTransferED2K();
	
// Attributes
public:
	CEDClient*		m_pClient;
	bool			m_bHashset;
	uint64_t			m_tRanking;				//When queue ranking was last received
	bool			m_bUDP;
protected:
	z_streamp		m_pInflatePtr;
	CBuffer*		m_pInflateBuffer;
	uint64_t			m_nInflateOffset;
	uint64_t			m_nInflateLength;
	uint64_t			m_nInflateRead;
	uint64_t			m_nInflateWritten;

// Operations
public:
	bool	OnRunEx(uint64_t tNow);
	bool	OnFileReqAnswer(CEDPacket* pPacket);
	bool	OnFileNotFound(CEDPacket* pPacket);
	bool	OnFileStatus(CEDPacket* pPacket);
	bool	OnHashsetAnswer(CEDPacket* pPacket);
	bool	OnQueueRank(CEDPacket* pPacket);
	bool	OnRankingInfo(CEDPacket* pPacket);
	bool	OnFileComment(CEDPacket* pPacket);
	bool	OnStartUpload(CEDPacket* pPacket);
	bool	OnFinishUpload(CEDPacket* pPacket);
	bool	OnSendingPart(CEDPacket* pPacket);
	bool	OnCompressedPart(CEDPacket* pPacket);
	void	SetQueueRank(int32_t nRank);
	bool	OnSendingPart64(CEDPacket* pPacket);
	bool	OnCompressedPart64(CEDPacket* pPacket);
protected:
	void	Send(CEDPacket* pPacket, bool bRelease = true);
	bool	SendPrimaryRequest();
	bool	SendSecondaryRequest();
	void	ClearRequests();
	bool	RunQueued(uint64_t tNow);

// Overides
public:
	virtual bool	Initiate();
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetMeasuredSpeed();
	virtual bool	SubtractRequested(Fragments::List& ppFragments) const;
	virtual bool	OnRun();
	virtual bool	OnConnected();
	virtual void	OnDropped();
protected:
	virtual bool	SendFragmentRequests();
};
