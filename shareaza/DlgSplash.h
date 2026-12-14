#pragma once


class CSplashDlg : public CDialog
{
public:
	CSplashDlg(int nMax, bool bClosing);

	enum { IDD = IDD_SPLASH };

public:
	void	Step(LPCTSTR pszText);
	void	Topmost();
	void	Hide(BOOL bAbort = FALSE);

protected:
	int			m_nPos;
	int			m_nMax;
	bool		m_bClosing;
	CString		m_sState;

	static CBitmap m_bmSplash;

	void		DoPaint(CDC* pDC);

	virtual BOOL OnInitDialog();
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	afx_msg void OnPaint();
	afx_msg BOOL OnQueryEndSession();

	DECLARE_MESSAGE_MAP()
};
