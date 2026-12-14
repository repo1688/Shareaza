#pragma once


class CHashProgressBar : public CWnd
{
	DECLARE_DYNCREATE(CHashProgressBar)

public:
	CHashProgressBar();

	void		Run();

protected:
	CString		m_sCurrent;				// Hashing filename
	size_t		m_nRemaining;			// Hashing queue size
	DWORD		m_nPercentage;			// Hashing file progress (0..100%)
	DWORD		m_nLastShow;			// Time of last update
	int			m_nPerfectWidth;		// Window perfect width for text fitting
	BYTE		m_nAlpha;
	int			m_nIcon;

	void		Draw(CDC* pDC);			// Redraw window and calculate perfect width

	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnPaint();
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);

	DECLARE_MESSAGE_MAP()
};
