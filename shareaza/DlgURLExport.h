

#pragma once

#include "DlgSkinDialog.h"
#include "ShareazaFile.h"


class CURLExportDlg : public CSkinDialog
{
	DECLARE_DYNAMIC(CURLExportDlg)

public:
	CURLExportDlg(CWnd* pParent = NULL);

	enum { IDD = IDD_URL_EXPORT };

	void		Add(const CShareazaFile* pFile);

	static void	MakeURL(CShareazaFile pFile, CString& strLine);

protected:
	CButton			m_wndSave;
	CButton			m_wndCopy;
	CProgressCtrl	m_wndProgress;
	CComboBox		m_wndToken;
	CComboBox		m_wndPreset;
	CEdit			m_wndFormat;
	CStatic			m_wndMessage;
	CString			m_sFormat;
	CList< CShareazaFile >	m_pFiles;

	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();

	afx_msg void OnCloseUpUrlToken();
	afx_msg void OnSelChangeUrlPreset();
	afx_msg void OnKillFocusUrlPreset();
	afx_msg void OnSave();
	afx_msg void OnCopy();

	DECLARE_MESSAGE_MAP()
};
