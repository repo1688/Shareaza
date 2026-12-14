#pragma once

#include "CtrlPanel.h"


class CSchema;
class CLibraryFile;


class CLibraryMetaPanel :
	public CPanelCtrl,
	public CThreadImpl
{
	DECLARE_DYNCREATE(CLibraryMetaPanel)

public:
	CLibraryMetaPanel();
	virtual ~CLibraryMetaPanel();

	virtual void Update();

	BOOL		SetServicePanel(CMetaList* pPanel);
	CMetaList*	GetServicePanel();

protected:
	int				m_nSelected;
	DWORD			m_nIndex;
	CString			m_sName;
	CString			m_sPath;			// Current file path
	CString			m_sFolder;
	CString			m_sType;
	CString			m_sSize;
	int				m_nIcon32;
	int				m_nIcon48;
	int				m_nRating;
	CSchemaPtr		m_pSchema;
	CMetaList*		m_pMetadata;
	CMetaList*		m_pServiceData;
	CRect			m_rcFolder;
	CRect			m_rcRating;
	CCriticalSection	m_pSection;
	BOOL			m_bForceUpdate;
	CBitmap			m_bmThumb;
	CString			m_sThumb;			// Loaded thumbnail file path or URL
	BOOL			m_bRedraw;

	CLibraryList*	GetViewSelection() const;

	void	DrawText(CDC* pDC, int nX, int nY, LPCTSTR pszText, RECT* pRect = NULL, int nMaxWidth = -1);

	void	OnRun();

	afx_msg void OnPaint();
	afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnTimer(UINT_PTR nIDEvent);

	DECLARE_MESSAGE_MAP()
};
