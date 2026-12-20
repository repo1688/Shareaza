#pragma once

class CWizardPage;


class CWizardSheet : public CPropertySheet
{
	DECLARE_DYNAMIC(CWizardSheet)

public:
	CWizardSheet(CWnd *pParentWnd = NULL, UINT iSelectPage = 0);

	CRect			m_rcPage;

	CWizardPage*	GetPage(CRuntimeClass* pClass);
	void			DoReset();

protected:
	CBitmap			m_bmHeader;

	virtual BOOL OnChildNotify(UINT message, WPARAM wParam, LPARAM lParam, LRESULT* pLResult);
	virtual BOOL OnInitDialog();

	afx_msg void OnPaint();
	afx_msg void OnSize(UINT nType, int32_t cx, int32_t cy);

	DECLARE_MESSAGE_MAP()
};


class CWizardPage : public CPropertyPage
{
	DECLARE_DYNCREATE(CWizardPage)

public:
	CWizardPage(UINT nID = 0, LPCTSTR szHelp = NULL);

	CString		m_sHelp;
	COLORREF	m_crWhite;
	CBrush		m_brWhite;

	void			Next();
	CWizardSheet*	GetSheet();
	CWizardPage*	GetPage(CRuntimeClass* pClass);
	void			SetWizardButtons(uint32_t dwFlags);
	void			StaticReplace(LPCTSTR pszSearch, LPCTSTR pszReplace);

protected:
	afx_msg void OnSize(UINT nType, int32_t cx, int32_t cy);
	afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
	afx_msg LRESULT OnPressButton(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};

#define GET_PAGE(gpClass, gpVar)	gpClass * gpVar = ( gpClass * )GetPage( RUNTIME_CLASS( gpClass ) )

#define WM_PRESSBUTTON (WM_APP + 100)
