#pragma once

class CUploadQueue;
class CUploadTransfer;
class CLibraryFile;
class CDownload;

namespace tinyxml2 { class XMLElement; }


class CUploadQueues
{
public:
	CUploadQueues();
	virtual ~CUploadQueues();

public:
	mutable CMutexEx	m_pSection;
	CUploadQueue*		m_pTorrentQueue;
	CUploadQueue*		m_pHistoryQueue;

	BOOL	Enqueue(CUploadTransfer* pUpload, BOOL bForce = FALSE);
	BOOL	Dequeue(CUploadTransfer* pUpload);
	int32_t		GetPosition(CUploadTransfer* pUpload, BOOL bStart);
	BOOL	StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource);

	CUploadQueue*	Create(const wchar_t* pszName = NULL, BOOL bTop = FALSE);
	void			Delete(CUploadQueue* pQueue);
	BOOL			Reorder(CUploadQueue* pQueue, CUploadQueue* pBefore);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, CLibraryFile const * const pFile);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, CDownload const * const pFile);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, const wchar_t* pszName, QWORD nSize, uint32_t nFileState, const wchar_t* pszShareTags = NULL);

	uint32_t	GetTotalBandwidthPoints(BOOL ActiveOnly = FALSE);
//	DWORD	GetQueueCapacity();
//	DWORD	GetQueuedCount();
//	DWORD	GetQueueRemaining();
//	DWORD	GetTransferCount();
	BOOL	IsTransferAvailable();
	uint32_t	GetMinimumDonkeyBandwidth();
	uint32_t	GetCurrentDonkeyBandwidth();
	BOOL	CanUpload(PROTOCOLID nProtocol, CLibraryFile const * const pFile, BOOL bCanQueue = FALSE );	// Can this file be uploaded with the current queue setup?

	void	Clear();
	BOOL	Load();
	BOOL	Save();
	void	ToXML(tinyxml2::XMLElement* pNode);
	bool	FromXML(const tinyxml2::XMLElement* pNode);
	void	CreateDefault();
	void	Validate();

// Inline Access
	inline POSITION GetIterator() const
	{
		ASSUME_LOCK( m_pSection );
		if ( m_pList.empty() ) return NULL;
		auto pIt = new CListCompat<CUploadQueue*>::const_iterator( m_pList.begin() );
		return (POSITION)pIt;
	}

	inline CUploadQueue* GetNext(POSITION& pos) const
	{
		ASSUME_LOCK( m_pSection );
		auto pIt = (CListCompat<CUploadQueue*>::const_iterator*)pos;
		CUploadQueue* p = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pList.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return p;
	}

	inline INT_PTR GetCount() const
	{
		CQuickLock oLock( m_pSection );
		return (INT_PTR)m_pList.size();
	}

	inline bool Check(CUploadQueue* pQueue) const
	{
		CQuickLock oLock( m_pSection );
		if ( pQueue == NULL ) return FALSE;
		return std::find( m_pList.begin(), m_pList.end(), pQueue ) != m_pList.end();
	}

	inline BOOL	IsDonkeyRatioActive() const 
	{ 
		return ( m_bDonkeyLimited ); 
	}

protected:
	CListCompat< CUploadQueue* >	m_pList;
	BOOL					m_bDonkeyLimited;

};

extern CUploadQueues UploadQueues;
