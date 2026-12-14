#if !defined(AFX_PAGEFINISHED_H__1EDBB13B_5444_4D4B_8EC1_6971C13070A8__INCLUDED_)
#define AFX_PAGEFINISHED_H__1EDBB13B_5444_4D4B_8EC1_6971C13070A8__INCLUDED_

#pragma once

#include "WizardSheet.h"

class CTorrentBuilder;


class CFinishedPage : public CWizardPage
{
// Construction
public:
	CFinishedPage();
	virtual ~CFinishedPage();

	DECLARE_DYNCREATE(CFinishedPage)

// Dialog Data
public:
	//{{AFX_DATA(CFinishedPage)
	enum { IDD = IDD_FINISHED_PAGE };
	CButton	m_wndAbort;
	CEdit	m_wndTorrentName;
	CButton	m_wndTorrentCopy;
	CButton	m_wndTorrentOpen;
	CButton	m_wndTorrentSeed;
	CStatic	m_wndSpeedMessage;
	CSliderCtrl	m_wndSpeed;
	CStatic	m_wndSpeedSlow;
	CStatic	m_wndSpeedFast;
	CProgressCtrl	m_wndProgress;
	CStatic	m_wndFileName;
	CStatic	m_wndDone2;
	CStatic	m_wndDone1;
	//}}AFX_DATA

// Attributes
protected:
	CTorrentBuilder*	m_pBuilder;

// Operations
protected:
	void		Start();

// Overrides
public:
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual BOOL OnWizardFinish();
protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

// Implementation
protected:
	virtual BOOL OnInitDialog();
	afx_msg void OnAbort();
	afx_msg void OnTorrentCopy();
	afx_msg void OnTorrentOpen();
	afx_msg void OnTorrentSeed();
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	DECLARE_MESSAGE_MAP()
};

//{{AFX_INSERT_LOCATION}}

#endif // !defined(AFX_PAGEFINISHED_H__1EDBB13B_5444_4D4B_8EC1_6971C13070A8__INCLUDED_)
