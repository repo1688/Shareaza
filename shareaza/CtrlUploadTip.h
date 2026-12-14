#pragma once

#include "CtrlCoolTip.h"

class CUpload;
class CUploadFile;
class CUploadTransfer;
class CLineGraph;
class CGraphItem;


class CUploadTipCtrl : public CCoolTipCtrl
{
	DECLARE_DYNAMIC(CUploadTipCtrl)

public:
	CUploadTipCtrl();
	virtual ~CUploadTipCtrl();

	void Show(CUploadFile* pContext, HWND hAltWnd = NULL)
	{
		bool bChanged = ( pContext != m_pUploadFile );
		m_pUploadFile = pContext;
		m_hAltWnd = hAltWnd;
		ShowImpl( bChanged );
	}

protected:
	CUploadFile*	m_pUploadFile;
	CString			m_sAddress;
	CLineGraph*		m_pGraph;
	CGraphItem*		m_pItem;
	int				m_nHeaderWidth;
	int				m_nValueWidth;
	int				m_nHeaders;

	virtual BOOL OnPrepare();
	virtual void OnCalcSize(CDC* pDC);
	virtual void OnShow();
	virtual void OnHide();
	virtual void OnPaint(CDC* pDC);

	void DrawProgressBar(CDC* pDC, CPoint* pPoint, CUploadFile* pFile);
	void OnCalcSize(CDC* pDC, CUploadTransfer* pUpload);
	void OnPaint(CDC* pDC, CUploadTransfer* pUpload);

	afx_msg void OnTimer(UINT_PTR nIDEvent);

	DECLARE_MESSAGE_MAP()
};
