#pragma once

class CDCClient;
class CDownloadTransfer;


class CDownloadTransferDC : public CDownloadTransfer
{
public:
	CDownloadTransferDC(CDownloadSource* pSource, CDCClient* pClient);
	virtual ~CDownloadTransferDC();

	CDCClient*	m_pClient;		// Download owner

	virtual void	AttachTo(CConnection* pConnection);
	virtual bool	Initiate();
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual uint32_t	GetMeasuredSpeed();
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnRun();
	virtual bool	OnRead();

	// Got $ADCSND command
	bool			OnDownload(const std::string& strType, const std::string& strFilename, uint64_t nOffset, uint64_t nLength, const std::string& strOptions);
	// Got $MaxedOut command with queue position
	bool			OnQueue(int32_t nQueue);
	// Got $MaxedOut command without queue position
	bool			OnBusy();
	// Got $Error command
	bool			OnError();
	// Check if transfer idle
	bool			IsIdle() const;

protected:
	uint64_t			m_nTigerLength;

	virtual bool	SubtractRequested(Fragments::List& ppFragments) const;
	bool			StartNextFragment();
	bool			ReadContent();
	bool			ReadTiger();
};
