#include "StdAfx.h"
#include "Shareaza.h"
#include "ShareazaThread.h"

// Unified C++20 thread registry. The same implementation runs on Windows and
// Unix: no OS-specific thread API, no _beginthreadex, no Win32 handles.

struct RazaThreadRecord
{
	std::thread			oThread;
	std::thread::id		nStdID{};
	uint32_t*			pnOwnerThreadID = nullptr;
	const char*			pszName = nullptr;
	std::shared_future< void > oFinished;
};

static std::mutex g_oThreadMapSection;
static std::unordered_map< uint32_t, std::unique_ptr< RazaThreadRecord > > g_oThreadMap;
static std::atomic< uint32_t > g_nNextThreadID{ 1 };

uint32_t RazaCurrentThreadId()
{
	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	const auto nSelf = std::this_thread::get_id();
	for ( const auto& oEntry : g_oThreadMap )
		if ( oEntry.second->nStdID == nSelf )
			return oEntry.first;
	return 0;
}

static void RazaRemove(uint32_t nThreadID)
{
	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	if ( it != g_oThreadMap.end() )
	{
		TRACE( L"Removing '%hs' thread (0x%x). Count: %d\n",
			( it->second->pszName ? it->second->pszName : "unnamed" ),
			nThreadID, (int32_t)g_oThreadMap.size() );
		g_oThreadMap.erase( it );
	}
}

static UINT RazaThreadEntry(uint32_t nThreadID, RAZA_THREAD_PROC pfnProc,
	LPVOID pContext, const char* pszName, std::shared_ptr< std::promise< void > > pDone)
{
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it != g_oThreadMap.end() )
			it->second->nStdID = std::this_thread::get_id();
	}

	UINT ret = 0;
	try
	{
		ret = pfnProc( pContext );
	}
	catch ( ... )
	{
		// A worker thread must never let an exception escape std::thread.
	}

	// 宿主对象先于线程销毁时，DetachThread 已清空注册表里的回写指针
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it != g_oThreadMap.end() )
		{
			if ( it->second->pnOwnerThreadID != nullptr )
				*it->second->pnOwnerThreadID = 0;
			if ( pszName )
				(void)pszName;
		}
	}
	pDone->set_value();
	return ret;
}

HANDLE RazaBeginThread(const char* pszName, RAZA_THREAD_PROC pfnThreadProc, LPVOID pParam,
	int32_t nPriority, UINT nStackSize, uint32_t dwCreateFlags, void* lpSecurityAttrs, uint32_t* pnThreadID)
{
	(void)nPriority;
	(void)nStackSize;
	(void)dwCreateFlags;
	(void)lpSecurityAttrs;

	uint32_t nThreadID = g_nNextThreadID.fetch_add( 1, std::memory_order_relaxed );
	auto pDone = std::make_shared< std::promise< void > >();
	auto pRec = std::make_unique< RazaThreadRecord >();
	pRec->pnOwnerThreadID = pnThreadID;
	pRec->pszName = pszName;
	pRec->oFinished = pDone->get_future().share();

	std::thread oThread( RazaThreadEntry, nThreadID, pfnThreadProc, pParam, pszName, pDone );
	pRec->oThread = std::move( oThread );

	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		g_oThreadMap[ nThreadID ] = std::move( pRec );
	}
	if ( pnThreadID )
		*pnThreadID = nThreadID;

	TRACE( L"Creating '%hs' thread (0x%x). Count: %d\n",
		( pszName ? pszName : "unnamed" ), nThreadID, (int32_t)g_oThreadMap.size() );
	return reinterpret_cast< HANDLE >( static_cast< uintptr_t >( nThreadID ) );
}

bool RazaIsThreadAlive(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return false;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	return ( it != g_oThreadMap.end() &&
		it->second->oFinished.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready );
}

void RazaDetachThread(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return;

	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	auto it = g_oThreadMap.find( nThreadID );
	if ( it != g_oThreadMap.end() )
		it->second->pnOwnerThreadID = nullptr;
}

bool RazaSetThreadPriority(uint32_t nThreadID, int32_t nPriority)
{
	(void)nPriority;
	return RazaIsThreadAlive( nThreadID );
}

HANDLE RazaGetThreadHandle(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return NULL;
	std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
	return ( g_oThreadMap.find( nThreadID ) != g_oThreadMap.end()
		? reinterpret_cast< HANDLE >( static_cast< uintptr_t >( nThreadID ) ) : NULL );
}

void RazaDeleteThread(uint32_t nThreadID)
{
	if ( ! nThreadID )
		return;

	std::unique_ptr< RazaThreadRecord > pRec;
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it == g_oThreadMap.end() )
			return;
		pRec = std::move( it->second );
		g_oThreadMap.erase( it );
	}
	if ( pRec->oThread.joinable() )
	{
		if ( pRec->oFinished.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready )
			pRec->oThread.join();
		else
			pRec->oThread.detach();
	}
}

void RazaCloseThread(uint32_t nThreadID, uint32_t dwTimeout)
{
	std::unique_ptr< RazaThreadRecord > pRec;
	{
		std::lock_guard< std::mutex > oLock( g_oThreadMapSection );
		auto it = g_oThreadMap.find( nThreadID );
		if ( it == g_oThreadMap.end() )
			return;
		pRec = std::move( it->second );
		g_oThreadMap.erase( it );
	}

	if ( pRec->oFinished.wait_for( std::chrono::milliseconds( dwTimeout ) ) == std::future_status::ready )
	{
		if ( pRec->oThread.joinable() )
			pRec->oThread.join();
		return;
	}

	// 超时后不强杀线程：离开锁并 detach，让线程随进程退出自行结束，
	// 避免在持有全局 std::mutex 时中断导致后续清理阶段死锁。
	TRACE( L"WARNING: Thread (0x%x) did not exit within %u ms; leaving it to process exit.\n",
		nThreadID, dwTimeout );
	if ( pRec->oThread.joinable() )
		pRec->oThread.detach();
}
