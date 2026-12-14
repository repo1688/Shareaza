#pragma once

#include "WizardSheet.h"


class CTrackerPage : public CWizardPage
{
	DECLARE_DYNCREATE(CTrackerPage)

public:
	CTrackerPage();

	enum { IDD = IDD_TRACKER_PAGE };

	CString		m_sTracker;
	BOOL		m_bPrivate;

protected:
	CComboBox	m_wndTracker;

	void SaveTrackers();

	virtual BOOL OnInitDialog();
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual LRESULT OnWizardNext();
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	afx_msg void OnClearTrackers();

	DECLARE_MESSAGE_MAP()
};
