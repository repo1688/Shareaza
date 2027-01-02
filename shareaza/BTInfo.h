#pragma once

#include "Buffer.h"
#include "ShareazaFile.h"

namespace tinyxml2 { class XMLElement; }

class CBuffer;
class CBENode;


class CBTInfo : public CShareazaFile
{
// Construction
public:
	CBTInfo();
	CBTInfo(const CBTInfo& oSource);
	CBTInfo& Assign(const CBTInfo& oSource);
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
		const std::wstring& FindFile();

		// Get existing file on disk for this file
		inline const std::wstring& GetBestPath() const
		{
			return m_sBestPath;
		}

	private:
		const CBTInfo*	m_pInfo;			// Parent torrent handler
		uint64_t			m_nOffset;			// File offset inside torrent (cached)
		std::wstring			m_sBestPath;		// Best existing file on disk for this file (cached)

		CBTFile(const CBTInfo* pInfo, const CBTFile* pFile = nullptr);

		friend class CBTInfo;
	};

// Subclass
public:
	class CBTTracker
	{
	public:
		CBTTracker(const wchar_t* szAddress = nullptr, int nTier = 0);
		CBTTracker(const CBTTracker& oSource);
		CBTTracker& Assign(const CBTTracker& oSource);

		bool Equals(const CBTTracker& oSource);

	private:
		std::wstring		m_sAddress;
		uint64_t		m_tLastAccess;
		uint64_t		m_tLastSuccess;
		uint64_t		m_tNextTry;
		uint32_t		m_nFailures;
		int			m_nTier;
		int			m_nType;


		friend class CBTInfo;
	};

// Attributes
public:
	std::list< std::wstring > m_sURLs;				// Add sources from torrents - DWK
	std::list< std::wstring >	m_oNodes;				// DHT nodes list
	uint32_t		m_nBlockSize;
	uint32_t		m_nBlockCount;
	Hashes::BtPureHash* m_pBlockBTH;
	uint64_t		m_nTotalUpload;			// Total amount uploaded
	uint64_t		m_nTotalDownload;		// Total amount downloaded
	std::list< CBTFile* > m_pFiles;			// List of files
	uint32_t		m_nEncoding;
	std::wstring		m_sComment;
	uint32_t		m_tCreationDate;
	std::wstring		m_sCreatedBy;
	bool		m_bPrivate;
	int32_t			m_nStartDownloads;		// When do we start downloads for this torrent

private:
	// Phase 3: CArray<CBTTracker> → std::vector（bt tracker 列表，102 处 API 调用）
	std::vector< CBTTracker > m_oTrackers;
	int32_t			m_nTrackerIndex;		// The tracker we are currently using
	int32_t			m_nTrackerMode;			// The current tracker situation
	bool		m_bEncodingError;		// Torrent has encoding errors
	RazaDigestStream	m_pTestSHA1{ RazaSha1Digest() };
	uint32_t		m_nTestByte;
	CBuffer		m_pSource;
	uint32_t		m_nInfoStart;
	uint32_t		m_nInfoSize;

	bool		CheckFiles();

// Operations
public:
	void		Clear();
	void		ToXML(tinyxml2::XMLElement* pNode);
	bool		FromXML(const tinyxml2::XMLElement* pNode);

	bool		LoadInfoPiece(uint8_t *pPiece, uint32_t nPieceSize, uint32_t nInfoSize, uint32_t nInfoPiece);
	int32_t			NextInfoPiece() const;
	uint32_t		GetInfoPiece(uint32_t nPiece, uint8_t **pInfoPiece) const;
	uint32_t		GetInfoSize() const;
	bool		LoadTorrentFile(const wchar_t* pszFile);
	bool		LoadTorrentBuffer(const CBuffer* pBuffer);
	bool		LoadTorrentTree(const CBENode* pRoot);
	bool		SaveTorrentFile(const std::wstring& sFolder);

	void		BeginBlockTest();
	void		AddToTest(const void * pInput, uint32_t nLength);
	bool		FinishBlockTest(uint32_t nBlock);

	int32_t			AddTracker(const CBTTracker& oTracker);
	void		SetTrackerSucceeded(uint64_t tNow);
	void		SetTrackerRetry(uint64_t tTime);
	void		SetTrackerNext(uint64_t tTime = 0);
	uint32_t		GetTrackerFailures() const;
	std::wstring		GetTrackerAddress(int32_t nTrackerIndex = -1) const;
	uint64_t		GetTrackerNextTry() const;
	void		OnTrackerFailure();

	bool		IsZeroBlock(uint32_t nBlock) const;

	// Count of files
	inline intptr_t GetCount() const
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

	void SetTracker(const std::wstring& sTracker);

	void SetNode(const std::wstring& sNode);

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
	std::wstring GetTrackerHash() const;
};

// 从 AppData/Tracker.txt 加载默认 Tracker 列表（仅当 torrent 尚无显式 Tracker）
void LoadDefaultTrackers(CBTInfo& pTorrent);
