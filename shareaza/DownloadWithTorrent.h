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
	bool		m_bTorrentRequested;
	bool		m_bTorrentStarted;
	uint64_t		m_tTorrentTracker;
	uint64_t		m_tTorrentSources;
	uint64_t		m_tTorrentSourcesDHT;
	uint64_t		m_nTorrentUploaded;
	uint64_t		m_nTorrentDownloaded;
	bool		m_bTorrentTrackerError;
	std::wstring		m_sTorrentTrackerError;
	Hashes::BtGuid m_pPeerID;
	std::wstring		m_sKey;
	bool		m_bTorrentEndgame;
protected:
	bool		m_bSeeding;
	uint32_t		m_nTorrentBlock;
	uint32_t		m_nTorrentSuccess;
	uint32_t		m_nTorrentSize;
	uint8_t*						m_pTorrentBlock;
private:
	std::list< CUploadTransferBT* >	m_pTorrentUploads;
	uint64_t						m_tTorrentChoke;
	bool						m_bZerosBlocksChecked;

// Operations
public:
	void			AddUpload(CUploadTransferBT* pUpload);
	void			RemoveUpload(CUploadTransferBT* pUpload);
	bool			IsSeeding() const;
	bool			IsTorrent() const;
	bool			IsSingleFileTorrent() const;
	bool			UploadExists(in_addr* pIP) const;
	bool			UploadExists(in6_addr* pIPv6) const;
	bool			UploadExists(const Hashes::BtGuid& oGUID) const;
	virtual void	OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip, CBTTrackerRequest* pEvent);
	void			ChokeTorrent(uint64_t tNow = 0);
	CDownloadTransferBT*	CreateTorrentTransfer(CBTClient* pClient);
	CBTPacket*		CreateBitfieldPacket();
	// Apply new .torrent file to download or update from existing one
	bool			SetTorrent(const CBTInfo* pTorrent = nullptr);
	// Generate Peer ID

	void			FindZerosRangesTorrent();

	bool			GenerateTorrentDownloadID();
	virtual bool	SubmitData(uint64_t nOffset, uint8_t* pData, uint64_t nLength);

	inline bool IsTorrentSet() const{
		return m_pTorrentBlock != nullptr && m_nTorrentBlock > 0;
	}

protected:
	void			RunTorrent(uint64_t tNow);
	void			SendCompleted();
	void			CloseTorrent();
	void			CloseTorrentUploads();
	bool 			CheckTorrentRatio() const;
	virtual bool	FindMoreSources();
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
