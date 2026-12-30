#pragma once

#include "UploadTransfer.h"

class CLibraryFile;
class CDownload;
class CTigerTree;
class CXMLElement;
class CED2K;


class CUploadTransferHTTP : public CUploadTransfer
{
public:
	CUploadTransferHTTP();
	virtual ~CUploadTransferHTTP();

	inline BOOL		IsBackwards() const { return m_bBackwards; }

	virtual void	AttachTo(CConnection* pConnection);

protected:
	std::wstring		m_sRequest;
	BOOL		m_bHead;
	BOOL		m_bConnectHdr;
	BOOL		m_bKeepAlive;
	// "Accept" header:
	// 0 - unknown;
	// 1 - Gnutella 1 (application/x-gnutella-packets);
	// 2 - Gnutella 2 (application/x-gnutella2 or application/x-shareaza).
	int32_t			m_nAccept;
	BOOL		m_bDeflate;
	BOOL		m_bBackwards;
	BOOL		m_bRange;
	BOOL		m_bQueueMe;
	BOOL		m_bNotShareaza;
	// Gnutella functionality:
	// 0 - Pure HTTP
	// 1 - Pure G1
	// 2 - Pure G2
	// 3 - Mixed G1/G2
	int32_t			m_nGnutella;
	int32_t			m_nReaskMultiplier; //Last re-ask time multiplier used
	BOOL		m_bTigerTree;		// Is TigerTree hashset present?
	BOOL		m_bHashset;			// Is eDonkey2000 hashset present?
	BOOL		m_bMetadata;
	std::wstring		m_sLocations;
	std::wstring		m_sRanges;

	BOOL	ReadRequest();
	BOOL	RequestSharedFile(CLibraryFile* pFile, std::unique_lock< std::recursive_timed_mutex >& oLibraryLock);
	BOOL	RequestPartialFile(CDownload* pFile);
	BOOL	RequestTigerTreeRaw(const CTigerTree* pTigerTree, BOOL bDelete);
	BOOL	RequestTigerTreeDIME(const CTigerTree* pTigerTree, int32_t nDepth, const CED2K* pHashset, BOOL bDelete);
	BOOL	RequestMetadata(CXMLElement* pMetadata);
	BOOL	RequestHostBrowse();

	BOOL	IsNetworkDisabled();
	BOOL	QueueRequest();
	BOOL	OpenFileSendHeaders();
	void	SendDefaultHeaders();
	void	SendFileHeaders();
	void	OnCompleted();
	void	SendResponse(HttpPage nPage, BOOL bFileHeaders = FALSE);

	virtual BOOL	OnRun();
	virtual void	OnDropped();
	virtual BOOL	OnRead();
	virtual BOOL	OnWrite();
	virtual BOOL	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
	virtual BOOL	OnHeadersComplete();
};
