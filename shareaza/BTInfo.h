#pragma once

#include "Buffer.h"
#include "ShareazaFile.h"

class CBuffer;
class CBENode;


class CBTInfo : public CShareazaFile
{
// Construction
public:
	CBTInfo();
	CBTInfo(const CBTInfo& oSource);
	CBTInfo& operator=(const CBTInfo& oSource);
	virtual ~CBTInfo();

	// Tracker status/types
	enum
	{
		tNull,			// No tracker
		tSingle,		// User locked tracker or single tracker
		tMultiFinding,	// Multi-tracker searching
		tMultiFound		// Multi-tracker that's found a tracker
	};

	// When to initiate new torrent transfers
	enum
	{
		dtAlways,			// Whenever wanted
		dtWhenRatio,		// When download ratio > 100%
		dtWhenRequested,	// Only when another client requests
		dtNever				// Never
	};

// Subclass
public:
	class CBTFile : public CShareazaFile
	{
	public:
		// Find file on disk
		const CString& FindFile();

		// Get existing file on disk for this file
		inline const CString& GetBestPath() const
		{
			return m_sBestPath;
		}

	private:
		const CBTInfo*	m_pInfo;			// Parent torrent handler
		QWORD			m_nOffset;			// File offset inside torrent (cached)
		CString			m_sBestPath;		// Best existing file on disk for this file (cached)

		CBTFile(const CBTInfo* pInfo, const CBTFile* pFile = NULL);
		void Serialize(CArchive& ar, int32_t nVersion);

		friend class CBTInfo;
	};

// Subclass
public:
	class CBTTracker
	{
	public:
		CBTTracker(LPCTSTR szAddress = NULL, INT nTier = 0);
		CBTTracker(const CBTTracker& oSource);
		CBTTracker& operator=(const CBTTracker& oSource);

		bool operator==(const CBTTracker& oSource);

	private:
		CString		m_sAddress;
		DWORD		m_tLastAccess;
		DWORD		m_tLastSuccess;
		DWORD		m_tNextTry;
		DWORD		m_nFailures;
		INT			m_nTier;
		INT			m_nType;

		void Serialize(CArchive& ar, int32_t nVersion);

		friend class CBTInfo;
	};

// Attributes
public:
	CStringList m_sURLs;				// Add sources from torrents - DWK
	CStringList	m_oNodes;				// DHT nodes list
	DWORD		m_nBlockSize;
	DWORD		m_nBlockCount;
	Hashes::BtPureHash* m_pBlockBTH;
	QWORD		m_nTotalUpload;			// Total amount uploaded
	QWORD		m_nTotalDownload;		// Total amount downloaded
	CListCompat< CBTFile* > m_pFiles;			// List of files
	UINT		m_nEncoding;
	CString		m_sComment;
	DWORD		m_tCreationDate;
	CString		m_sCreatedBy;
	BOOL		m_bPrivate;
	int32_t			m_nStartDownloads;		// When do we start downloads for this torrent

private:
	// Phase 3: CArray<CBTTracker> → std::vector（bt tracker 列表，102 处 API 调用）
	std::vector< CBTTracker > m_oTrackers;
	int32_t			m_nTrackerIndex;		// The tracker we are currently using
	int32_t			m_nTrackerMode;			// The current tracker situation
	bool		m_bEncodingError;		// Torrent has encoding errors
	CSHA		m_pTestSHA1;
	DWORD		m_nTestByte;
	CBuffer		m_pSource;
	DWORD		m_nInfoStart;
	DWORD		m_nInfoSize;

	BOOL		CheckFiles();

// Operations
public:
	void		Clear();
	void		Serialize(CArchive& ar);

	BOOL		LoadInfoPiece(BYTE *pPiece, DWORD nPieceSize, DWORD nInfoSize, DWORD nInfoPiece);
	int32_t			NextInfoPiece() const;
	DWORD		GetInfoPiece(DWORD nPiece, BYTE **pInfoPiece) const;
	DWORD		GetInfoSize() const;
	BOOL		CheckInfoData();
	BOOL		LoadTorrentFile(LPCTSTR pszFile);
	BOOL		LoadTorrentBuffer(const CBuffer* pBuffer);
	BOOL		LoadTorrentTree(const CBENode* pRoot);
	BOOL		SaveTorrentFile(const CString& sFolder);

	void		BeginBlockTest();
	void		AddToTest(LPCVOID pInput, DWORD nLength);
	BOOL		FinishBlockTest(DWORD nBlock);

	int32_t			AddTracker(const CBTTracker& oTracker);
	void		RemoveAllTrackers();
	void		SetTrackerAccess(DWORD tNow);
	void		SetTrackerSucceeded(DWORD tNow);
	void		SetTrackerRetry(DWORD tTime);
	void		SetTrackerNext(DWORD tTime = 0);
	DWORD		GetTrackerFailures() const;
	CString		GetTrackerAddress(int32_t nTrackerIndex = -1) const;
	TRISTATE	GetTrackerStatus(int32_t nTrackerIndex = -1) const;
	int32_t			GetTrackerTier(int32_t nTrackerIndex = -1) const;
	DWORD		GetTrackerNextTry() const;
	void		OnTrackerFailure();

	BOOL		IsZeroBlock(uint32 nBlock) const;

	// Count of files
	inline INT_PTR GetCount() const
	{
		return m_pFiles.size();
	}

	inline bool IsAvailable() const
	{
		return m_oBTH;
	}

	inline bool IsAvailableInfo() const
	{
		return IsAvailable() && m_nBlockSize && m_nBlockCount;
	}

	inline bool HasEncodingError() const
	{
		return m_bEncodingError;
	}

	inline bool IsMultiTracker() const
	{
		return ( m_nTrackerMode > tSingle ) && m_oTrackers.size() > 1;
	}

	inline bool HasTracker() const
	{
		return ( m_nTrackerMode != tNull ) && ! m_oTrackers.empty();
	}

	inline int32_t GetTrackerIndex() const
	{
		return m_nTrackerIndex;
	}

	void SetTracker(const CString& sTracker);

	void SetNode(const CString& sNode);

	inline int32_t GetTrackerMode() const
	{
		return m_nTrackerMode;
	}

	void SetTrackerMode(int32_t nTrackerMode);

	inline int32_t GetTrackerCount() const
	{
		return (int32_t)m_oTrackers.size();
	}

	// Returns hex-encoded SHA1 string of all tracker URLs for "lt_tex" extension
	CString GetTrackerHash() const;
};
