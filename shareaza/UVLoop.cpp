#include "StdAfx.h"
#include "UVLoop.h"
#include "ThreadImpl.h"

CUVLoop UVLoop;
CUVWakeup UVWakeup;

struct RunInLoopContext
{
	void (*pfn)(void*);
	void* pContext;
	std::shared_ptr< std::promise< void > > pDone;
};

CUVLoop::CUVLoop() :
	m_loop{},
	m_async{},
	m_thread{},
	m_bRunning(false),
	m_bReady(false)
{
}

CUVLoop::~CUVLoop()
{
	Stop();
}

bool CUVLoop::Start()
{
	if ( m_bRunning.load() )
		return true;

	m_bReady.store( false );
	m_bRunning.store( true );

	if ( uv_thread_create( &m_thread, ThreadThunk, this ) != 0 )
	{
		m_bRunning.store( false );
		return false;
	}

	{
		std::unique_lock< std::mutex > oLock( m_oReadyMutex );
		m_oReadyCond.wait( oLock, [ this ] { return m_bReady.load() || ! m_bRunning.load(); } );
	}

	return m_bReady.load();
}

void CUVLoop::Stop()
{
	if ( ! m_bRunning.exchange( false ) )
		return;

	Post( StopLoopThunk, this );

	uv_thread_t self = uv_thread_self();
	if ( ! uv_thread_equal( &m_thread, &self ) )
		uv_thread_join( &m_thread );
}

void CUVLoop::StopLoopThunk(void* pContext)
{
	CUVLoop* pLoop = static_cast< CUVLoop* >( pContext );
	uv_stop( &pLoop->m_loop );
}

bool CUVLoop::IsRunning() const
{
	return m_bRunning.load();
}

bool CUVLoop::IsLoopThread() const
{
	uv_thread_t self = uv_thread_self();
	return m_bRunning.load() && uv_thread_equal( &m_thread, &self );
}

uv_loop_t* CUVLoop::GetLoop()
{
	return &m_loop;
}

void CUVLoop::Wakeup()
{
	if ( m_bReady.load() )
		uv_async_send( &m_async );
}

void CUVLoop::Post(void (*pfn)(void*), void* pContext)
{
	if ( pfn == nullptr )
		return;

	UVTask task = { pfn, pContext };
	{
		std::lock_guard< std::mutex > oLock( m_queueSection );
		m_queue.push_back( task );
	}
	Wakeup();
}

void CUVLoop::RunInLoop(void (*pfn)(void*), void* pContext)
{
	if ( pfn == nullptr )
		return;

	if ( IsLoopThread() )
	{
		pfn( pContext );
		return;
	}

	auto pDone = std::make_shared< std::promise< void > >();
	std::future< void > fDone = pDone->get_future();
	RunInLoopContext oContext = { pfn, pContext, pDone };
	Post( RunInLoopThunk, &oContext );

	fDone.wait_for( std::chrono::seconds( 5 ) );
}

void CUVLoop::RunInLoopThunk(void* pContext)
{
	RunInLoopContext* pTask = static_cast< RunInLoopContext* >( pContext );
	pTask->pfn( pTask->pContext );
	pTask->pDone->set_value();
}

void CUVLoop::DrainQueue()
{
	std::deque< UVTask > queue;
	{
		std::lock_guard< std::mutex > oLock( m_queueSection );
		queue.swap( m_queue );
	}

	while ( ! queue.empty() )
	{
		UVTask task = queue.front();
		queue.pop_front();
		task.pfn( task.pContext );
	}
}

void CUVLoop::OnAsync(uv_async_t* handle)
{
	CUVLoop* pLoop = static_cast< CUVLoop* >( handle->data );
	if ( pLoop )
		pLoop->DrainQueue();
}

void CUVLoop::ThreadThunk(void* arg)
{
	static_cast< CUVLoop* >( arg )->ThreadEntry();
}

void CUVLoop::ThreadEntry()
{
	if ( uv_loop_init( &m_loop ) != 0 )
	{
		m_bRunning.store( false );
		{
			std::lock_guard< std::mutex > oLock( m_oReadyMutex );
			m_bReady.store( false );
		}
		m_oReadyCond.notify_all();
		return;
	}

	m_async.data = this;
	if ( uv_async_init( &m_loop, &m_async, OnAsync ) != 0 )
	{
		uv_loop_close( &m_loop );
		m_bRunning.store( false );
		{
			std::lock_guard< std::mutex > oLock( m_oReadyMutex );
			m_bReady.store( false );
		}
		m_oReadyCond.notify_all();
		return;
	}

	{
		std::lock_guard< std::mutex > oLock( m_oReadyMutex );
		m_bReady.store( true );
	}
	m_oReadyCond.notify_all();

	uv_run( &m_loop, UV_RUN_DEFAULT );

	// Force-close any handles left behind by late shutdown, then drain close callbacks.
	uv_walk( &m_loop, CloseHandleIfOpen, nullptr );
	uv_run( &m_loop, UV_RUN_DEFAULT );

	m_bReady.store( false );
	uv_loop_close( &m_loop );
}

void CUVLoop::CloseHandleIfOpen(uv_handle_t* handle, void* /*pContext*/)
{
	if ( ! uv_is_closing( handle ) )
		uv_close( handle, nullptr );
}

//////////////////////////////////////////////////////////////////////
// CUVWakeup: libuv socket readiness -> thread wakeup events

