#pragma once

#include "DownloadWithSources.h"

class CConnection;
class CEDClient;
class CDownloadTransfer;

class CDownloadWithTransfers : public CDownloadWithSources
{
// Construction
protected:
	CDownloadWithTransfers();
	virtual ~CDownloadWithTransfers();
	
// Attributes
private:
	CDownloadTransfer*	m_pTransferFirst;
	CDownloadTransfer*	m_pTransferLast;
	int32_t					m_nTransferCount;
	uint64_t				m_tTransferStart;

// Operations
public:
	bool		HasActiveTransfers() const;
	uint32_t		GetTransferCount() const;
	uint32_t		GetTransferCount(int32_t nState, const IN_ADDR* pAddress = NULL, uint32_t nLimit = 0) const;
	QWORD		GetAmountDownloadedFrom(const IN_ADDR* pAddress) const;
	void		CloseTransfers();
	uint32_t		GetAverageSpeed() const;
	uint32_t		GetMeasuredSpeed() const;
	BOOL		OnAcceptPush(const Hashes::Guid& oClientID, CConnection* pConnection);
	BOOL		OnDonkeyCallback(const CEDClient* pClient, CDownloadSource* pExcept = NULL);
	BOOL		StartPreConnectTransfer(uint64_t tNow = 0);
	BOOL		StartNewTransfer(uint64_t tNow = 0);
	BOOL		CanStartTransfers(uint64_t tNow);
protected:
	BOOL		StartTransfersIfNeeded(uint64_t tNow = 0);
private:
	void		AddTransfer(CDownloadTransfer* pTransfer);
	void		RemoveTransfer(CDownloadTransfer* pTransfer);

// Inlines
public:
	inline bool ValidTransfer(const IN_ADDR* pAddress, const CDownloadTransfer* pTransfer) const;
	inline CDownloadTransfer* GetFirstTransfer() const { return m_pTransferFirst; }

	friend class CDownloadTransfer; // AddTransfer && RemoveTransfer
};
