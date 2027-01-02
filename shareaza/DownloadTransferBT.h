#pragma once

#include "DownloadTransfer.h"

class CBTClient;
class CBTPacket;


class CDownloadTransferBT : public CDownloadTransfer
{
// Construction
public:
	CDownloadTransferBT(CDownloadSource* pSource, CBTClient* pClient);
	virtual ~CDownloadTransferBT();

// Attributes
public:
	CBTClient*		m_pClient;
	bool			m_bChoked;
	bool			m_bInterested;
public:
	bool			m_bAvailable;
	uint64_t			m_tRunThrottle;

// Operations
public:
	bool	OnBitfield(CBTPacket* pPacket);
	bool	OnHave(CBTPacket* pPacket);
	bool	OnChoked(CBTPacket* pPacket);
	bool	OnUnchoked(CBTPacket* pPacket);
	bool	OnPiece(CBTPacket* pPacket);
	bool	OnSourceResponse(CBTPacket* pPacket);
	void	SendFinishedBlock(uint32_t nBlock);
protected:
	bool	ShowInterest(Fragments::List* oPossible = nullptr);

// Overides
public:
	virtual bool	Initiate();
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetMeasuredSpeed();
	virtual std::wstring	GetStateText(bool bLong);
	virtual bool	OnRun();
	virtual bool	OnConnected();
	virtual bool	SubtractRequested(Fragments::List& ppFragments) const;
	virtual bool	UnrequestRange(uint64_t nOffset, uint64_t nLength, bool bSendCancel = true);
protected:
	virtual bool	SendFragmentRequests();
};
