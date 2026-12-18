#pragma once

#include "Buffer.h"
#include "Transfer.h"

class CMatchFile;


class CRemote : public CTransfer
{
// Construction
public:
	CRemote(CConnection* pConnection);
	virtual ~CRemote();

// Attributes
protected:
	CString				m_sHandshake;
	CString				m_sRedirect;
	CString				m_sHeader;
	CString				m_sResponse;
	CBuffer				m_pResponse;
	CStringIMap			m_pKeys;
	static CListCompat<int>	m_pCookies;

// Operations
public:
	virtual BOOL	OnRun();
	virtual void	OnDropped();
	virtual BOOL	OnRead();
	virtual BOOL	OnHeadersComplete();
protected:
	CString			GetKey(LPCTSTR pszName);
	BOOL			CheckCookie();
	BOOL			RemoveCookie();
	void			Prepare(LPCTSTR pszPrefix = NULL);
	void			Add(LPCTSTR pszKey, LPCTSTR pszValue);
	void			Output(LPCTSTR pszName);

// Page Handlers
protected:
	void	PageSwitch(const CString& strPath);
	void	PageLogin();
	void	PageLogout();
	void	PageHome();
	void	PageSearch();
	void	PageNewSearch();
	void	PageDownloads();
	void	PageNewDownload();
	void	PageUploads();
	void	PageNetwork();
	void	PageBanner(const CString& strPath);
	void	PageImage(const CString& strPath);

// Utilities
protected:
	void	PageSearchHeaderColumn(int nColumnID, LPCTSTR pszCaption, LPCTSTR pszAlign);
	void	PageSearchRowColumn(int nColumnID, CMatchFile* pFile, LPCTSTR pszValue, LPCTSTR pszAlign = _T("center"));
	void	PageNetworkNetwork(int nID, bool* pbConnect, LPCTSTR pszName);
};
