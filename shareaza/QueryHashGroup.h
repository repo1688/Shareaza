#pragma once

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
	void	Operate(CQueryHashTable* pTable, bool nAdd);

// Inlines
public:
	const std::list< CQueryHashTable* >& GetTables() const { return m_pTables; }

	inline intptr_t GetCount() const
	{
		return m_pTables.size();
	}
};

