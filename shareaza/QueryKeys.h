#pragma once


class CQueryKeys
{
// Construction
public:
	CQueryKeys();
	virtual ~CQueryKeys();

// Attributes
protected:
	DWORD	m_nBits;
	DWORD*	m_pTable;
	DWORD	m_nTable;
	DWORD*	m_pMap;

	void	Alloc();

// Operations
public:
	DWORD	Create(DWORD nAddress);
	DWORD	Create(IN6_ADDR nAddress);
	BOOL	Check(DWORD nAddress, DWORD nKey);
	BOOL	Check(IN6_ADDR nAddress, DWORD nKey);
};
