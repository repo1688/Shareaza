#pragma once


#ifdef _DEBUG
	#define MS_VC_EXCEPTION	0x406D1388
	#define ALMOST_INFINITE	INFINITE
#else
	#define ALMOST_INFINITE	20000
#endif


// MFC 移除阶段 3.2：CRazaThread 改为 _beginthreadex 原生实现，不再继承 CWinThread。
// 必须复刻的语义（见 docs/mfc-thread-message-pump-audit.md F6/F7/F13）：
// - 线程过程包装（外部过程跳板，死代码回退分支已删除）；
// - 彻底去 COM 后已不再做 CoInitializeEx/CoUninitialize 包装；
// - 对象自释放：等价于 MFC m_bAutoDelete=TRUE——线程过程返回后 delete this（析构内 Remove 注册表条目 + CloseHandle）；
// - 全局线程注册表：「条目存在 = 已启动且未回收」，IsThreadAlive/DeleteThread/DetachThread 均以此为准；
// - CloseThread 等待循环继续泵调用者（主线程）消息（F17），超时才 TerminateThread + DeleteThread。

class CRazaThread
{
public:
	typedef UINT (__cdecl *CRazaThreadProc)(LPVOID);

	CRazaThread(CRazaThreadProc pfnThreadProc = NULL, LPVOID pParam = NULL);
	virtual ~CRazaThread();

	virtual HANDLE CreateThread(const char* pszName, int32_t nPriority, uint32_t dwCreateFlags, UINT nStackSize, LPSECURITY_ATTRIBUTES lpSecurityAttrs, uint32_t* pnThreadID);
	int32_t Run();

	static void Add(CRazaThread* pThread, const char* pszName);
	static void Remove(uint32_t nThreadID);
	static bool IsThreadAlive(uint32_t nThreadID);
	static bool SetThreadPriority(uint32_t nThreadID, int32_t nPriority);
	static HANDLE GetHandle(uint32_t nThreadID);
	static void DeleteThread(uint32_t nThreadID);
	static void DetachThread(uint32_t nThreadID);
	static HANDLE BeginThread(const char* pszName, CRazaThreadProc pfnThreadProc,
							  LPVOID pParam, int32_t nPriority = THREAD_PRIORITY_NORMAL, UINT nStackSize = 0,
							  uint32_t dwCreateFlags = 0, LPSECURITY_ATTRIBUTES lpSecurityAttrs = NULL, uint32_t* pnThreadID = NULL);
	static void CloseThread(uint32_t nThreadID, uint32_t dwTimeout = ALMOST_INFINITE);

protected:
	typedef struct
	{
		CRazaThread*	pThread;	// Thread object
		const char*			pszName;	// Thread name
	} CThreadTag;

	// Phase 3: CMap<DWORD,DWORD,CThreadTag,const CThreadTag&> → std::unordered_map
	typedef std::unordered_map< uint32_t, CThreadTag > CThreadMap;

	static CRazaCriticalSection	m_ThreadMapSection;	// Guarding of m_ThreadMap
	static CThreadMap		m_ThreadMap;		// Map of running threads
	CRazaThreadProc			m_pfnThreadProcExt;
	LPVOID					m_pThreadParams;
	uint32_t*				m_pnOwnerThreadID;
	HANDLE					m_hThread;
	uint32_t					m_nThreadID;

	static UINT __stdcall ThreadEntry(LPVOID pParam);

private:
	CRazaThread(const CRazaThread&);
	CRazaThread& operator=(const CRazaThread&);
};
