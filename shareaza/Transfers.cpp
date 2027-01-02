#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Datagrams.h"
#include "Handshakes.h"
#include "Network.h"
#include "UVLoop.h"
#include "Transfers.h"
#include "Transfer.h"
#include "TransferFile.h"
#include "Downloads.h"
#include "Uploads.h"
#include "EDClients.h"
#include "DCClients.h"

CTransfers Transfers;

//////////////////////////////////////////////////////////////////////
// CTransfers construction

// Native (non-lambda) UVLoop task contexts
struct StartPollContext
{
	CTransfers* pOwner;
	CTransfer* pTransfer;
	uv_os_sock_t hSocket;
	uint64_t nGen;
};

struct StopPollContext
{
	CTransfers* pOwner;
	CTransfer* pTransfer;
	uint64_t nGen;
};

struct WakeupWriterContext
{
	CTransfers* pOwner;
	CTransfer* pTransfer;
};

void CTransfers::StartUVTimerThunk(void* pContext)
{
	CTransfers* pOwner = static_cast< CTransfers* >( pContext );
	if ( ! pOwner->m_bTimerInitialized )
	{
		uv_timer_init( UVLoop.GetLoop(), &pOwner->m_uvTimer );
		pOwner->m_uvTimer.data = pOwner;
		pOwner->m_bTimerInitialized = true;
	}
	uint32_t nRest = Settings.General.MinTransfersRest;
	if ( nRest < 1 ) nRest = 1;
	if ( nRest > 100 ) nRest = 100;
	uv_timer_start( &pOwner->m_uvTimer, OnUVTimer, 0, nRest );
}

void CTransfers::StopUVTimerThunk(void* pContext)
{
	CTransfers* pOwner = static_cast< CTransfers* >( pContext );
	if ( pOwner->m_bTimerInitialized )
	{
		uv_timer_stop( &pOwner->m_uvTimer );
		uv_close( reinterpret_cast< uv_handle_t* >( &pOwner->m_uvTimer ), OnUVTimerClosed );
		pOwner->m_bTimerInitialized = false;
	}
	for ( auto& [pTransfer, poll] : pOwner->m_pPolls )
	{
		poll->data = nullptr;
		uv_poll_stop( poll );
		uv_close( reinterpret_cast< uv_handle_t* >( poll ), OnUVPollClosed );
	}
	pOwner->m_pPolls.clear();
}

void CTransfers::StartPollThunk(void* pContext)
{
	StartPollContext* pTask = static_cast< StartPollContext* >( pContext );
	pTask->pOwner->StartPoll( pTask->pTransfer, pTask->hSocket, pTask->nGen );
	delete pTask;
}

void CTransfers::StopPollThunk(void* pContext)
{
	StopPollContext* pTask = static_cast< StopPollContext* >( pContext );
	pTask->pOwner->StopPoll( pTask->pTransfer, pTask->nGen );
	delete pTask;
}

void CTransfers::WakeupWriterThunk(void* pContext)
{
	WakeupWriterContext* pTask = static_cast< WakeupWriterContext* >( pContext );
	CTransfers* pOwner = pTask->pOwner;
	CTransfer* pTransfer = pTask->pTransfer;
	delete pTask;
	std::lock_guard< decltype(pOwner->m_pSection) > oLock( pOwner->m_pSection );
	if ( std::find( pOwner->m_pList.begin(), pOwner->m_pList.end(), pTransfer ) == pOwner->m_pList.end() )
		return;
	auto it = pOwner->m_pPolls.find( pTransfer );
	if ( it != pOwner->m_pPolls.end() )
		uv_poll_start( it->second, UV_READABLE | UV_WRITABLE, OnUVPoll );
}

CTransfers::CTransfers() :
	m_bActive( false ),
	m_uvTimer{},
	m_bTimerInitialized( false ),
	m_nGen( 0 ),
	m_nLoopGen( 0 )
{
	m_uvTimer.data = this;
}

CTransfers::~CTransfers()
{
}

//////////////////////////////////////////////////////////////////////
// CTransfers list tests

intptr_t CTransfers::GetActiveCount() const
{
	return Downloads.GetCount( true ) + Uploads.GetTransferCount();
}

bool CTransfers::IsConnectedTo(const in_addr* pAddress) const
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	for ( CTransfer* pTransfer : m_pList )
	{
		if ( pTransfer->m_pHost.sin_addr.s_addr == pAddress->s_addr )
			return true;
	}

	return false;
}

bool CTransfers::IsConnectedTo(const in6_addr* pAddress) const
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	for ( CTransfer* pTransfer : m_pList )
	{
		if ( IN6_ARE_ADDR_EQUAL( &pTransfer->m_pHostIPv6.sin6_addr, pAddress ) )
			return true;
	}

	return false;
}
//////////////////////////////////////////////////////////////////////
// CTransfers libuv event loop start and stop

