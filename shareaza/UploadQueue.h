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
	BOOL		m_bEnable;
	uint32_t		m_nProtocols;
	QWORD		m_nMinSize;
	QWORD		m_nMaxSize;
	uint32_t		m_nFileStateFlag;
	std::wstring		m_sShareTag;
	std::wstring		m_sNameMatch;
public:
	uint32_t		m_nCapacity;
	uint32_t		m_nMinTransfers;
	uint32_t		m_nMaxTransfers;
	uint32_t		m_nBandwidthPoints;
	BOOL		m_bRotate;
	uint32_t		m_nRotateTime;
	uint32_t		m_nRotateChunk;
	BOOL		m_bRewardUploaders;
public:
	BOOL		m_bExpanded;
	BOOL		m_bSelected;
	uint32_t		m_nMeasured;

	enum		{ ulqNull = 0, ulqPartial = 1, ulqLibrary = 2, ulqBoth = 3 };
// Operations
public:
	std::wstring		GetCriteriaString() const;
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	void		FromXML(const tinyxml2::XMLElement* pNode);
public:
	BOOL		CanAccept(PROTOCOLID nProtocol, const wchar_t* pszName, QWORD nSize, uint32_t nFileState, const wchar_t* pszShareTags = NULL) const;
	BOOL		Enqueue(CUploadTransfer* pUpload, BOOL bForce = FALSE, BOOL bStart = FALSE);
	BOOL		Dequeue(CUploadTransfer* pUpload);
	int32_t			GetPosition(CUploadTransfer* pUpload, BOOL bStart);
	BOOL		StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource);
	BOOL		Start(CUploadTransfer* pUpload, BOOL bPeek = FALSE);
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
	inline uint32_t GetTransferCount(BOOL bMax = FALSE) const
	{
		// Phase 4: GetCount() → size()
		const uint32_t nActive = (uint32_t)m_pActive.size();
		return bMax ? max( nActive, m_nMinTransfers ) : nActive;
	}

	inline uint32_t GetActiveCount() const
	{
		// Phase 4: GetCount() → size()
		return (uint32_t)m_pActive.size();
	}

	inline POSITION GetActiveIterator() const
	{
		// Phase 4: CList POSITION → heap-allocated vector iterator
		auto pIt = new decltype(m_pActive)::const_iterator( m_pActive.begin() );
		return (POSITION)pIt;
	}

	inline CUploadTransfer* GetNextActive(POSITION& nPos) const
	{
		// Phase 4: CList GetNext → iterator 解引用 + 推进
		auto pIt = (decltype(m_pActive)::const_iterator*)nPos;
		if ( *pIt != m_pActive.end() )
		{
			CUploadTransfer* p = *(*pIt);
			++(*pIt);
			if ( *pIt == m_pActive.end() )
			{
				delete pIt;
				nPos = NULL;
			}
			return p;
		}
		delete pIt;
		nPos = NULL;
		return NULL;
	}

	inline CUploadTransfer* GetQueuedAt(INT_PTR nPos) const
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
