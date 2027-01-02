#pragma once

#include "DownloadTransfer.h"


class CDownloadTransferHTTPBase : public CDownloadTransfer
{
// Construction (non-template base for plain HTTP and HTTPS)
public:
	CDownloadTransferHTTPBase(CDownloadSource* pSource, bool bSSL);
	virtual ~CDownloadTransferHTTPBase();

// Attributes
protected:
	bool				m_bSSL;
	uint32_t			m_nRequests;
	uint64_t			m_tContent;
	bool			m_bBadResponse;
	bool			m_bBusyFault;
	bool			m_bRangeFault;
	bool			m_bKeepAlive;
	std::wstring			m_sTigerTree;		// X-TigerTree-Path
	bool			m_bTigerFetch;
	bool			m_bTigerIgnore;
	std::wstring			m_sMetadata;		// X-Metadata-Path
	bool			m_bMetaFetch;
	bool			m_bGotRange;
	bool			m_bGotRanges;
	bool			m_bQueueFlag;
	uint64_t			m_nContentLength;
	std::wstring			m_sContentType;
	uint32_t			m_nRetryDelay;      // Delay for queuing
	uint32_t			m_nRetryAfter;      // Got "Retry-After: x" seconds
	bool			m_bRedirect;
	std::wstring			m_sRedirectionURL;
	bool			m_bGzip;			// Got "Content-Encoding: gzip" or x-gzip
	bool			m_bCompress;		// Got "Content-Encoding: compress" or x-compress
	bool			m_bDeflate;			// Got "Content-Encoding: deflate"
	bool			m_bChunked;			// Got "Transfer-Encoding: chunked"
	enum ChunkState
	{
		Header,							// Reading chunk header "Length<CR><LF>"
		Body,							// Reading chunk body
		BodyEnd,						// Waiting for chunk body ending "<CR><LF>"
		Footer							// Bypassing data after last chunk
	};
	ChunkState		m_ChunkState;
	uint64_t			m_nChunkLength;

// Operations
public:
	virtual bool	Initiate();
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(TRISTATE bKeepSource, uint32_t nRetryAfter = 0);
	virtual void	Boost();
	virtual uint32_t	GetAverageSpeed();
	virtual bool	SubtractRequested(Fragments::List& ppFragments) const;
	virtual bool	OnRun();

protected:
	void			GiveConnectionToNext();
	bool			StartNextFragment();
	bool			SendRequest();
	bool			ReadResponseLine();
	bool			ReadContent();
	bool			ReadTiger(bool bDropped = false);
	bool			ReadMetadata();
	bool			ReadFlush();

	virtual bool	OnConnected();
	virtual bool	OnRead();
	virtual void	OnDropped();
	virtual bool	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
	virtual bool	OnHeadersComplete();
};
