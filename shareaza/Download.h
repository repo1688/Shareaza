#pragma once

#define DOWNLOAD_SER_VERSION	46
// History:
// 45 - Removed CMatchFile preview list from CDownloadWithExtras
// 46 - added m_sTargetFolder to CDownload (per-download completed folder override)
// 33 - added m_sSearchKeyword to CDownloadBase (CyberBob)
// 34 - added m_bSeeding and m_sServingFileName to CDownloadWithTorrent (Rolandas)
// 35 - added m_sCountry to CDownloadSource (dcat)
// 36 - nothing (Rolandas)
// 37 - added m_oBTH to CDownloadBase, m_bBTH and m_bMD5 to CDownloadSource (Ryo-oh-ki)
// 38 - added m_sCountryName to CDownloadSource (dcat)
// 39 - added m_bClientExtended to CDownloadSource (Ryo-oh-ki)
// 40 - added virtual fragmented file (Ryo-oh-ki)
// 41 - added m_sName to CFragmentedFile (Ryo-oh-ki)
// 42 - added m_bMetaIgnore to CDownloadSource (Ryo-oh-ki)
// 43 - added m_pAddressIPv6 and m_pIPv6ServerAddress to CDownloadSource (ivan386)
// 44 - added m_tAdded to CDownload (ansani)

#include "DownloadWithExtras.h"


class CDownload : public CDownloadWithExtras
{
// Construction
public:
	CDownload();
	virtual ~CDownload();

// Attributes
public:
	DWORD		m_nSerID;
	BOOL		m_bExpanded;
	BOOL		m_bSelected;
	DWORD		m_tCompleted;
	DWORD		m_tAdded;		// The time this download was added to the client queue
	CString		m_sTargetFolder;	// Optional override for folder of completed file(s), empty = default
	int32_t			m_nRunCookie;
	int32_t			m_nGroupCookie;
	QWORD		m_nStartFrom;

private:
	BOOL		m_bTempPaused;
	BOOL		m_bPaused;
	BOOL		m_bBoosted;
	BOOL		m_bShared;
	bool		m_bComplete;
	DWORD		m_tSaved;
	DWORD		m_tBegan;		// The time when this download began trying to download (Started
								// searching, etc). 0 means has not tried this session.
	DWORD		m_tStartFromSet;
	QWORD		m_nCompletedAtBegan;
	bool		m_bDownloading;	// This is used to store if a download is downloading. (Performance tweak)
								// You should count the transfers if you need a 100% current answer.
	CDownloadTask	m_pTask;
	bool		m_bStableName;	// Download has a stable name

// Operations
public:
	bool		HasStableName() const;		// Download has a stable name
	void		SetStableName(bool bStable = true);

	void		Pause(BOOL bRealPause = TRUE);
	void		Resume();
	void		Remove();
	void		Boost();
	void		Share(BOOL bShared);
	bool		IsStarted() const;		// Has the download actually downloaded anything?
	bool		IsDownloading() const;	// Is the download receiving data?
	bool		IsBoosted() const;
	bool		IsShared() const;
	CString		GetDownloadStatus() const;
	CString		GetDateAdded() const;
	DWORD		GetDateAddedInSeconds() const;
	int32_t			GetClientStatus() const;
	CString		GetDownloadSources() const;
	BOOL		Load(LPCTSTR pszPath);
	BOOL		Save(BOOL bFlush = FALSE);
	void		OnRun();
	void		ForceComplete();
	BOOL		Launch(int32_t nIndex, CRazaSingleLock* pLock, BOOL bForceOriginal);
	BOOL		Enqueue(int32_t nIndex, CRazaSingleLock* pLock);
	BOOL		OpenDownload();
	BOOL		SeedTorrent();
	BOOL		PrepareFile();
	QWORD		GetRealSpeed();
	QWORD		GetNonRandomEnd(bool bForce = FALSE);
	void		SetStartFrom(QWORD nStartFrom = 0);
	void		Allocate();
	void		Copy();
	void		MergeFile(CListCompat< CString >* pFiles, BOOL bValidation = TRUE, const Fragments::List* pGaps = NULL);

private:
	void		StartTrying();
	void		StopTrying();
	DWORD		GetStartTimer() const;
	void		OnDownloaded();
	void		SerializeOld(CArchive& ar, int32_t nVersion /* DOWNLOAD_SER_VERSION */);

	// Cancel currently running task
	void		AbortTask();

// Overrides
public:
	// Set download new size
	virtual bool	Resize(QWORD nNewSize);

	// Return currently running task
	virtual dtask	GetTaskType() const;

	// Statistics
	virtual float	GetProgress() const;

	// Check if a task is already running
	virtual bool	IsTasking() const;

	// Check if a task is already running and its a moving task
	virtual bool	IsMoving() const;

	virtual bool	IsCompleted() const;

	virtual bool	IsPaused(bool bRealState = false) const;

	// Is the download currently trying to download?
	virtual bool	IsTrying() const;

	// File was moved to the Library
	virtual void	OnMoved();

	// File was hashed and verified in the Library
	virtual BOOL	OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);

	virtual void	Serialize(CArchive& ar, int32_t nVersion /* DOWNLOAD_SER_VERSION */);

	friend class CDownloadTransfer;		// GetVerifyLength
	friend class CDownloadWithTorrent;	// m_bComplete
	friend class CDownloads;			// m_bComplete for Load()
};
