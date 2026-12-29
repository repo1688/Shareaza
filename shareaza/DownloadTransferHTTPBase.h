#pragma once

#include "DownloadTransfer.h"


class CDownloadTransferHTTPBase : public CDownloadTransfer
{
// Construction (non-template base for plain HTTP and HTTPS)
public:
	CDownloadTransferHTTPBase(CDownloadSource* pSource, BOOL bSSL);
	virtual ~CDownloadTransferHTTPBase();

// Attributes
protected:
	BOOL				m_bSSL;
	uint32_t			m_nRequests;
	uint64_t			m_tContent;
	BOOL			m_bBadResponse;
	BOOL			m_bBusyFault;
	BOOL			m_bRangeFault;
	BOOL			m_bKeepAlive;
	std::wstring			m_sTigerTree;		// X-TigerTree-Path
	BOOL			m_bTigerFetch;
	BOOL			m_bTigerIgnore;
	std::wstring			m_sMetadata;		// X-Metadata-Path
	BOOL			m_bMetaFetch;
	BOOL			m_bGotRange;
	BOOL			m_bGotRanges;
	BOOL			m_bQueueFlag;
	QWORD			m_nContentLength;
	std::wstring			m_sContentType;
	uint32_t			m_nRetryDelay;      // Delay for queuing
	uint32_t			m_nRetryAfter;      // Got "Retry-After: x" seconds
	BOOL			m_bRedirect;
	std::wstring			m_sRedirectionURL;
	BOOL			m_bGzip;			// Got "Content-Encoding: gzip" or x-gzip
	BOOL			m_bCompress;		// Got "Content-Encoding: compress" or x-compress
	BOOL			m_bDeflate;			// Got "Content-Encoding: deflate"
	BOOL			m_bChunked;			// Got "Transfer-Encoding: chunked"
	enum ChunkState
	{
		Header,							// Reading chunk header "Length<CR><LF>"
		Body,							// Reading chunk body
		BodyEnd,						// Waiting for chunk body ending "<CR><LF>"
		Footer							// Bypassing data after last chunk
	};
	ChunkState		m_ChunkState;
	QWORD			m_nChunkLength;

// Operations
public:
	virtual BOOL	Initiate();
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetAverageSpeed();
	virtual BOOL	SubtractRequested(Fragments::List& ppFragments) const;
	virtual BOOL	OnRun();

protected:
	void			GiveConnectionToNext();
	BOOL			StartNextFragment();
	BOOL			SendRequest();
	BOOL			ReadResponseLine();
	BOOL			ReadContent();
	BOOL			ReadTiger(bool bDropped = false);
	BOOL			ReadMetadata();
	BOOL			ReadFlush();

	virtual BOOL	OnConnected();
	virtual BOOL	OnRead();
	virtual void	OnDropped();
	virtual BOOL	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
	virtual BOOL	OnHeadersComplete();
};
