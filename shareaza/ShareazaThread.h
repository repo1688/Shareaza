#pragma once


#ifdef _DEBUG
	#define MS_VC_EXCEPTION	0x406D1388
	#define ALMOST_INFINITE	INFINITE
#else
	#define ALMOST_INFINITE	20000
#endif


class CRazaThread : public CWinThread
{
	DECLARE_DYNAMIC(CRazaThread)

public:
	CRazaThread(AFX_THREADPROC pfnThreadProc = NULL, LPVOID pParam = NULL);
	virtual ~CRazaThread();

	virtual HANDLE CreateThread(LPCSTR pszName, int nPriority, DWORD dwCreateFlags, UINT nStackSize, LPSECURITY_ATTRIBUTES lpSecurityAttrs, DWORD* pnThreadID);
	virtual BOOL InitInstance();
	virtual int Run();

	static void Add(CRazaThread* pThread, LPCSTR pszName);
	static void Remove(DWORD nThreadID);
	static bool IsThreadAlive(DWORD nThreadID);
	static bool SetThreadPriority(DWORD nThreadID, int nPriority);
	static HANDLE GetHandle(DWORD nThreadID);
	static void DeleteThread(DWORD nThreadID);
	static void DetachThread(DWORD nThreadID);
	static HANDLE BeginThread(LPCSTR pszName, AFX_THREADPROC pfnThreadProc,
							  LPVOID pParam, int nPriority = THREAD_PRIORITY_NORMAL, UINT nStackSize = 0,
							  DWORD dwCreateFlags = 0, LPSECURITY_ATTRIBUTES lpSecurityAttrs = NULL, DWORD* pnThreadID = NULL);
	static void CloseThread(DWORD nThreadID, DWORD dwTimeout = ALMOST_INFINITE);

protected:
	typedef struct
	{
		CRazaThread*	pThread;	// Thread object
		LPCSTR			pszName;	// Thread name
	} CThreadTag;

	typedef CMap< DWORD, DWORD, CThreadTag, const CThreadTag& > CThreadMap;

	static CCriticalSection	m_ThreadMapSection;	// Guarding of m_ThreadMap
	static CThreadMap		m_ThreadMap;		// Map of running threads
	AFX_THREADPROC			m_pfnThreadProcExt;
	LPDWORD					m_pnOwnerThreadID;

private:
	CRazaThread(const CRazaThread&);
	CRazaThread& operator=(const CRazaThread&);
};
