#pragma once

#include "DownloadWithFile.h"
#include "BTInfo.h"
#include "BTTrackerRequest.h"

class CDownloadTransferBT;
class CUploadTransferBT;
class CBTClient;
class CBTPacket;


class CDownloadWithTorrent : public CDownloadWithFile, public CTrackerEvent
{
// Construction
protected:
	CDownloadWithTorrent();
	virtual ~CDownloadWithTorrent();

// Attributes
public:
	CBTInfo		m_pTorrent;
	BOOL		m_bTorrentRequested;
	BOOL		m_bTorrentStarted;
	uint32_t		m_tTorrentTracker;
	uint32_t		m_tTorrentSources;
	uint32_t		m_tTorrentSourcesDHT;
	QWORD		m_nTorrentUploaded;
	QWORD		m_nTorrentDownloaded;
	BOOL		m_bTorrentTrackerError;
	std::wstring		m_sTorrentTrackerError;
	Hashes::BtGuid m_pPeerID;
	std::wstring		m_sKey;
	bool		m_bTorrentEndgame;
protected:
	BOOL		m_bSeeding;
	uint32_t		m_nTorrentBlock;
	uint32_t		m_nTorrentSuccess;
	uint32_t		m_nTorrentSize;
	CAutoVectorPtr< uint8_t >		m_pTorrentBlock;
private:
	CListCompat< CUploadTransferBT* >	m_pTorrentUploads;
	uint32_t						m_tTorrentChoke;
	bool						m_bZerosBlocksChecked;

// Operations
public:
	void			AddUpload(CUploadTransferBT* pUpload);
	void			RemoveUpload(CUploadTransferBT* pUpload);
	bool			IsSeeding() const;
	bool			IsTorrent() const;
	bool			IsSingleFileTorrent() const;
	float			GetRatio() const;
	BOOL			UploadExists(in_addr* pIP) const;
	BOOL			UploadExists(in6_addr* pIPv6) const;
	BOOL			UploadExists(const Hashes::BtGuid& oGUID) const;
	virtual void	OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip, CBTTrackerRequest* pEvent);
	void			ChokeTorrent(uint32_t tNow = 0);
	CDownloadTransferBT*	CreateTorrentTransfer(CBTClient* pClient);
	CBTPacket*		CreateBitfieldPacket();
	// Apply new .torrent file to download or update from existing one
	BOOL			SetTorrent(const CBTInfo* pTorrent = NULL);
	// Generate Peer ID

	void			FindZerosRangesTorrent();

	BOOL			GenerateTorrentDownloadID();
	virtual BOOL	SubmitData(QWORD nOffset, LPBYTE pData, QWORD nLength);

	inline BOOL IsTorrentSet() const{
		return m_pTorrentBlock != NULL && m_nTorrentBlock > 0;
	}

protected:
	void			RunTorrent(uint32_t tNow);
	void			SendCompleted();
	void			CloseTorrent();
	void			CloseTorrentUploads();
	BOOL 			CheckTorrentRatio() const;
	virtual BOOL	FindMoreSources();
	void			OnFinishedTorrentBlock(uint32_t nBlock);
public:
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
private:
	uint32_t			GetRetryTime() const;
	void			SendStarted(uint32_t nNumWant);
	void			SendUpdate(uint32_t nNumWant);
	void			SendStopped();
	wchar_t			GenerateCharacter() const;
};
