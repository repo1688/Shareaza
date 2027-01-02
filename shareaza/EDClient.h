#pragma once

#include "Transfer.h"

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
	sockaddr_in	m_pServer;

	std::wstring		m_sNick;
	uint32_t		m_nVersion;
	bool		m_bEmule;

	uint32_t		m_nEmVersion;
	uint32_t		m_nEmCompatible;
	uint32_t		m_nSoftwareVersion;

	// Client capabilities 1
	bool		m_bEmAICH;					// Not supported
	bool		m_bEmUnicode;
	bool		m_bEmUDPVersion;
	bool		m_bEmDeflate;
	bool		m_bEmSecureID;				// Not supported
	bool		m_bEmSources;
	bool		m_bEmRequest;
	bool		m_bEmComments;
	bool		m_bEmPeerCache;				// Not supported
	bool		m_bEmBrowse;				// Browse supported
	bool		m_bEmMultiPacket;			// Not supported

	// Client capabilities 2
	bool		m_bEmSupportsCaptcha;
	bool		m_bEmSupportsSourceEx2;		// Not supported
	bool		m_bEmRequiresCryptLayer;	// Not supported
	bool		m_bEmRequestsCryptLayer;	// Not supported
	bool		m_bEmSupportsCryptLayer;	// Not supported
	bool		m_bEmExtMultiPacket;		// Not supported
	bool		m_bEmLargeFile;				// Large file supported
	bool		m_nEmKadVersion;			// Not supported

	bool					m_bLogin;
	Hashes::Ed2kHash		m_oUpED2K;
	uint64_t					m_nUpSize;

	CDownloadTransferED2K*	m_pDownloadTransfer;
	CUploadTransferED2K*	m_pUploadTransfer;
	bool					m_bCallbackRequested;
	bool					m_bSeeking;

	bool		m_bCommentSent;

	uint32_t		m_nDirsWaiting;

	bool	ConnectTo(uint32_t nClientID, uint16_t nClientPort, in_addr* pServerAddress, uint16_t nServerPort, const Hashes::Guid& oGUID);
	bool	Equals(CEDClient* pClient);
	bool	Connect();
	void	Remove();
	void	Merge(CEDClient* pClient);
	void	CopyCapabilities(CEDClient* pClient);
	void	Send(CPacket* pPacket, bool bRelease = true);
	void	OnRunEx(uint64_t tNow);

	bool	AttachDownload(CDownloadTransferED2K* pDownload);
	void	OnDownloadClose();
	void	OnUploadClose();
	std::wstring	GetSourceURL();
	void	WritePartStatus(CEDPacket* pPacket, CDownload* pDownload);
	bool	SeekNewDownload(CDownloadSource* pExcept = nullptr);
	bool	SendCommentsPacket(int32_t nRating, const wchar_t* pszComments);

protected:
	virtual ~CEDClient();

	void	DetermineUserAgent();
	bool	OnLoggedIn();
	void	DetachDownload();
	void	DetachUpload();
	void	NotifyDropped();

	// Get download transfer source
	CDownloadSource* GetSource() const;

public:
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(const wchar_t* pszReason = nullptr);

protected:
	virtual bool	OnRun();
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnWrite();
	virtual bool	OnRead();

	bool	OnPacket(CEDPacket* pPacket);
	void	SendHello(uint8_t nType);
	bool	OnHello(CEDPacket* pPacket);
	void	SendEmuleInfo(uint8_t nType);
	bool	OnEmuleInfo(CEDPacket* pPacket);
	bool	OnFileRequest(CEDPacket* pPacket);
	bool	OnFileStatusRequest(CEDPacket* pPacket);
	bool	OnHashsetRequest(CEDPacket* pPacket);
	bool	OnQueueRequest(CEDPacket* pPacket);
	bool	OnSourceRequest(CEDPacket* pPacket);
	bool	OnSourceAnswer(CEDPacket* pPacket);
// Browse us
	bool	OnAskSharedDirs(CEDPacket* pPacket);
	bool	OnViewSharedDir(CEDPacket* pPacket);
// Browse remote host
	bool	OnAskSharedDirsAnswer(CEDPacket* pPacket);
	bool	OnViewSharedDirAnswer(CEDPacket* pPacket);
	bool	OnAskSharedDirsDenied(CEDPacket* pPacket);

public:
	bool	OnUdpReask(CEDPacket* pPacket);
	bool	OnUdpReaskAck(CEDPacket* pPacket);
	bool	OnUdpQueueFull(CEDPacket* pPacket);
	bool	OnUdpFileNotFound(CEDPacket* pPacket);

	inline bool IsOnline() const { return m_bConnected && m_bLogin; }

	uint32_t GetID() const;
};
