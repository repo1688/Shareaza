#pragma once

#include "ManagedSearch.h"

class CG2Packet;
class CQueryHit;


class CSearchManager
{
public:
	CSearchManager();
	~CSearchManager();

	void			OnRun();
	BOOL			OnQueryAck(CG2Packet* pPacket, const SOCKADDR* pAddress, Hashes::Guid& oGUID);
	BOOL			OnQueryHits(const CQueryHit* pHits);
	WORD			OnQueryStatusRequest(const Hashes::Guid& oGUID);

protected:
	typedef CListCompat< CManagedSearch* > CSearchList;

	CMutexEx		m_pSection;
	CSearchList		m_pList;
	DWORD			m_tLastTick;
	int32_t				m_nPriorityClass;
	int32_t				m_nPriorityCount;
	Hashes::Guid	m_oLastSearch;

	bool			Add(CManagedSearch* pSearch);
	bool			Remove(CManagedSearch* pSearch);
	CSearchPtr		Find(const Hashes::Guid& oGUID) const;

	friend class CManagedSearch;	// m_pSection, m_oLastSearch, Add(), Remove()
};

extern CSearchManager SearchManager;
