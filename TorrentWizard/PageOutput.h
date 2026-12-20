#pragma once

#include "WizardSheet.h"

class COutputPage : public CWizardPage
{
// Construction
public:
	COutputPage();

	DECLARE_DYNCREATE(COutputPage)

// Dialog Data
public:
	enum { IDD = IDD_OUTPUT_PAGE };
	CEdit		m_wndName;
	CComboBox	m_wndFolders;
	CString		m_sFolder;
	CString		m_sName;
	BOOL		m_bAutoPieces;
	CComboBox	m_wndPieceSize;
	int32_t			m_nPieceIndex;
	BOOL		m_bSHA1;
	BOOL		m_bED2K;
	BOOL		m_bMD5;
	BOOL		m_bTTH;

// Overrides
protected:
	virtual void OnReset();
	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual LRESULT OnWizardNext();
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

// Implementation
protected:
	virtual BOOL OnInitDialog();
	afx_msg void OnClearFolders();
	afx_msg void OnBrowseFolder();
	afx_msg void OnClickedAutoPieceSize();
	afx_msg void OnCloseupPieceSize();

	DECLARE_MESSAGE_MAP()
};
