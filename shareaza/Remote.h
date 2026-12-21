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
	std::wstring				m_sHandshake;
	std::wstring				m_sRedirect;
	std::wstring				m_sHeader;
	std::wstring				m_sResponse;
	CBuffer				m_pResponse;
	StringIMap			m_pKeys;
	static CListCompat<int32_t>	m_pCookies;

// Operations
public:
	virtual BOOL	OnRun();
	virtual void	OnDropped();
	virtual BOOL	OnRead();
	virtual BOOL	OnHeadersComplete();
protected:
	std::wstring			GetKey(const wchar_t* pszName);
	BOOL			CheckCookie();
	BOOL			RemoveCookie();
	void			Prepare(const wchar_t* pszPrefix = NULL);
	void			Add(const wchar_t* pszKey, const wchar_t* pszValue);
	void			Output(const wchar_t* pszName);

// Page Handlers
protected:
	void	PageSwitch(const std::wstring& strPath);
	void	PageLogin();
	void	PageLogout();
	void	PageHome();
	void	PageSearch();
	void	PageNewSearch();
	void	PageDownloads();
	void	PageNewDownload();
	void	PageUploads();
	void	PageNetwork();
	void	PageBanner(const std::wstring& strPath);
	void	PageImage(const std::wstring& strPath);

// Utilities
protected:
	void	PageSearchHeaderColumn(int32_t nColumnID, const wchar_t* pszCaption, const wchar_t* pszAlign);
	void	PageSearchRowColumn(int32_t nColumnID, CMatchFile* pFile, const wchar_t* pszValue, const wchar_t* pszAlign = L"center");
	void	PageNetworkNetwork(int32_t nID, bool* pbConnect, const wchar_t* pszName);
};
