#pragma once

#include "Transfer.h"
#include "HostBrowser.h"

class CEDPacket;
class CDownload;
class CDownloadSource;
class CDownloadTransferED2K;
class CUploadTransferED2K;


class CEDClient : public CTransfer
{
public:
	CEDClient();

	CEDClient*	m_pEdPrev;
	CEDClient*	m_pEdNext;

	Hashes::Guid m_oGUID;
	uint32_t		m_nClientID;
	uint16_t		m_nUDP;
	SOCKADDR_IN	m_pServer;

	std::wstring		m_sNick;
	uint32_t		m_nVersion;
	BOOL		m_bEmule;

	uint32_t		m_nEmVersion;
	uint32_t		m_nEmCompatible;
	uint32_t		m_nSoftwareVersion;

	// Client capabilities 1
	BOOL		m_bEmAICH;					// Not supported
	BOOL		m_bEmUnicode;
	BOOL		m_bEmUDPVersion;
	BOOL		m_bEmDeflate;
	BOOL		m_bEmSecureID;				// Not supported
	BOOL		m_bEmSources;
	BOOL		m_bEmRequest;
	BOOL		m_bEmComments;
	BOOL		m_bEmPeerCache;				// Not supported
	BOOL		m_bEmBrowse;				// Browse supported
	BOOL		m_bEmMultiPacket;			// Not supported

	// Client capabilities 2
	BOOL		m_bEmSupportsCaptcha;
	BOOL		m_bEmSupportsSourceEx2;		// Not supported
	BOOL		m_bEmRequiresCryptLayer;	// Not supported
	BOOL		m_bEmRequestsCryptLayer;	// Not supported
	BOOL		m_bEmSupportsCryptLayer;	// Not supported
	BOOL		m_bEmExtMultiPacket;		// Not supported
	BOOL		m_bEmLargeFile;				// Large file supported
	BOOL		m_nEmKadVersion;			// Not supported

	BOOL					m_bLogin;
	Hashes::Ed2kHash		m_oUpED2K;
	QWORD					m_nUpSize;

	CDownloadTransferED2K*	m_pDownloadTransfer;
	CUploadTransferED2K*	m_pUploadTransfer;
	bool					m_bCallbackRequested;
	BOOL					m_bSeeking;
	uint32_t					m_nRunExCookie;

	BOOL		m_bCommentSent;

	uint32_t		m_nDirsWaiting;

	BOOL	ConnectTo(uint32_t nClientID, uint16_t nClientPort, IN_ADDR* pServerAddress, uint16_t nServerPort, const Hashes::Guid& oGUID);
	BOOL	Equals(CEDClient* pClient);
	BOOL	Connect();
	void	Remove();
	void	Merge(CEDClient* pClient);
	void	CopyCapabilities(CEDClient* pClient);
	void	Send(CPacket* pPacket, BOOL bRelease = TRUE);
	void	OnRunEx(uint32_t tNow);

	BOOL	AttachDownload(CDownloadTransferED2K* pDownload);
	void	OnDownloadClose();
	void	OnUploadClose();
	std::wstring	GetSourceURL();
	void	WritePartStatus(CEDPacket* pPacket, CDownload* pDownload);
	BOOL	SeekNewDownload(CDownloadSource* pExcept = NULL);
	BOOL	SendCommentsPacket(int32_t nRating, const wchar_t* pszComments);

protected:
	virtual ~CEDClient();

	void	DetermineUserAgent();
	BOOL	OnLoggedIn();
	void	DetachDownload();
	void	DetachUpload();
	void	NotifyDropped();
	CHostBrowser*	GetBrowser() const;

	// Get download transfer source
	CDownloadSource* GetSource() const;

public:
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(UINT nError = 0);

protected:
	virtual BOOL	OnRun();
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnWrite();
	virtual BOOL	OnRead();

	BOOL	OnPacket(CEDPacket* pPacket);
	void	SendHello(uint8_t nType);
	BOOL	OnHello(CEDPacket* pPacket);
	void	SendEmuleInfo(uint8_t nType);
	BOOL	OnEmuleInfo(CEDPacket* pPacket);
	BOOL	OnFileRequest(CEDPacket* pPacket);
	BOOL	OnFileStatusRequest(CEDPacket* pPacket);
	BOOL	OnHashsetRequest(CEDPacket* pPacket);
	BOOL	OnQueueRequest(CEDPacket* pPacket);
	BOOL	OnSourceRequest(CEDPacket* pPacket);
	BOOL	OnSourceAnswer(CEDPacket* pPacket);
// Browse us
	BOOL	OnAskSharedDirs(CEDPacket* pPacket);
	BOOL	OnViewSharedDir(CEDPacket* pPacket);
// Browse remote host
	BOOL	OnAskSharedDirsAnswer(CEDPacket* pPacket);
	BOOL	OnViewSharedDirAnswer(CEDPacket* pPacket);
	BOOL	OnAskSharedDirsDenied(CEDPacket* pPacket);

public:
	BOOL	OnUdpReask(CEDPacket* pPacket);
	BOOL	OnUdpReaskAck(CEDPacket* pPacket);
	BOOL	OnUdpQueueFull(CEDPacket* pPacket);
	BOOL	OnUdpFileNotFound(CEDPacket* pPacket);

	inline BOOL IsOnline() const { return m_bConnected && m_bLogin; }

	uint32_t GetID() const;
};