bool CTransfers::StartThread()
{
	if ( theApp.m_bClosing || ! UVLoop.IsRunning() )
		return false;

	if ( m_bActive.exchange( true ) )
		return true;

	if ( ! m_pTimerClosed )
	{
		m_pTimerClosed = std::make_shared< std::promise< void > >();
		m_oTimerClosedFuture = m_pTimerClosed->get_future();
	}

	UVLoop.RunInLoop( StartUVTimerThunk, this );

	return true;
}

void CTransfers::StopThread()
{
	if ( ! m_bActive.exchange( false ) )
		return;

	UVLoop.RunInLoop( StopUVTimerThunk, this );

	if ( m_oTimerClosedFuture.valid() )
		m_oTimerClosedFuture.wait_for( std::chrono::seconds( 5 ) );
	m_pTimerClosed.reset();

	Downloads.m_nComplete	= 0;
	Downloads.m_nTotal		= 0;
	Downloads.m_nTransfers	= 0;
	Downloads.m_nBandwidth	= 0;
	Uploads.m_nCount		= 0;
	Uploads.m_nBandwidth	= 0;
}

//////////////////////////////////////////////////////////////////////
// CTransfers registration

void CTransfers::Add(CTransfer* pTransfer)
{
	assert( pTransfer->IsValid() );

	StartThread();

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	assert( std::find( m_pList.begin(), m_pList.end(), pTransfer ) == m_pList.end() );
	m_pList.push_front( pTransfer );

	if ( ! UVLoop.IsRunning() || ! m_bActive.load() )
		return;

	// Sequence number assigned under m_pSection makes Add/Remove ordering on the
	// loop thread deterministic while never dereferencing pTransfer from a queue.
	const uint64_t nGen = ++m_nGen;
	const uv_os_sock_t hSocket = pTransfer->m_hSocket;

	if ( UVLoop.IsLoopThread() )
	{
		StartPoll( pTransfer, hSocket, nGen );
	}
	else
	{
		// Post (not RunInLoop) while holding m_pSection: OnUVPoll also takes this
		// lock, so a synchronous wait here could deadlock the UVLoop thread.
		UVLoop.Post( StartPollThunk, new StartPollContext{ this, pTransfer, hSocket, nGen } );
	}
}

void CTransfers::Remove(CTransfer* pTransfer)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( auto it = std::find( m_pList.begin(), m_pList.end(), pTransfer ); it != m_pList.end() )
		m_pList.erase( it );

	if ( ! UVLoop.IsRunning() )
		return;

	const uint64_t nGen = ++m_nGen;

	if ( UVLoop.IsLoopThread() )
	{
		// Stop the handle immediately: the caller may delete pTransfer right after Remove().
		StopPoll( pTransfer, nGen );
	}
	else
	{
		UVLoop.Post( StopPollThunk, new StopPollContext{ this, pTransfer, nGen } );
	}
}

//////////////////////////////////////////////////////////////////////
// CTransfers libuv poll registration (loop thread only)

void CTransfers::StartPoll(CTransfer* pTransfer, uv_os_sock_t hSocket, uint64_t nGen)
{
	// A later Remove() on another thread has already superseded this Add().
	if ( nGen <= m_nLoopGen )
		return;
	m_nLoopGen = nGen;

	if ( hSocket == static_cast< uv_os_sock_t >( -1 ) )
		return;

	// Add() posts this lambda while holding m_pSection, but the caller may
	// Remove() and delete the transfer before the loop thread runs it.
	// Re-check membership under the lock so poll->data never holds a dead object.
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		if ( std::find( m_pList.begin(), m_pList.end(), pTransfer ) == m_pList.end() )
			return;
		if ( pTransfer->m_hSocket != hSocket )
			return;
	}

	uv_poll_t* poll = new uv_poll_t();
	poll->data = pTransfer;

	if ( uv_poll_init_socket( UVLoop.GetLoop(), poll, hSocket ) == 0 )
	{
		const int nEvents = UV_READABLE | ( pTransfer->GetOutputLength() ? UV_WRITABLE : 0 );
		uv_poll_start( poll, nEvents, OnUVPoll );
		m_pPolls[ pTransfer ] = poll;
	}
	else
	{
		poll->data = nullptr;
		delete poll;
	}
}

void CTransfers::WakeupWriter(CTransfer* pTransfer)
{
	// Re-arm UV_WRITABLE when another thread queues output on a socket whose
	// writable poll was disarmed after its buffer drained.
	if ( ! UVLoop.IsRunning() )
		return;
	UVLoop.Post( WakeupWriterThunk, new WakeupWriterContext{ this, pTransfer } );
}

void CTransfers::StopPoll(CTransfer* pTransfer, uint64_t nGen)
{
	if ( nGen > m_nLoopGen )
		m_nLoopGen = nGen;

	auto it = m_pPolls.find( pTransfer );
	if ( it == m_pPolls.end() )
		return;

	uv_poll_t* poll = it->second;
	m_pPolls.erase( it );
	poll->data = nullptr;
	uv_poll_stop( poll );
	uv_close( reinterpret_cast< uv_handle_t* >( poll ), OnUVPollClosed );
}

