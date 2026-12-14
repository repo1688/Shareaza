#pragma once


class CPanelCtrl : public CWnd
{
	DECLARE_DYNAMIC(CPanelCtrl)

public:
	CPanelCtrl();

	virtual BOOL Create(CWnd* pParentWnd);

	// Recalculate content sizes and update scrollbars
	virtual void Update() = 0;

protected:
	int	m_nScrollWheelLines;	// Number of lines to scroll when the mouse wheel is rotated

	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	afx_msg void OnSize(UINT nType, int cx, int cy);

	DECLARE_MESSAGE_MAP()
};
