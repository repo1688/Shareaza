#if !defined(AFX_UPLOADFILE_H__D2D194F0_8528_482F_A4DA_DE1D9C496335__INCLUDED_)
#define AFX_UPLOADFILE_H__D2D194F0_8528_482F_A4DA_DE1D9C496335__INCLUDED_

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
	IN_ADDR						m_pAddress;
	uint32_t						m_nRequests;
	Fragments::List				m_oFragments;
	BOOL						m_bSelected;

protected:
	CListCompat< CUploadTransfer* >	m_pTransfers;
};

#endif // !defined(AFX_UPLOADFILE_H__D2D194F0_8528_482F_A4DA_DE1D9C496335__INCLUDED_)
