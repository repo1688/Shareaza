#include "StdAfx.h"
#include "Shareaza.h"
#include "ShareazaThread.h"

inline void SetThreadName(uint32_t dwThreadID, const char* szThreadName)
{
#ifdef _DEBUG
	if ( ::IsDebuggerPresent() )
	{
		struct
		{
			uint32_t dwType;		// must be 0x1000
			const char* szName;		// pointer to name (in user addr space)
			uint32_t dwThreadID;	// thread ID (-1=caller thread)
			uint32_t dwFlags;		// reserved for future use, must be zero
		} info =
		{
			0x1000,
			szThreadName,
			dwThreadID,
			0
		};
		RaiseException( MS_VC_EXCEPTION, 0,
			sizeof( info ) / sizeof( ULONG_PTR ), (ULONG_PTR*)&info );
	}
#endif
	(void)dwThreadID;
	(void)szThreadName;
}

struct RazaThreadRecord
{
	HANDLE		hThread;
	uint32_t*	pnOwnerThreadID;
	const char*	pszName;
};

static std::mutex g_oThreadMapSection;
static std::unordered_map< uint32_t, RazaThreadRecord > g_oThreadMap;

struct RazaThreadStartParam
{
	RAZA_THREAD_PROC	pfnProc;
	LPVOID				pParam;
	HANDLE				hThread;
	uint32_t			nThreadID;
	uint32_t*			pnOwnerThreadID;
};

static void RazaRemove(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	if ( it != g_oThreadMap.end() )
	{
		TRACE( L"Removing '%hs' thread (0x%x). Count: %d\n",
			( it->second.pszName ? it->second.pszName : "unnamed" ), nThreadID, (int32_t)g_oThreadMap.size() );
		g_oThreadMap.erase( it );
	}
}

static UINT __stdcall RazaThreadEntry(LPVOID pParam)
{
	RazaThreadStartParam* pStart = static_cast< RazaThreadStartParam* >( pParam );
	RAZA_THREAD_PROC pfnProc = pStart->pfnProc;
	LPVOID pContext = pStart->pParam;
	HANDLE hThread = pStart->hThread;
	uint32_t nThreadID = pStart->nThreadID;
	delete pStart;

	UINT ret = pfnProc( pContext );

	// 宿主对象先于线程销毁时，DetachThread 已清空注册表里的回写指针
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it != g_oThreadMap.end() && it->second.pnOwnerThreadID != NULL )
			*it->second.pnOwnerThreadID = 0;
	}
	RazaRemove( nThreadID );

	if ( hThread != NULL )
		::CloseHandle( hThread );
	return ret;
}

HANDLE RazaBeginThread(const char* pszName, RAZA_THREAD_PROC pfnThreadProc, LPVOID pParam,
	int32_t nPriority, UINT nStackSize, uint32_t dwCreateFlags, LPSECURITY_ATTRIBUTES lpSecurityAttrs, uint32_t* pnThreadID)
{
	RazaThreadStartParam* pStart = new RazaThreadStartParam;
	pStart->pfnProc = pfnThreadProc;
	pStart->pParam = pParam;
	pStart->hThread = NULL;
	pStart->nThreadID = 0;
	pStart->pnOwnerThreadID = pnThreadID;

	HANDLE hThread = (HANDLE)_beginthreadex( lpSecurityAttrs, nStackSize, RazaThreadEntry, pStart,
		dwCreateFlags | CREATE_SUSPENDED, &pStart->nThreadID );

	if ( hThread == NULL )
	{
		delete pStart;
		if ( pnThreadID )
			*pnThreadID = 0;
		return NULL;
	}

	pStart->hThread = hThread;
	uint32_t nThreadID = (uint32_t)pStart->nThreadID;
	if ( pnThreadID )
		*pnThreadID = nThreadID;

	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		assert( g_oThreadMap.find( nThreadID ) == g_oThreadMap.end() );
		RazaThreadRecord rec = { hThread, pnThreadID, pszName };
		g_oThreadMap[ nThreadID ] = rec;
		if ( pszName )
			SetThreadName( nThreadID, pszName );
		TRACE( L"Creating '%hs' thread (0x%x). Count: %d\n",
			( pszName ? pszName : "unnamed" ), nThreadID, (int32_t)g_oThreadMap.size() );
	}

	Verify( ::SetThreadPriority( hThread, nPriority ) );

	if ( ! ( dwCreateFlags & CREATE_SUSPENDED ) )
		Verify( ::ResumeThread( hThread ) != (uint32_t)-1 );

	return hThread;
}

bool RazaIsThreadAlive(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return false;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	return ( g_oThreadMap.find( nThreadID ) != g_oThreadMap.end() );
}

void RazaDetachThread(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	if ( it != g_oThreadMap.end() )
		it->second.pnOwnerThreadID = NULL;
}

bool RazaSetThreadPriority(uint32_t nThreadID, int32_t nPriority)
{
	if ( ! nThreadID )
		return false;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	return ( it != g_oThreadMap.end() && ::SetThreadPriority( it->second.hThread, nPriority ) != FALSE );
}

HANDLE RazaGetThreadHandle(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return NULL;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	return ( it != g_oThreadMap.end() ? it->second.hThread : NULL );
}

void RazaDeleteThread(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return;

	HANDLE hThread = NULL;
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it == g_oThreadMap.end() )
			return;
		hThread = it->second.hThread;
		g_oThreadMap.erase( it );
	}
	if ( hThread != NULL )
		::CloseHandle( hThread );
}

void RazaCloseThread(uint32_t nThreadID, uint32_t dwTimeout)
{
	if ( HANDLE hThread = RazaGetThreadHandle( nThreadID ) )
	{
		uint32_t dwExitCode;
		while ( GetExitCodeThread( hThread, (LPDWORD)&dwExitCode ) && dwExitCode == STILL_ACTIVE )
		{
			if ( ! RazaIsThreadAlive( nThreadID ) )
				return;

			::SetThreadPriority( hThread, THREAD_PRIORITY_NORMAL );

			uint32_t res = WaitForSingleObject( hThread, dwTimeout );
			if ( res != WAIT_TIMEOUT )
				break;

			// 超时后不强杀线程：TerminateThread 可能恰好在线程持有全局 std::mutex 时
			// 中断它，导致后续保存/清理阶段永久死锁。无界面进程在 wmain 末尾直接
			// ExitProcess 回收所有句柄与内存，因此放弃等待即可。
			TRACE( L"WARNING: Thread (0x%x) did not exit within %u ms; leaving it to process exit.\n", nThreadID, dwTimeout );
			break;
		}
	}

	RazaRemove( nThreadID );
}
