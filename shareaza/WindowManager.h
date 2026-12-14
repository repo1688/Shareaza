#pragma once

class CMainWnd;
class CChildWnd;


class CWindowManager : public CWnd
{
	DECLARE_DYNCREATE(CWindowManager)

public:
	CWindowManager();
	virtual ~CWindowManager();

	void		SetOwner(CMainWnd* pParent);
	CChildWnd*	GetActive() const;
	BOOL		IsEmpty() const { return m_pWindows.IsEmpty(); }
	POSITION	GetIterator() const;
	CChildWnd*	GetNext(POSITION& pos) const;
	BOOL		Check(CChildWnd* pChild) const;
	CChildWnd*	Find(CRuntimeClass* pClass, CChildWnd* pAfter = NULL, CChildWnd* pExcept = NULL);
	CChildWnd*	Open(CRuntimeClass* pClass, BOOL bToggle = FALSE, BOOL bFocus = TRUE);
	CChildWnd*	FindFromPoint(const CPoint& point) const;
	void		Close();
	void		AutoResize();
	void		Cascade(BOOL bActiveOnly = FALSE);
	void		SetGUIMode(int nMode, BOOL bSaveState = TRUE);
	void		LoadWindowStates();
	void		SaveWindowStates() const;
	BOOL		LoadSearchWindows();
	BOOL		SaveSearchWindows() const;
	BOOL		LoadBrowseHostWindows();
	BOOL		SaveBrowseHostWindows() const;
	void		OpenNewSearchWindow();
	void		PostSkinChange();
	void		PostSkinRemove();

protected:
	CMainWnd*	m_pParent;
	CRect		m_rcSize;
	BOOL		m_bIgnoreActivate;
	CList< CChildWnd* >	m_pWindows;

	void		Add(CChildWnd* pChild);
	void		Remove(CChildWnd* pChild);
	void		ActivateGrouped(CChildWnd* pExcept);

	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnPaint();

	DECLARE_MESSAGE_MAP()

	friend class CChildWnd;
	friend class CPluginWnd;
};