//////////////////////////////////////////////////////////////////////
// CTransfers libuv callbacks

void CTransfers::OnUVTimer(uv_timer_t* handle)
{
	CTransfers* pSelf = static_cast< CTransfers* >( handle->data );
	if ( ! pSelf || ! pSelf->m_bActive.load() )
		return;

	uint32_t nRest = Settings.General.MinTransfersRest;
	if ( nRest < 1 ) nRest = 1;
	if ( nRest > 100 ) nRest = 100;
	uv_timer_set_repeat( handle, nRest );

	pSelf->OnTick();
}

void CTransfers::OnUVTimerClosed(uv_handle_t* /*handle*/)
{
	if ( Transfers.m_pTimerClosed )
		Transfers.m_pTimerClosed->set_value();
}

void CTransfers::OnUVPoll(uv_poll_t* handle, int status, int events)
{
	CTransfer* pTransfer = static_cast< CTransfer* >( handle->data );
	if ( ! pTransfer )
		return;

	std::lock_guard< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection );
	if ( std::find( Transfers.m_pList.begin(), Transfers.m_pList.end(), pTransfer )
		== Transfers.m_pList.end() )
		return;

	if ( status < 0 )
	{
		pTransfer->Close();
		return;
	}

	const size_t nInBefore  = pTransfer->GetInputLength();
	const size_t nOutBefore = pTransfer->GetOutputLength();
	const bool bRun = pTransfer->DoRun();

	// DoRun() may have deleted the transfer (e.g. CBTClient::Close), which
	// clears handle->data via StopPoll(). Never touch the handle or object then.
	if ( handle->data != pTransfer )
		return;

	if ( ! bRun || ( events & UV_DISCONNECT ) )
	{
		pTransfer->Close();
		return;
	}

	// Windows libuv uv_poll uses AFD_POLL_RECEIVE / AFD_POLL_SEND, both
	// level-triggered. Arm poll events only while DoRun() makes progress;
	// otherwise a throttled input window, a stalled write, or a peer disconnect
	// fires the callback ~145k times/sec and starves active transfers.
	// OnTick() re-arms disarmed sockets periodically, and WakeupWriter()
	// re-arms queued output from other threads immediately.
	const size_t nInAfter  = pTransfer->GetInputLength();
	const size_t nOutAfter = pTransfer->GetOutputLength();
	int nEvents = 0;
	if ( nInBefore != nInAfter || nOutBefore != nOutAfter )
	{
		nEvents |= UV_READABLE;
		if ( nOutAfter ) nEvents |= UV_WRITABLE;
	}
	uv_poll_start( handle, nEvents, OnUVPoll );
}

void CTransfers::OnUVPollClosed(uv_handle_t* handle)
{
	delete reinterpret_cast< uv_poll_t* >( handle );
}

//////////////////////////////////////////////////////////////////////
// CTransfers periodic tick driven by the libuv timer

void CTransfers::OnTick()
{
	if ( ! theApp.m_bLive || ! Handshakes.IsValid() || ! Datagrams.IsValid() )
	{
		RazaSleep( 0 );
		return;
	}

	EDClients.OnRun();

	if ( ! m_bActive.load() )
		return;

	DCClients.OnRun();

	if ( ! m_bActive.load() )
		return;

	Downloads.OnRun();

	if ( ! m_bActive.load() )
		return;

	Uploads.OnRun();

	// Re-arm sockets whose poll was disarmed after a zero-progress event (e.g.
	// a throttle window or a connect in progress). 20 checks/sec cannot spin
	// the loop, but guarantees no readable or writable readiness is stranded.
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		for ( auto& [pTransfer, poll] : m_pPolls )
		{
			uv_poll_start( poll, UV_READABLE | UV_WRITABLE, OnUVPoll );
		}
	}

	OnCheckExit();

	TransferFiles.CommitDeferred();
}

void CTransfers::OnCheckExit()
{
	// Quick check to avoid locking
	if ( m_pList.empty() )
	{
		std::unique_lock< decltype(m_pSection) > oLock( m_pSection, std::defer_lock );
		if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			if ( m_pList.size() == 0 &&
				Downloads.GetCount() == 0 &&
				EDClients.GetCount() == 0 &&
				DCClients.GetCount() == 0 )
			{
				m_bActive.store( false );
				if ( UVLoop.IsRunning() && m_bTimerInitialized )
					uv_timer_stop( &m_uvTimer );
			}
		}
	}

	if ( Settings.Live.AutoClose && GetActiveCount() == 0 )
	{
		Settings.Live.AutoClose = false;
		PostCoreEvent( CORE_SHUTDOWN );
	}
}
