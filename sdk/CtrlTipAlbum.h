#pragma once

#include "CtrlCoolTip.h"
#include "MetaList.h"


class CAlbumTipCtrl : public CCoolTipCtrl
{
	DECLARE_DYNAMIC(CAlbumTipCtrl)

public:
	CAlbumTipCtrl();
	virtual ~CAlbumTipCtrl();

	void Show(CAlbumFolder* pContext, HWND hAltWnd = NULL)
	{
		bool bChanged = ( pContext != m_pAlbumFolder );
		m_pAlbumFolder = pContext;
		m_hAltWnd = hAltWnd;
		ShowImpl( bChanged );
	}

protected:
	CAlbumFolder*	m_pAlbumFolder;
	CString			m_sName;
	CString			m_sType;
	CString			m_sFilesTitle;
	CString			m_sFiles;
	CString			m_sVolumeTitle;
	CString			m_sVolume;
	int				m_nIcon32;
	BOOL			m_bCollection;
	CMetaList		m_pMetadata;
	int				m_nKeyWidth;
	COLORREF		m_crLight;

	virtual BOOL OnPrepare();
	virtual void OnCalcSize(CDC* pDC);
	virtual void OnPaint(CDC* pDC);

	DECLARE_MESSAGE_MAP()
};
