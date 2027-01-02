#pragma once

class CUploadTransfer;

namespace tinyxml2 { class XMLElement; }


class CUploadQueue
{
// Construction
public:
	CUploadQueue();
	virtual ~CUploadQueue();

// Attributes
protected:
	// Phase 4: CList → std::vector（纯 AddTail + Find/RemoveAt，无 AddHead/Insert）
	std::vector< CUploadTransfer* >	m_pActive;
	// Phase 3: vector 替代原 MFC 动态数组（只用顺序访问 + push_back/erase）
	std::vector< CUploadTransfer* >	m_pQueued;
public:
	int32_t			m_nIndex;
	std::wstring		m_sName;
	bool		m_bEnable;
	uint32_t		m_nProtocols;
	uint64_t		m_nMinSize;
	uint64_t		m_nMaxSize;
	uint32_t		m_nFileStateFlag;
	std::wstring		m_sShareTag;
	std::wstring		m_sNameMatch;
public:
	uint32_t		m_nCapacity;
	uint32_t		m_nMinTransfers;
	uint32_t		m_nMaxTransfers;
	uint32_t		m_nBandwidthPoints;
	bool		m_bRotate;
	uint32_t		m_nRotateTime;
	uint32_t		m_nRotateChunk;
	bool		m_bRewardUploaders;
public:
	bool		m_bExpanded;
	bool		m_bSelected;
	uint32_t		m_nMeasured;

	enum		{ ulqNull = 0, ulqPartial = 1, ulqLibrary = 2, ulqBoth = 3 };
// Operations
public:
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	void		FromXML(const tinyxml2::XMLElement* pNode);
public:
	bool		CanAccept(PROTOCOLID nProtocol, const wchar_t* pszName, uint64_t nSize, uint32_t nFileState, const wchar_t* pszShareTags = nullptr) const;
	bool		Enqueue(CUploadTransfer* pUpload, bool bForce = false, bool bStart = false);
	bool		Dequeue(CUploadTransfer* pUpload);
	int32_t			GetPosition(CUploadTransfer* pUpload, bool bStart);
	bool		StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource);
	bool		Start(CUploadTransfer* pUpload, bool bPeek = false);
public:
	uint32_t		GetBandwidthPoints(uint32_t nTransfers = (uint32_t)-1) const;
	uint32_t		GetBandwidthLimit(uint32_t nTransfers = (uint32_t)-1) const;
	uint32_t		GetAvailableBandwidth() const;
	uint32_t		GetPredictedBandwidth() const;
	void		SpreadBandwidth();
	void		RescaleBandwidth();
protected:
	void		StartImpl(CUploadTransfer* pUpload);

// Utilities
public:
	inline uint32_t GetTransferCount(bool bMax = false) const
	{
		// Phase 4: GetCount() → size()
		const uint32_t nActive = (uint32_t)m_pActive.size();
		return bMax ? std::max( nActive, m_nMinTransfers ) : nActive;
	}

	inline uint32_t GetActiveCount() const
	{
		// Phase 4: GetCount() → size()
		return (uint32_t)m_pActive.size();
	}

	inline CUploadTransfer* GetQueuedAt(intptr_t nPos) const
	{
		return m_pQueued[ nPos ];
	}

	inline uint32_t GetQueuedCount() const
	{
		return (uint32_t)m_pQueued.size();
	}

	inline bool IsFull() const
	{
		return m_nCapacity <= GetQueuedCount();
	}

	inline bool IsActive(const CUploadTransfer* pUpload) const
	{
		// Phase 4: Find → std::find
		return std::find( m_pActive.begin(), m_pActive.end(), (CUploadTransfer*)pUpload ) != m_pActive.end();
	}

	inline uint32_t GetMeasuredSpeed() const
	{
		return m_nMeasured;
	}
};
