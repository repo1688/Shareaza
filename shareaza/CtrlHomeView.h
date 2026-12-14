#pragma once

#include "RichViewCtrl.h"
#include "RichDocument.h"
#include "CtrlHomeSearch.h"


class CHomeViewCtrl : public CRichViewCtrl
{
	DECLARE_DYNCREATE(CHomeViewCtrl)

public:
	CHomeViewCtrl();

	CRichDocument	m_pDocument;
	CRichElement*	m_peHeader;
	CRichElement*	m_peSearch;
	CRichElement*	m_peUpgrade;
	CRichElement*	m_peRemote1;
	CRichElement*	m_peRemote2;
	CHomeSearchCtrl	m_wndSearch;

	virtual BOOL	Create(const RECT& rect, CWnd* pParentWnd);
	void			OnSkinChange();
	void			Activate();
	void			Update();

protected:
	virtual void	OnLayoutComplete();
	virtual void	OnPaintBegin(CDC* pDC);
	virtual void	OnVScrolled();

	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);

	DECLARE_MESSAGE_MAP()
};

#define IDC_HOME_VIEW		150
#define IDC_HOME_SEARCH		151
