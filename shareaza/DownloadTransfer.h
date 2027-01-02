#pragma once

#include "Transfer.h"
#include "FileFragments.hpp"

class CDownload;
class CDownloadSource;


typedef std::pair< uint64_t, uint64_t >	blockPair;

class CDownloadTransfer : public CTransfer
{
// Construction
public:
	CDownloadTransfer(CDownloadSource* pSource, PROTOCOLID nProtocol);
	virtual ~CDownloadTransfer();

// Attributes
public:
	CDownloadTransfer*	m_pDlPrev;
	CDownloadTransfer*	m_pDlNext;

	uint32_t				m_nQueuePos;
	uint32_t				m_nQueueLen;
	std::wstring				m_sQueueName;

	uint64_t				m_nDownloaded;

	bool				m_bWantBackwards;
	bool				m_bRecvBackwards;	// Got "Content-Encoding: backwards"
protected:
	CDownload*					m_pDownload;
	CDownloadSource*			m_pSource;
	CSpeedAverage	m_AverageSpeed;
	std::vector< bool >			m_pAvailable;

	uint64_t				m_tSourceRequest;		// When source request was last sent (ms)
	Fragments::Queue	m_oRequested;			// List of requested fragments (eDonkey2K and BitTorrent)

// Operations
public:
	void				SetState(int32_t nState);
	CDownload*			GetDownload() const;	// Get owner download
	CDownloadSource*	GetSource() const;		// Get associated source

protected:
	bool				ChunkifyRequest(uint64_t* pnOffset, uint64_t* pnLength, uint32_t nChunk, bool bVerifyLock) const;
	bool				SelectFragment(const Fragments::List& oPossible, uint64_t& nOffset, uint64_t& nLength, bool bEndGame = false) const;
private:
	blockPair			SelectBlock(const Fragments::List& oPossible, const std::vector< bool >& pAvailable, bool bEndGame) const;
	void				CheckPart(uint64_t* nPart, uint64_t nPartBlock, uint64_t* nRange, uint64_t& nRangeBlock, uint64_t* nBestRange) const;
	void				CheckRange(uint64_t* nRange, uint64_t* nBestRange) const;

// Overides
public:
	virtual bool	Initiate() = 0;
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetAverageSpeed();
	virtual uint32_t	GetMeasuredSpeed();
	virtual bool	SubtractRequested(Fragments::List& ppFragments) const = 0;
	virtual bool	UnrequestRange(uint64_t /*nOffset*/, uint64_t /*nLength*/, bool /* bSendCancel */ = true);
	virtual std::wstring	GetStateText(bool bLong);
	virtual bool	OnRun();
protected:
	virtual bool	SendFragmentRequests() {return false;}/* = 0*/;
};

enum
{
	dtsNull, dtsKeepSource, dtsConnecting, dtsRequesting, dtsHeaders, dtsDownloading,
	dtsFlushing, dtsTiger, dtsHashset, dtsMetadata, dtsBusy, dtsEnqueue, dtsQueued,
	dtsTorrent,

	dtsCountAll = -1,
	dtsCountNotQueued = -2,
	dtsCountNotConnecting = -3,
	dtsCountTorrentAndActive = -4
};
