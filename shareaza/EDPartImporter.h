#pragma once

#include "ThreadImpl.h"


class CEDPartImporter : public CThreadImpl
{
public:
	CEDPartImporter();
	virtual ~CEDPartImporter();

	void	AddFolder(LPCTSTR pszFolder);
	void	Start(CEdit* pCtrl);
	void	Stop();

protected:
	CListCompat< CString >	m_pFolders;
	CEdit*	m_pTextCtrl;
	int		m_nCount;

	void	ImportFolder(LPCTSTR pszPath);
	BOOL	ImportFile(LPCTSTR pszPath, LPCTSTR pszFile);
	void	Message(UINT nMessageID, ...);
	void	OnRun();
};
