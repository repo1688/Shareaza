#pragma once

#include "Transfer.h"
#include "FileFragments.hpp"

class CDownload;
class CDownloadSource;


typedef std::pair< QWORD, QWORD >	blockPair;

class CDownloadTransfer abstract : public CTransfer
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

	QWORD				m_nDownloaded;

	bool				m_bWantBackwards;
	bool				m_bRecvBackwards;	// Got "Content-Encoding: backwards"
protected:
	CDownload*					m_pDownload;
	CDownloadSource*			m_pSource;
	CTimeAverage< uint32_t, 2000 >	m_AverageSpeed;
	std::vector< bool >			m_pAvailable;

	uint32_t				m_tSourceRequest;		// When source request was last sent (ms)
	Fragments::Queue	m_oRequested;			// List of requested fragments (eDonkey2K and BitTorrent)

// Operations
public:
	void				SetState(int32_t nState);
	CDownload*			GetDownload() const;	// Get owner download
	CDownloadSource*	GetSource() const;		// Get associated source

protected:
	bool				ChunkifyRequest(QWORD* pnOffset, QWORD* pnLength, uint32_t nChunk, BOOL bVerifyLock) const;
	bool				SelectFragment(const Fragments::List& oPossible, QWORD& nOffset, QWORD& nLength, bool bEndGame = false) const;
private:
	blockPair			SelectBlock(const Fragments::List& oPossible, const std::vector< bool >& pAvailable, bool bEndGame) const;
	void				CheckPart(QWORD* nPart, QWORD nPartBlock, QWORD* nRange, QWORD& nRangeBlock, QWORD* nBestRange) const;
	void				CheckRange(QWORD* nRange, QWORD* nBestRange) const;

// Overides
public:
	virtual BOOL	Initiate() = 0;
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetAverageSpeed();
	virtual uint32_t	GetMeasuredSpeed();
	virtual BOOL	SubtractRequested(Fragments::List& ppFragments) const = 0;
	virtual bool	UnrequestRange(QWORD /*nOffset*/, QWORD /*nLength*/, bool /* bSendCancel */ = true);
	virtual std::wstring	GetStateText(BOOL bLong);
	virtual BOOL	OnRun();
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
