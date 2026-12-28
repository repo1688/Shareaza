#if !defined(AFX_QUERYHASHMASTER_H__0CEA9340_D90C_4B95_8720_A2FCF769E4A2__INCLUDED_)
#define AFX_QUERYHASHMASTER_H__0CEA9340_D90C_4B95_8720_A2FCF769E4A2__INCLUDED_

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
	BOOL		m_bValid;

// Operations
public:
	void		Create();
	void		Add(CQueryHashTable* pTable);
	void		Remove(CQueryHashTable* pTable);
	void		Build();

// Inlines
public:
	const std::list< CQueryHashGroup* >& GetGroups() const { return m_pGroups; }

	inline INT_PTR GetCount() const
	{
		return m_pGroups.size();
	}

	inline void Invalidate()
	{
		m_bValid = FALSE;
	}
};

extern CQueryHashMaster QueryHashMaster;

#endif // !defined(AFX_QUERYHASHMASTER_H__0CEA9340_D90C_4B95_8720_A2FCF769E4A2__INCLUDED_)
