#pragma once

// 原生 Win32 线程入口与线程注册表（无 MFC 兼容类、无虚函数、无 RAII 对象）。
// 线程注册表条目存在即表示「已启动且未回收」，供 CThreadImpl 的 IsThreadAlive / DetachThread / CloseThread 使用。

#ifdef _DEBUG
	#define MS_VC_EXCEPTION	0x406D1388
	#define ALMOST_INFINITE	INFINITE
#else
	// 有界关闭：多个后台线程顺序退出时，总耗时必须小于门禁的 90s 等待上限
	#define ALMOST_INFINITE	3000
#endif

typedef UINT (*RAZA_THREAD_PROC)(LPVOID);

HANDLE RazaBeginThread(const char* pszName, RAZA_THREAD_PROC pfnThreadProc, LPVOID pParam,
	int32_t nPriority = THREAD_PRIORITY_NORMAL, UINT nStackSize = 0,
	uint32_t dwCreateFlags = 0, LPSECURITY_ATTRIBUTES lpSecurityAttrs = NULL, uint32_t* pnThreadID = NULL);
void RazaDetachThread(uint32_t nThreadID);
void RazaCloseThread(uint32_t nThreadID, uint32_t dwTimeout = ALMOST_INFINITE);
bool RazaIsThreadAlive(uint32_t nThreadID);
bool RazaSetThreadPriority(uint32_t nThreadID, int32_t nPriority);
HANDLE RazaGetThreadHandle(uint32_t nThreadID);
void RazaDeleteThread(uint32_t nThreadID);
