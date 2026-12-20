#pragma once

#include "ThreadImpl.h"

class CTransfer;
class CTransfers;


class CTransfers :
	public CThreadImpl
{
public:
	CTransfers();
	virtual ~CTransfers();

	mutable CMutexEx	m_pSection;

	BOOL		IsConnectedTo(const IN_ADDR* pAddress) const;
	BOOL		IsConnectedTo(const IN6_ADDR* pAddress) const;
	BOOL		StartThread();
	void		StopThread();
	void		Add(CTransfer* pTransfer);
	void		Remove(CTransfer* pTransfer);

	INT_PTR		GetActiveCount() const;

private:
	CListCompat< CTransfer* >	m_pList;
	uint32_t				m_nRunCookie;

	void		OnRun();
	void		OnRunTransfers();
	void		OnCheckExit();
};

extern CTransfers Transfers;
