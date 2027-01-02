#pragma once

class CDCClient;
class CLibraryFolder;
class CUploadTransfer;


class CUploadTransferDC : public CUploadTransfer
{
public:
	CUploadTransferDC(CDCClient* pClient);
	virtual ~CUploadTransferDC();

	CDCClient*		m_pClient;			// Upload owner

	virtual void	Close(const wchar_t* pszReason = nullptr);
	virtual uint32_t	GetMeasuredSpeed();
	virtual void	OnDropped();
	virtual bool	OnRun();
	virtual bool	OnWrite();

	// Got $ADCGET command
	bool			OnUpload(const std::string& strType, const std::string& strFilename, uint64_t nOffset, uint64_t nLength, const std::string& strOptions);

	// Check if transfer idle
	bool			IsIdle() const;

protected:
	uint64_t			m_tRankingCheck;	// The time the queue position was last checked
	bool			m_bGet;				// Client uses $Get
	CBuffer			m_pXML;				// Cached library file list

	// Check the client's Q rank. Start upload or send notification if required
	bool			CheckRanking();
	void			Cleanup(bool bDequeue = true);
	bool			RequestFileList(bool bFile, bool bZip, const std::string& strFilename, uint64_t nOffset, uint64_t nLength);
	bool			RequestTigerTree(CLibraryFile* pFile, uint64_t nOffset, uint64_t nLength);
	bool			RequestFile(CLibraryFile* pFile, uint64_t nOffset, uint64_t nLength);
	bool			SendFile();
};
