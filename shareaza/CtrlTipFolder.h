#pragma once

#include "CtrlCoolTip.h"


class CFolderTipCtrl : public CCoolTipCtrl
{
	DECLARE_DYNAMIC(CFolderTipCtrl)

public:
	CFolderTipCtrl();
	virtual ~CFolderTipCtrl();

	void Show(CLibraryFolder* pContext, HWND hAltWnd = NULL)
	{
		bool bChanged = ( pContext != m_pLibraryFolder );
		m_pLibraryFolder = pContext;
		m_hAltWnd = hAltWnd;
		ShowImpl( bChanged );
	}

protected:
	CLibraryFolder* m_pLibraryFolder;
	CString		m_sName;
	CString		m_sPath;
	CString		m_sFilesTitle;
	CString		m_sFiles;
	CString		m_sVolumeTitle;
	CString		m_sVolume;
	CString		m_sFreeTitle;
	CString		m_sFree;
	CString		m_sPercentage;
	int			m_nKeyWidth;

	virtual BOOL OnPrepare();
	virtual void OnCalcSize(CDC* pDC);
	virtual void OnPaint(CDC* pDC);

	DECLARE_MESSAGE_MAP()
};
