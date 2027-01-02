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

	inline bool		IsBackwards() const { return m_bBackwards; }

	virtual void	AttachTo(CConnection* pConnection);

protected:
	std::wstring		m_sRequest;
	bool		m_bHead;
	bool		m_bConnectHdr;
	bool		m_bKeepAlive;
	// "Accept" header:
	// 0 - unknown;
	// 1 - Gnutella 1 (application/x-gnutella-packets);
	// 2 - Gnutella 2 (application/x-gnutella2 or application/x-shareaza).
	int32_t			m_nAccept;
	bool		m_bDeflate;
	bool		m_bBackwards;
	bool		m_bRange;
	bool		m_bQueueMe;
	bool		m_bNotShareaza;
	// Gnutella functionality:
	// 0 - Pure HTTP
	// 1 - Pure G1
	// 2 - Pure G2
	// 3 - Mixed G1/G2
	int32_t			m_nGnutella;
	int32_t			m_nReaskMultiplier; //Last re-ask time multiplier used
	bool		m_bTigerTree;		// Is TigerTree hashset present?
	bool		m_bHashset;			// Is eDonkey2000 hashset present?
	bool		m_bMetadata;
	std::wstring		m_sLocations;
	std::wstring		m_sRanges;

	bool	ReadRequest();
	bool	RequestSharedFile(CLibraryFile* pFile, std::unique_lock< std::recursive_timed_mutex >& oLibraryLock);
	bool	RequestPartialFile(CDownload* pFile);
	bool	RequestTigerTreeRaw(const CTigerTree* pTigerTree, bool bDelete);
	bool	RequestTigerTreeDIME(const CTigerTree* pTigerTree, int32_t nDepth, const CED2K* pHashset, bool bDelete);
	bool	RequestMetadata(CXMLElement* pMetadata);
	bool	RequestHostBrowse();

	bool	IsNetworkDisabled();
	bool	QueueRequest();
	bool	OpenFileSendHeaders();
	void	SendDefaultHeaders();
	void	SendFileHeaders();
	void	OnCompleted();
	void	SendResponse(HttpPage nPage, bool bFileHeaders = false);

	virtual bool	OnRun();
	virtual void	OnDropped();
	virtual bool	OnRead();
	virtual bool	OnWrite();
	virtual bool	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
	virtual bool	OnHeadersComplete();
};
