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
	DWORD		m_tTorrentTracker;
	DWORD		m_tTorrentSources;
	DWORD		m_tTorrentSourcesDHT;
	QWORD		m_nTorrentUploaded;
	QWORD		m_nTorrentDownloaded;
	BOOL		m_bTorrentTrackerError;
	CString		m_sTorrentTrackerError;
	Hashes::BtGuid m_pPeerID;
	CString		m_sKey;
	bool		m_bTorrentEndgame;
protected:
	BOOL		m_bSeeding;
	DWORD		m_nTorrentBlock;
	DWORD		m_nTorrentSuccess;
	DWORD		m_nTorrentSize;
	CAutoVectorPtr< BYTE >		m_pTorrentBlock;
private:
	CListCompat< CUploadTransferBT* >	m_pTorrentUploads;
	DWORD						m_tTorrentChoke;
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
	virtual void	OnTrackerEvent(bool bSuccess, LPCTSTR pszReason, LPCTSTR pszTip, CBTTrackerRequest* pEvent);
	void			ChokeTorrent(DWORD tNow = 0);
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
	void			RunTorrent(DWORD tNow);
	void			SendCompleted();
	void			CloseTorrent();
	void			CloseTorrentUploads();
	BOOL 			CheckTorrentRatio() const;
	virtual BOOL	FindMoreSources();
	void			OnFinishedTorrentBlock(DWORD nBlock);
	virtual void	Serialize(CArchive& ar, int32_t nVersion);
private:
	DWORD			GetRetryTime() const;
	void			SendStarted(DWORD nNumWant);
	void			SendUpdate(DWORD nNumWant);
	void			SendStopped();
	TCHAR			GenerateCharacter() const;
};
