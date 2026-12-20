#pragma once

class CUploadTransfer;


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
	CString		m_sName;
	BOOL		m_bEnable;
	DWORD		m_nProtocols;
	QWORD		m_nMinSize;
	QWORD		m_nMaxSize;
	DWORD		m_nFileStateFlag;
	CString		m_sShareTag;
	CString		m_sNameMatch;
public:
	DWORD		m_nCapacity;
	DWORD		m_nMinTransfers;
	DWORD		m_nMaxTransfers;
	DWORD		m_nBandwidthPoints;
	BOOL		m_bRotate;
	DWORD		m_nRotateTime;
	DWORD		m_nRotateChunk;
	BOOL		m_bRewardUploaders;
public:
	BOOL		m_bExpanded;
	BOOL		m_bSelected;
	DWORD		m_nMeasured;

	enum		{ ulqNull = 0, ulqPartial = 1, ulqLibrary = 2, ulqBoth = 3 };
// Operations
public:
	CString		GetCriteriaString() const;
	void		Serialize(CArchive& ar, int32_t nVersion);
public:
	BOOL		CanAccept(PROTOCOLID nProtocol, LPCTSTR pszName, QWORD nSize, DWORD nFileState, LPCTSTR pszShareTags = NULL) const;
	BOOL		Enqueue(CUploadTransfer* pUpload, BOOL bForce = FALSE, BOOL bStart = FALSE);
	BOOL		Dequeue(CUploadTransfer* pUpload);
	int32_t			GetPosition(CUploadTransfer* pUpload, BOOL bStart);
	BOOL		StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource);
	BOOL		Start(CUploadTransfer* pUpload, BOOL bPeek = FALSE);
public:
	DWORD		GetBandwidthPoints(DWORD nTransfers = (DWORD)-1) const;
	DWORD		GetBandwidthLimit(DWORD nTransfers = (DWORD)-1) const;
	DWORD		GetAvailableBandwidth() const;
	DWORD		GetPredictedBandwidth() const;
	void		SpreadBandwidth();
	void		RescaleBandwidth();
protected:
	void		StartImpl(CUploadTransfer* pUpload);

// Utilities
public:
	inline DWORD GetTransferCount(BOOL bMax = FALSE) const
	{
		// Phase 4: GetCount() → size()
		const DWORD nActive = (DWORD)m_pActive.size();
		return bMax ? max( nActive, m_nMinTransfers ) : nActive;
	}

	inline DWORD GetActiveCount() const
	{
		// Phase 4: GetCount() → size()
		return (DWORD)m_pActive.size();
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

	inline DWORD GetQueuedCount() const
	{
		return (DWORD)m_pQueued.size();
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

	inline DWORD GetMeasuredSpeed() const
	{
		return m_nMeasured;
	}
};
