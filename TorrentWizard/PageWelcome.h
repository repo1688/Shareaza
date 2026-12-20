#pragma once

#include "WizardSheet.h"


class CWelcomePage : public CWizardPage
{
public:
	CWelcomePage();

	DECLARE_DYNCREATE(CWelcomePage)

	enum { IDD = IDD_WELCOME_PAGE };

	int32_t		m_nType;

	virtual void OnReset();
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardNext();

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
};
