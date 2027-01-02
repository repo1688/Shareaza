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
	bool			OnQueryAck(CG2Packet* pPacket, const sockaddr* pAddress, Hashes::Guid& oGUID);
	bool			OnQueryHits(const CQueryHit* pHits);
	uint16_t			OnQueryStatusRequest(const Hashes::Guid& oGUID);

protected:
	typedef std::list< CManagedSearch* > CSearchList;

	std::recursive_timed_mutex		m_pSection;
	CSearchList		m_pList;
	uint64_t			m_tLastTick;
	int32_t				m_nPriorityClass;
	int32_t				m_nPriorityCount;
	Hashes::Guid	m_oLastSearch;

	bool			Add(CManagedSearch* pSearch);
	bool			Remove(CManagedSearch* pSearch);
	CSearchPtr		Find(const Hashes::Guid& oGUID) const;

	friend class CManagedSearch;	// m_pSection, m_oLastSearch, Add(), Remove()
};

extern CSearchManager SearchManager;
