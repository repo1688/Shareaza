#pragma once

#pragma once

#include "QueryHashTable.h"

class CQueryHashGroup;


class CQueryHashMaster : public CQueryHashTable
{
// Construction
public:
	CQueryHashMaster();
	virtual ~CQueryHashMaster();

// Attributes
protected:
	std::list< CQueryHashGroup* > m_pGroups;
	int32_t			m_nPerGroup;
	bool		m_bValid;

// Operations
public:
	void		Create();
	void		Add(CQueryHashTable* pTable);
	void		Remove(CQueryHashTable* pTable);
	void		Build();

// Inlines
public:
	const std::list< CQueryHashGroup* >& GetGroups() const { return m_pGroups; }

	inline intptr_t GetCount() const
	{
		return m_pGroups.size();
	}

	inline void Invalidate()
	{
		m_bValid = false;
	}
};

extern CQueryHashMaster QueryHashMaster;

