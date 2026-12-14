#pragma once

#include "WndPanel.h"
#include "CtrlLibraryFrame.h"

class CLibraryFile;
class CAlbumFolder;


class CLibraryWnd : public CPanelWnd
{
	DECLARE_SERIAL(CLibraryWnd)

public:
	CLibraryWnd();
	virtual ~CLibraryWnd();

	CLibraryFrame		m_wndFrame;
	DWORD				m_tLast;

	// Open Library window
	static CLibraryWnd*	GetLibraryWindow(BOOL bToggle = FALSE, BOOL bFocus = TRUE);

	BOOL	Display(const CLibraryFile* pFile);
	BOOL	Display(const CAlbumFolder* pFolder);
	BOOL	OnCollection(const CString& sPath);

protected:
	virtual void OnSkinChange();
	virtual HRESULT	GetGenericView(IGenericView** ppView);
	virtual BOOL OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo);

	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnMDIActivate(BOOL bActivate, CWnd* pActivateWnd, CWnd* pDeactivateWnd);
	afx_msg void OnTimer(UINT_PTR nIDEvent);

	DECLARE_MESSAGE_MAP()
};
