#pragma once


class CQueryKeys
{
// Construction
public:
	CQueryKeys();
	virtual ~CQueryKeys();

// Attributes
protected:
	uint32_t	m_nBits;
	uint32_t*	m_pTable;
	uint32_t	m_nTable;
	uint32_t*	m_pMap;

	void	Alloc();

// Operations
public:
	uint32_t	Create(uint32_t nAddress);
	uint32_t	Create(in6_addr nAddress);
	BOOL	Check(uint32_t nAddress, uint32_t nKey);
	BOOL	Check(in6_addr nAddress, uint32_t nKey);
};