CUVWakeup::CUVWakeup()
{
}

CUVWakeup::~CUVWakeup()
{
	Clear();
}

struct WatchContext
{
	CUVWakeup* pOwner;
	uv_os_sock_t hSocket;
	CThreadImpl* pThread;
	int nEvents;
};

void CUVWakeup::WatchThunk(void* pContext)
{
	WatchContext* pWatch = static_cast< WatchContext* >( pContext );
	pWatch->pOwner->WatchOnLoop( pWatch->hSocket, pWatch->pThread, pWatch->nEvents );
	delete pWatch;
}

struct UnwatchContext
{
	CUVWakeup* pOwner;
	uv_os_sock_t hSocket;
};

void CUVWakeup::UnwatchThunk(void* pContext)
{
	UnwatchContext* pUnwatch = static_cast< UnwatchContext* >( pContext );
	pUnwatch->pOwner->UnwatchOnLoop( pUnwatch->hSocket );
	delete pUnwatch;
}

void CUVWakeup::ClearThunk(void* pContext)
{
	CUVWakeup* pOwner = static_cast< CUVWakeup* >( pContext );
	pOwner->ClearOnLoop();
}

void CUVWakeup::Watch(uv_os_sock_t hSocket, CThreadImpl* pThread, int nEvents)
{
	if ( hSocket == static_cast< uv_os_sock_t >( -1 ) || ! UVLoop.IsRunning() )
		return;

	if ( UVLoop.IsLoopThread() )
	{
		WatchOnLoop( hSocket, pThread, nEvents );
	}
	else
	{
		WatchContext* pContext = new WatchContext{ this, hSocket, pThread, nEvents };
		UVLoop.Post( WatchThunk, pContext );
	}
}

void CUVWakeup::Unwatch(uv_os_sock_t hSocket)
{
	if ( hSocket == static_cast< uv_os_sock_t >( -1 ) || ! UVLoop.IsRunning() )
		return;

	if ( UVLoop.IsLoopThread() )
	{
		UnwatchOnLoop( hSocket );
	}
	else
	{
		UnwatchContext* pContext = new UnwatchContext{ this, hSocket };
		UVLoop.Post( UnwatchThunk, pContext );
	}
}

void CUVWakeup::Clear()
{
	if ( UVLoop.IsRunning() )
	{
		UVLoop.RunInLoop( ClearThunk, this );
	}
	else
	{
		// Loop already stopped: handles were force-closed; release their wrappers.
		for ( auto& [hSocket, entry] : m_entries )
			delete entry.poll;
		m_entries.clear();
	}
}

void CUVWakeup::ClearOnLoop()
{
	for ( auto& [hSocket, entry] : m_entries )
	{
		uv_poll_stop( entry.poll );
		entry.poll->data = nullptr;
		uv_close( reinterpret_cast< uv_handle_t* >( entry.poll ), OnClosed );
	}
	m_entries.clear();
}

void CUVWakeup::WatchOnLoop(uv_os_sock_t hSocket, CThreadImpl* pThread, int nEvents)
{
	if ( ! UVLoop.IsRunning() )
		return;

	auto it = m_entries.find( hSocket );
	if ( it != m_entries.end() )
	{
		it->second.pThread = pThread;
		it->second.nEvents = nEvents;
		uv_poll_start( it->second.poll, nEvents, OnPoll );
		return;
	}
	RazaSetNonBlocking( hSocket );

	uv_poll_t* poll = new uv_poll_t();
	if ( uv_poll_init_socket( UVLoop.GetLoop(), poll, hSocket ) != 0 )
	{
		delete poll;
		return;
	}

	Entry entry{ hSocket, pThread, nEvents, poll };
	auto inserted = m_entries.emplace( hSocket, entry );
	// std::unordered_map node references remain stable across rehashing.
	poll->data = &inserted.first->second;
	uv_poll_start( poll, nEvents, OnPoll );
	poll = nullptr;		// Ownership handed off to m_entries and libuv
}

void CUVWakeup::UnwatchOnLoop(uv_os_sock_t hSocket)
{
	auto it = m_entries.find( hSocket );
	if ( it == m_entries.end() )
		return;

	uv_poll_t* poll = it->second.poll;
	m_entries.erase( it );
	poll->data = nullptr;
	uv_poll_stop( poll );
	uv_close( reinterpret_cast< uv_handle_t* >( poll ), OnClosed );
}

void CUVWakeup::OnPoll(uv_poll_t* handle, int status, int events)
{
	Entry* entry = static_cast< Entry* >( handle->data );
	if ( ! entry )
		return;

	if ( status < 0 )
	{
		UVWakeup.UnwatchOnLoop( entry->hSocket );
		return;
	}

	if ( entry->pThread )
		entry->pThread->Wakeup();

	// uv_poll UV_WRITABLE is level-triggered. Disarm writability after the first
	// notification so an idle writable socket cannot spin the loop; the threads'
	// Doze() timeout covers subsequent write readiness.
	if ( ( events & UV_WRITABLE ) && ( entry->nEvents & UV_WRITABLE ) )
		uv_poll_start( handle, entry->nEvents & ~UV_WRITABLE, OnPoll );
}

void CUVWakeup::OnClosed(uv_handle_t* handle)
{
	delete reinterpret_cast< uv_poll_t* >( handle );
}
