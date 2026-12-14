#include "StdAfx.h"
#include "Shareaza.h"
#include "UIHost.h"


namespace
{

class CNullUIHost : public CUIHost
{
public:
	virtual CWnd* CreatePreviewWindow(CDownloadWithExtras* /*pDownload*/, DWORD /*nIndex*/)
	{
		return NULL;
	}

	virtual CWnd* CreateDownloadMonitor(CDownload* /*pDownload*/)
	{
		return NULL;
	}

	virtual CUIProgress* CreateProgressWindow(LPCTSTR /*pszTitle*/, LPCTSTR /*pszAction*/,
		LPCTSTR /*pszEvent*/, int /*nEventMax*/, LPCTSTR /*pszSubEvent*/, int /*nSubEventMax*/)
	{
		return NULL;
	}

	virtual bool PlayMediaFile(LPCTSTR /*pszFile*/, bool /*bVideo*/)
	{
		return false;
	}

	virtual bool EnqueueMediaFile(LPCTSTR /*pszFile*/)
	{
		return false;
	}

	virtual void ShowHelp(LPCTSTR pszTopic)
	{
		theApp.Message( MSG_DEBUG, _T("UI help request: %s"), pszTopic );
	}

	virtual int SelectFilePart(const CStringArray& /*pNames*/, const CArray<int, int>& /*pIndexes*/)
	{
		return -1;
	}

	virtual CHostBrowser* FindHostBrowser(const Hashes::Guid& /*oGUID*/, const SOCKADDR_IN& /*pHost*/)
	{
		return NULL;
	}

	virtual BOOL OnPush(const Hashes::Guid& /*oGUID*/, CConnection* /*pConnection*/)
	{
		return FALSE;
	}

	virtual BOOL OnQueryHits(const CQueryHit* /*pHits*/)
	{
		return FALSE;
	}
};


CNullUIHost	g_oNullUIHost;
CUIHost*	g_pUIHost = NULL;

}


CUIHost* GetUIHost()
{
	return g_pUIHost ? g_pUIHost : &g_oNullUIHost;
}

void SetUIHost(CUIHost* pHost)
{
	g_pUIHost = pHost;
}
