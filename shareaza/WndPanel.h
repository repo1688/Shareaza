#pragma once

#include "WndChild.h"


class CPanelWnd : public CChildWnd
{
public:
	CPanelWnd(BOOL bTabMode = FALSE, BOOL bGroupMode = FALSE);

	DECLARE_DYNCREATE(CPanelWnd)

protected:
	CRect	m_rcClose;
	BOOL	m_bPanelClose;

	void	PaintCaption(CDC& dc);
	void	PanelSizeLoop();

	virtual void	OnSkinChange();

	afx_msg void OnNcPaint();
	afx_msg void OnNcCalcSize(BOOL bCalcValidRects, NCCALCSIZE_PARAMS FAR* lpncsp);
	afx_msg LRESULT OnNcHitTest(CPoint point);
	afx_msg BOOL OnNcActivate(BOOL bActive);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnNcLButtonDown(UINT nHitTest, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg LRESULT OnSetText(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};
