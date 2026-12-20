#pragma once

#include "WizardSheet.h"


class CPackagePage : public CWizardPage
{
public:
	CPackagePage();
	
	DECLARE_DYNCREATE(CPackagePage)
	
	enum { IDD = IDD_PACKAGE_PAGE };

	CButton		m_wndRemove;
	CListCtrl	m_wndList;
	HIMAGELIST	m_hImageList;

	virtual BOOL OnSetActive();
	virtual LRESULT OnWizardBack();
	virtual LRESULT OnWizardNext();
	virtual void OnReset();

protected:
	void	AddFile(LPCTSTR pszFile);
	void	AddFolder(LPCTSTR pszPath, int32_t nRecursive);

	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	virtual BOOL OnInitDialog();

	afx_msg void OnItemChangedFileList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnAddFolder();
	afx_msg void OnAddFile();
	afx_msg void OnRemoveFile();

	DECLARE_MESSAGE_MAP()
};
