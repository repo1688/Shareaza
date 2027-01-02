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
	bool				Remove(CUploadTransfer* pUpload);
	CUploadTransfer*	GetActive() const;
	void				AddFragment(uint64_t nOffset, uint64_t nLength);
	void				Remove();

	inline bool IsEmpty() const
	{
		return m_pTransfers.empty();
	}

public:
	in_addr						m_pAddress;
	uint32_t						m_nRequests;
	Fragments::List				m_oFragments;
	bool						m_bSelected;

protected:
	std::list< CUploadTransfer* >	m_pTransfers;
};

