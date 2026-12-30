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
	mutable std::recursive_timed_mutex	m_pSection;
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
	const std::list< CUploadQueue* >& GetList() const
	{
		return m_pList;
	}

	inline INT_PTR GetCount() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		return (INT_PTR)m_pList.size();
	}

	inline bool Check(CUploadQueue* pQueue) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		if ( pQueue == NULL ) return FALSE;
		return std::find( m_pList.begin(), m_pList.end(), pQueue ) != m_pList.end();
	}

	inline BOOL	IsDonkeyRatioActive() const 
	{ 
		return ( m_bDonkeyLimited ); 
	}

protected:
	std::list< CUploadQueue* >	m_pList;
	BOOL					m_bDonkeyLimited;

};

extern CUploadQueues UploadQueues;
