

#pragma once

#include "Shareaza.h"
#include "ShareazaThread.h"


class CThreadImpl
{
public:
	CThreadImpl()
		: m_pCancel		( ::CreateEvent( NULL, TRUE, FALSE, NULL ) )
		, m_pWakeup		( ::CreateEvent( NULL, FALSE, FALSE, NULL ) )
		, m_nThreadID	( 0 )
		, m_bCanceling	( FALSE )
	{
	}

	virtual ~CThreadImpl()
	{
		RazaDetachThread( m_nThreadID );
		if ( m_pCancel != NULL ) ::CloseHandle( m_pCancel );
		if ( m_pWakeup != NULL ) ::CloseHandle( m_pWakeup );
	}

private:
	HANDLE				m_pCancel;		// Thread cancel event (signaled if abort requested)
	uint32_t			m_nThreadID;	// Thread ID
	HANDLE				m_pWakeup;		// Thread wakeup event (optional)
	std::atomic<LONG>	m_bCanceling;	// Thread is canceling

	static UINT ThreadStart(LPVOID pParam)
	{
		CThreadImpl* pThis = reinterpret_cast< CThreadImpl* >( pParam );
		pThis->OnRun();
		return 0;
	}

	CThreadImpl(const CThreadImpl&);

protected:
	virtual void OnRun() = 0;

	inline bool BeginThread(const char* szName = NULL, int32_t nPriority = THREAD_PRIORITY_NORMAL) throw()
	{
		if ( IsThreadAlive() )
			return true;

		::ResetEvent( m_pCancel );	// Enable thread run
		return ( RazaBeginThread( szName, ThreadStart, this, nPriority, 0, 0, NULL, &m_nThreadID ) != NULL );
	}

public:
	inline void CloseThread(uint32_t dwTimeout = ALMOST_INFINITE) throw()
	{
		::SetEvent( m_pCancel );	// Ask thread for exit
		::SetEvent( m_pWakeup );	// Wakeup thread if any
		if ( ! m_bCanceling.exchange( TRUE, std::memory_order_acq_rel ) )
		{
			if ( m_nThreadID != GetCurrentThreadId() )
			{
				RazaCloseThread( m_nThreadID, dwTimeout );
				m_nThreadID = 0;
			}
			m_bCanceling.store( FALSE, std::memory_order_relaxed );
		}
	}

	inline void Wait() throw()
	{
		if ( ! m_bCanceling.exchange( TRUE, std::memory_order_acq_rel ) )
		{
			if ( m_nThreadID != GetCurrentThreadId() )
			{
				RazaCloseThread( m_nThreadID, INFINITE );
				m_nThreadID = 0;
			}
			m_bCanceling.store( FALSE, std::memory_order_relaxed );
		}
	}

	inline bool Wakeup() throw()
	{
		return ( ::SetEvent( m_pWakeup ) != FALSE );
	}

	inline void Doze(uint32_t dwTimeout) throw()
	{
		SwitchToThread();
		// 深度去 GUI 阶段 4：无窗口消息泵，仅等待唤醒事件或超时
		WaitForSingleObject( m_pWakeup, dwTimeout );
	}

	inline HANDLE GetWakeupEvent() const throw()
	{
		return m_pWakeup;
	}

	// Can thread continue?
	inline bool IsThreadEnabled(uint32_t dwTimeout = 0) const throw()
	{
		return ( WaitForSingleObject( m_pCancel, dwTimeout ) == WAIT_TIMEOUT );
	}

	inline bool IsThreadAlive() const throw()
	{
		return RazaIsThreadAlive( m_nThreadID );
	}

	inline void Exit() throw()
	{
		::SetEvent( m_pCancel );
	}

	inline bool SetThreadPriority(int32_t nPriority) throw()
	{
		return RazaSetThreadPriority( m_nThreadID, nPriority );
	}
};

// Composite adapter: supplies thread capability to a class that already has
// a base class, avoiding C++ multiple inheritance (single inheritance only).
class CThreadRunner : public CThreadImpl
{
public:
	CThreadRunner(void (*pfnRun)(void*), void* pContext)
		: m_pfnRun( pfnRun ), m_pContext( pContext ) {}
public:
	using CThreadImpl::BeginThread;
protected:
	virtual void OnRun() { if ( m_pfnRun ) m_pfnRun( m_pContext ); }
private:
	void (*m_pfnRun)(void*);
	void* m_pContext;
};
