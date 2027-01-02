#pragma once

#include "Transfer.h"

class CDCNeighbour;
class CDownloadTransferDC;
class CUploadTransferDC;

// Class for DC++ remote client connection.
// This class uses fictive CUploadTransferDC and CDownloadTransferDC classes 
// to mimic download and upload connections like CEDClient.

class CDCClient : public CTransfer
{
public:
	CDCClient(const in_addr* pHubAddress = nullptr, uint16_t nHubPort = 0, const wchar_t* szNick = nullptr, const wchar_t* szRemoteNick = nullptr);
	virtual ~CDCClient();

	Hashes::Guid	m_oGUID;				// GUID to identify callback connections

	virtual bool	ConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(const wchar_t* pszReason = nullptr);
	virtual bool	OnRun();

	// Detect remote user agent
	std::wstring			GetUserAgent();
	// Re-connect
	bool			Connect();
	// Attach download transfer
	void			AttachDownload(CDownloadTransferDC* pTransfer);
	// When download transfer closed
	void			OnDownloadClose();
	// When upload transfer closed
	void			OnUploadClose();
	// Second part of handshaking - Send [$MyNick, $Lock,] $Supports, $Direction and $Key commands
	bool			Handshake();
	// Send command
	bool			SendCommand(const std::wstring& strSend);
	// Merge all useful data from old to current client and then destroy it
	void			Merge(CDCClient* pClient);
	// Destroy this object
	void			Remove();
	// Check if client on-line
	bool			IsOnline() const;
	// Check if client busy downloading something (not in command mode)
	bool			IsDownloading() const;
	// Check if client busy uploading something (not in command mode)
	bool			IsUploading() const;
	// Check if client does nothing (no upload, no download)
	bool			IsIdle() const;
	// Accept push connection
	bool			OnPush();

protected:
	std::wstring			m_sNick;				// User nick
	CDownloadTransferDC*	m_pDownloadTransfer;	// Download stream
	CUploadTransferDC*		m_pUploadTransfer;		// Upload stream
	std::string		m_strKey;				// Key calculated for remote client lock
	bool			m_bExtended;			// Using extended protocol
	std::list< std::wstring >		m_oFeatures;			// Remote client supported features
	TRISTATE		m_bDirection;			// Got $Direction command: TRI_TRUE - remote client want download, TRI_FALSE - upload.
	bool			m_bNumberSent;			// My $Direction number sent
	int32_t				m_nNumber;				// My $Direction number (0...0x7fff)
	int32_t				m_nRemoteNumber;		// Remote client $Direction number (0...0x7fff), -1 - unknown.
	bool			m_bLogin;				// Got $Lock command
	bool			m_bKey;					// Got $Key command

	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnRead();
	virtual bool	OnWrite();

	// Read single command from input buffer
	bool			ReadCommand(std::string& strLine);
	// Got DC++ command
	bool			OnCommand(const std::string& strCommand, const std::string& strParams);
	// Got $MyNick command
	bool			OnMyNick(const std::string& strParams);
	// Got $Lock command
	bool			OnLock(const std::string& strParams);
	// Got $Supports command
	bool			OnSupports(const std::string& strParams);
	// Got $Key command
	bool			OnKey(const std::string& strParams);
	// Got $Direction command
	bool			OnDirection(const std::string& strParams);
	// Got $ADCGET command
	bool			OnADCGet(const std::string& strParams);
	// Got $ADCSND command
	bool			OnADCSnd(const std::string& strParams);
	// Got $Get command
	bool			OnGet(const std::string& strParams);
	// Got $Send command
	bool			OnSend(const std::string& strParams);
	// Got $MaxedOut command
	bool			OnMaxedOut(const std::string& strParams);
	// Got $Error command
	bool			OnError(const std::string& strParams);
	// Generating challenge for this client
	std::string		GenerateLock() const;
	// Generating direction number
	int32_t				GenerateNumber() const;
	// First part of handshaking - Send $MyNick, $Lock
	bool			Greetings();
	// Can Shareaza start download?
	bool			CanDownload() const;
	// Can Shareaza start upload?
	bool			CanUpload() const;
	// Close download
	void			DetachDownload();
	// Close upload
	void			DetachUpload();
	// Start download
	bool			StartDownload();
};
