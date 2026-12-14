#pragma once

#include "WizardSheet.h"


class CSinglePage : public CWizardPage
{
public:
	CSinglePage();

	DECLARE_DYNCREATE(CSinglePage)
	
	enum { IDD = IDD_SINGLE_PAGE };

	CString	m_sFileName;
	CString	m_sFileSize;

	virtual void OnReset();
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual LRESULT OnWizardNext();

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	
	void Update();

	afx_msg void OnBrowseFile();
	afx_msg void OnTimer(UINT_PTR nIDEvent);

	DECLARE_MESSAGE_MAP()
};
