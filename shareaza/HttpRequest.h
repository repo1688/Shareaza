

#pragma once

#include "ThreadImpl.h"

class CBuffer;


class CHttpRequest : public CThreadImpl
{
// Constructions
public:
	CHttpRequest();
	virtual ~CHttpRequest();

// Operations
public:
	void		Clear();
	std::wstring		GetURL() const;
	BOOL		SetURL(const wchar_t* pszURL);
	void		AddHeader(const wchar_t* pszKey, const wchar_t* pszValue);
	void		SetPostData(LPCVOID pBody, uint32_t nBody);
	void		LimitContentLength(uint32_t nLimit);
	void		SetNotify(HWND hWnd, UINT nMsg, WPARAM wParam = 0);
	int32_t			GetStatusCode() const;
	bool		GetStatusSuccess() const;
	std::wstring		GetStatusString() const;
	std::wstring		GetHeader(const wchar_t* pszName) const;
	std::wstring		GetResponseString(UINT nCodePage = CP_UTF8) const;
	CBuffer*	GetResponseBuffer() const;
	BOOL		InflateResponse();
	bool		Execute(bool bBackground);
	BOOL		IsPending() const;
	BOOL		IsFinished() const;
	void		Cancel();
	void		EnableCookie(bool bEnable);

// Data
protected:
	HINTERNET	m_hInternet;
	std::wstring		m_sURL;
	std::wstring		m_sRequestHeaders;
	uint32_t		m_nLimit;
	int32_t			m_nStatusCode;
	std::wstring		m_sStatusString;
//	CBuffer*	m_pPost;
	CBuffer*	m_pResponse;
	StringIMap	m_pResponseHeaders;
	HWND		m_hNotifyWnd;
	UINT		m_nNotifyMsg;
	WPARAM		m_nNotifyParam;
	bool		m_bUseCookie;

	void		OnRun();

private:
	CHttpRequest(const CHttpRequest&);
	CHttpRequest& operator=(const CHttpRequest&);
};
