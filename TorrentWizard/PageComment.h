#pragma once

#include "WizardSheet.h"


class CCommentPage : public CWizardPage
{
	DECLARE_DYNCREATE(CCommentPage)

public:
	CCommentPage();

	enum { IDD = IDD_COMMENT_PAGE };

	CString	m_sComment;
	CString m_sSource;

protected:
	void SaveComments();

	virtual BOOL OnInitDialog();
	virtual void OnReset();
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual LRESULT OnWizardNext();

	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
};
