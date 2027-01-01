#pragma once

#pragma once

#include "FileFragments.hpp"
#include "ShareazaFile.h"

class CUploadTransfer;

class CUploadFile : public CShareazaFile
{
public:
    CUploadFile(CUploadTransfer* pUpload);
	virtual ~CUploadFile();

	void				Add(CUploadTransfer* pUpload);
	BOOL				Remove(CUploadTransfer* pUpload);
	CUploadTransfer*	GetActive() const;
	void				AddFragment(QWORD nOffset, QWORD nLength);
	void				Remove();

	inline BOOL IsEmpty() const
	{
		return m_pTransfers.empty();
	}

public:
	in_addr						m_pAddress;
	uint32_t						m_nRequests;
	Fragments::List				m_oFragments;
	BOOL						m_bSelected;

protected:
	std::list< CUploadTransfer* >	m_pTransfers;
};

