#include "StdAfx.h"
#include "UVLoop.h"

CUVLoop UVLoop;
CUVWakeup UVWakeup;

CUVLoop::CUVLoop() :
	m_loop{},
	m_async{},
	m_thread(nullptr),
	m_hReady(NULL),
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

	m_hReady = CreateEvent( NULL, TRUE, FALSE, NULL );
	if ( ! m_hReady )
		return false;

	m_bReady.store( false );
	m_bRunning.store( true );

	if ( uv_thread_create( &m_thread, ThreadThunk, this ) != 0 )
	{
		m_bRunning.store( false );
		CloseHandle( m_hReady );
		m_hReady = NULL;
		return false;
	}

	WaitForSingleObject( m_hReady, INFINITE );
	CloseHandle( m_hReady );
	m_hReady = NULL;

	return m_bReady.load();
}

void CUVLoop::Stop()
{
	if ( ! m_bRunning.exchange( false ) )
		return;

	Post( [ this ]() { uv_stop( &m_loop ); } );

	uv_thread_t self = uv_thread_self();
	if ( ! uv_thread_equal( &m_thread, &self ) )
		uv_thread_join( &m_thread );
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

void CUVLoop::Post(std::function<void()> fn)
{
	{
		std::lock_guard< std::mutex > oLock( m_queueSection );
		m_queue.push_back( std::move( fn ) );
	}
	Wakeup();
}

void CUVLoop::RunInLoop(std::function<void()> fn)
{
	if ( IsLoopThread() )
	{
		fn();
		return;
	}

	HANDLE hDone = CreateEvent( NULL, TRUE, FALSE, NULL );
	if ( ! hDone )
		return;

	Post( [ fn = std::move( fn ), hDone ]()
	{
		fn();
		SetEvent( hDone );
	} );

	if ( WaitForSingleObject( hDone, 5000 ) == WAIT_TIMEOUT )
		wprintf( L"WARNING: CUVLoop::RunInLoop timed out.\n" );
	CloseHandle( hDone );
}

void CUVLoop::DrainQueue()
{
	std::deque< std::function<void()> > queue;
	{
		std::lock_guard< std::mutex > oLock( m_queueSection );
		queue.swap( m_queue );
	}

	while ( ! queue.empty() )
	{
		auto fn = std::move( queue.front() );
		queue.pop_front();
		fn();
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
		if ( m_hReady ) SetEvent( m_hReady );
		m_bRunning.store( false );
		return;
	}

	m_async.data = this;
	if ( uv_async_init( &m_loop, &m_async, OnAsync ) != 0 )
	{
		uv_loop_close( &m_loop );
		if ( m_hReady ) SetEvent( m_hReady );
		m_bRunning.store( false );
		return;
	}

	m_bReady.store( true );
	if ( m_hReady ) SetEvent( m_hReady );

	uv_run( &m_loop, UV_RUN_DEFAULT );

	// Force-close any handles left behind by late shutdown, then drain close callbacks.
	uv_walk( &m_loop, []( uv_handle_t* handle, void* )
	{
		if ( ! uv_is_closing( handle ) )
			uv_close( handle, NULL );
	}, NULL );
	uv_run( &m_loop, UV_RUN_DEFAULT );

	m_bReady.store( false );
	uv_loop_close( &m_loop );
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

void CUVWakeup::Watch(SOCKET hSocket, HANDLE hWakeup, int nEvents)
{
	if ( hSocket == INVALID_SOCKET || ! UVLoop.IsRunning() )
		return;

	if ( UVLoop.IsLoopThread() )
	{
		WatchOnLoop( hSocket, hWakeup, nEvents );
	}
	else
	{
		UVLoop.Post( [ this, hSocket, hWakeup, nEvents ]()
		{
			WatchOnLoop( hSocket, hWakeup, nEvents );
		} );
	}
}

void CUVWakeup::Unwatch(SOCKET hSocket)
{
	if ( hSocket == INVALID_SOCKET || ! UVLoop.IsRunning() )
		return;

	if ( UVLoop.IsLoopThread() )
	{
		UnwatchOnLoop( hSocket );
	}
	else
	{
		UVLoop.Post( [ this, hSocket ]()
		{
			UnwatchOnLoop( hSocket );
		} );
	}
}

void CUVWakeup::Clear()
{
	if ( UVLoop.IsRunning() )
	{
		UVLoop.RunInLoop( [ this ]()
		{
			for ( auto& [hSocket, entry] : m_entries )
			{
				uv_poll_stop( entry.poll );
				entry.poll->data = NULL;
				uv_close( reinterpret_cast< uv_handle_t* >( entry.poll ), OnClosed );
			}
			m_entries.clear();
		} );
	}
	else
	{
		// Loop already stopped: handles were force-closed; release their wrappers.
		for ( auto& [hSocket, entry] : m_entries )
			delete entry.poll;
		m_entries.clear();
	}
}

void CUVWakeup::WatchOnLoop(SOCKET hSocket, HANDLE hWakeup, int nEvents)
{
	if ( ! UVLoop.IsRunning() )
		return;

	auto it = m_entries.find( hSocket );
	if ( it != m_entries.end() )
	{
		it->second.hWakeup = hWakeup;
		it->second.nEvents = nEvents;
		uv_poll_start( it->second.poll, nEvents, OnPoll );
		return;
	}

	u_long uNonBlocking = 1;
	ioctlsocket( hSocket, FIONBIO, &uNonBlocking );

	uv_poll_t* poll = new uv_poll_t();
	if ( uv_poll_init_socket( UVLoop.GetLoop(), poll, hSocket ) != 0 )
	{
		delete poll;
		return;
	}

	Entry entry{ hSocket, hWakeup, nEvents, poll };
	auto inserted = m_entries.emplace( hSocket, entry );
	// std::unordered_map node references remain stable across rehashing.
	poll->data = &inserted.first->second;
	uv_poll_start( poll, nEvents, OnPoll );
}

void CUVWakeup::UnwatchOnLoop(SOCKET hSocket)
{
	auto it = m_entries.find( hSocket );
	if ( it == m_entries.end() )
		return;

	uv_poll_t* poll = it->second.poll;
	m_entries.erase( it );
	poll->data = NULL;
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

	if ( entry->hWakeup )
		SetEvent( entry->hWakeup );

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
