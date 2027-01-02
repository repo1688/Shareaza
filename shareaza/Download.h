#pragma once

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
	uint32_t		m_nSerID;
	bool		m_bExpanded;
	bool		m_bSelected;
	uint64_t		m_tCompleted;
	uint64_t		m_tAdded;		// The time this download was added to the client queue
	std::wstring		m_sTargetFolder;	// Optional override for folder of completed file(s), empty = default
	int32_t			m_nRunCookie;
	int32_t			m_nGroupCookie;
	uint64_t		m_nStartFrom;

private:
	bool		m_bTempPaused;
	bool		m_bPaused;
	bool		m_bBoosted;
	bool		m_bShared;
	bool		m_bComplete;
	uint64_t		m_tSaved;
	uint64_t		m_tBegan;		// The time when this download began trying to download (Started
								// searching, etc). 0 means has not tried this session.
	uint64_t		m_tStartFromSet;
	uint64_t		m_nCompletedAtBegan;
	bool		m_bDownloading;	// This is used to store if a download is downloading. (Performance tweak)
								// You should count the transfers if you need a 100% current answer.
	CDownloadTask	m_pTask;
	bool		m_bStableName;	// Download has a stable name

// Operations
public:
	bool		HasStableName() const;		// Download has a stable name
	void		SetStableName(bool bStable = true);

	void		Pause(bool bRealPause = true);
	void		Resume();
	void		Remove();
	void		Boost();
	bool		IsStarted() const;		// Has the download actually downloaded anything?
	bool		IsDownloading() const;	// Is the download receiving data?
	bool		IsBoosted() const;
	bool		IsShared() const;
	std::wstring		GetDownloadStatus() const;
	std::wstring		GetDownloadSources() const;
	bool		Load(const wchar_t* pszPath);
	bool		Save(bool bFlush = false);
	void		OnRun();
	bool		Enqueue(int32_t nIndex, std::unique_lock< std::recursive_timed_mutex >* pLock);
	bool		OpenDownload();
	bool		PrepareFile();
	uint64_t		GetRealSpeed();
	uint64_t		GetNonRandomEnd(bool bForce = false);
	void		SetStartFrom(uint64_t nStartFrom = 0);
	void		Allocate();
	void		Copy();
	void		MergeFile(std::list< std::wstring >* pFiles, bool bValidation = true, const Fragments::List* pGaps = nullptr);

private:
	void		StartTrying();
	void		StopTrying();
	uint64_t		GetStartTimer() const;
	void		OnDownloaded();

	// Cancel currently running task
	void		AbortTask();

// Overrides
public:
	// Set download new size
	virtual bool	Resize(uint64_t nNewSize);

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
	virtual bool	OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);

	void		ToXML(tinyxml2::XMLElement* pNode);
	bool		FromXML(const tinyxml2::XMLElement* pNode);
	int32_t			LoadFile(const wchar_t* pszPath);

	friend class CDownloadTransfer;		// GetVerifyLength
	friend class CDownloadWithTorrent;	// m_bComplete
	friend class CDownloads;			// m_bComplete for Load()
};
