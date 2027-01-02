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

	bool	Enqueue(CUploadTransfer* pUpload, bool bForce = false);
	bool	Dequeue(CUploadTransfer* pUpload);
	int32_t		GetPosition(CUploadTransfer* pUpload, bool bStart);
	bool	StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource);

	CUploadQueue*	Create(const wchar_t* pszName = nullptr, bool bTop = false);
	void			Delete(CUploadQueue* pQueue);
	bool			Reorder(CUploadQueue* pQueue, CUploadQueue* pBefore);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, CLibraryFile const * const pFile);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, CDownload const * const pFile);
	CUploadQueue*	SelectQueue(PROTOCOLID nProtocol, const wchar_t* pszName, uint64_t nSize, uint32_t nFileState, const wchar_t* pszShareTags = nullptr);

//	DWORD	GetQueueCapacity();
//	DWORD	GetQueuedCount();
//	DWORD	GetQueueRemaining();
//	DWORD	GetTransferCount();
	bool	IsTransferAvailable();
	uint32_t	GetMinimumDonkeyBandwidth();
	uint32_t	GetCurrentDonkeyBandwidth();
	bool	CanUpload(PROTOCOLID nProtocol, CLibraryFile const * const pFile, bool bCanQueue = false );	// Can this file be uploaded with the current queue setup?

	void	Clear();
	bool	Load();
	bool	Save();
	void	ToXML(tinyxml2::XMLElement* pNode);
	bool	FromXML(const tinyxml2::XMLElement* pNode);
	void	CreateDefault();
	void	Validate();

// Inline Access
	const std::list< CUploadQueue* >& GetList() const
	{
		return m_pList;
	}

	inline intptr_t GetCount() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		return (intptr_t)m_pList.size();
	}

	inline bool Check(CUploadQueue* pQueue) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		if ( pQueue == nullptr ) return false;
		return std::find( m_pList.begin(), m_pList.end(), pQueue ) != m_pList.end();
	}

	inline bool	IsDonkeyRatioActive() const 
	{ 
		return ( m_bDonkeyLimited ); 
	}

protected:
	std::list< CUploadQueue* >	m_pList;
	bool					m_bDonkeyLimited;

};

extern CUploadQueues UploadQueues;
