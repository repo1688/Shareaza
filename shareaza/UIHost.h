#pragma once

#include "Hashes.hpp"


class CWnd;
class CDownload;
class CDownloadWithExtras;
class CHostBrowser;
class CConnection;
class CQueryHit;


// 进度显示抽象：核心代码只依赖该接口，界面层负责创建真实窗口。
class CUIProgress
{
public:
	virtual ~CUIProgress() {}

	virtual void SetSubActionText(LPCTSTR pszText) = 0;
	virtual void StepSubEvent(int nStep) = 0;
	virtual void SetEventPos(int nPos) = 0;
	virtual void UpdateDisplay() = 0;
};


// 核心与界面之间的回调边界。无界面实现时所有方法保持静默。
class CUIHost
{
public:
	virtual ~CUIHost() {}

	virtual CWnd* CreatePreviewWindow(CDownloadWithExtras* pDownload, DWORD nIndex) = 0;
	virtual CWnd* CreateDownloadMonitor(CDownload* pDownload) = 0;

	virtual CUIProgress* CreateProgressWindow(LPCTSTR pszTitle, LPCTSTR pszAction,
		LPCTSTR pszEvent, int nEventMax, LPCTSTR pszSubEvent, int nSubEventMax) = 0;

	virtual bool PlayMediaFile(LPCTSTR pszFile, bool bVideo) = 0;
	virtual bool EnqueueMediaFile(LPCTSTR pszFile) = 0;

	virtual void ShowHelp(LPCTSTR pszTopic) = 0;

	virtual int SelectFilePart(const CStringArray& pNames, const CArray<int, int>& pIndexes) = 0;

	virtual CHostBrowser* FindHostBrowser(const Hashes::Guid& oGUID, const SOCKADDR_IN& pHost) = 0;

	// 把推送连接交给界面中仍存在的窗口（原窗口遍历分发已下沉到核心接口）
	virtual BOOL OnPush(const Hashes::Guid& oGUID, CConnection* pConnection) = 0;

	// 把查询命中交给搜索窗口，返回 TRUE 表示已被某个窗口接收
	virtual BOOL OnQueryHits(const CQueryHit* pHits) = 0;
};


CUIHost* GetUIHost();
void SetUIHost(CUIHost* pHost);
