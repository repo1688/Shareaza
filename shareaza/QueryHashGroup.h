#if !defined(AFX_QUERYHASHGROUP_H__27ED18EE_517A_4CFC_91C9_235C74686518__INCLUDED_)
#define AFX_QUERYHASHGROUP_H__27ED18EE_517A_4CFC_91C9_235C74686518__INCLUDED_

#pragma once

class CQueryHashTable;


class CQueryHashGroup
{
// Construction
public:
	CQueryHashGroup(uint32_t nHash = 0);
	virtual ~CQueryHashGroup();

// Attributes
public:
	uint8_t*		m_pHash;
	uint32_t		m_nHash;
	uint32_t		m_nCount;
protected:
	std::list< CQueryHashTable* > m_pTables;

// Operations
public:
	void	Add(CQueryHashTable* pTable);
	void	Remove(CQueryHashTable* pTable);
protected:
	void	Operate(CQueryHashTable* pTable, BOOL nAdd);

// Inlines
public:
	const std::list< CQueryHashTable* >& GetTables() const { return m_pTables; }

	inline INT_PTR GetCount() const
	{
		return m_pTables.size();
	}
};

#endif // !defined(AFX_QUERYHASHGROUP_H__27ED18EE_517A_4CFC_91C9_235C74686518__INCLUDED_)
