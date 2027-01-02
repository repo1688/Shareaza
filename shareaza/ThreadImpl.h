

#pragma once

#include "Shareaza.h"
#include "ShareazaThread.h"


class CThreadImpl
{
public:
	CThreadImpl()
		: m_nThreadID	( 0 )
		, m_bCanceling	( false )
	{
	}

	virtual ~CThreadImpl()
	{
		RazaDetachThread( m_nThreadID );
	}

private:
	mutable std::mutex				m_oCancelMutex;
	mutable std::condition_variable		m_oCancelCond;
	bool								m_bCancelSignaled = false;
	std::mutex							m_oWakeupMutex;
	std::condition_variable				m_oWakeupCond;
	bool								m_bWakeupSignaled = false;
	uint32_t							m_nThreadID;	// Thread ID
	std::atomic<int32_t>					m_bCanceling;	// Thread is canceling

	static uint32_t ThreadStart(void * pParam)
	{
		CThreadImpl* pThis = reinterpret_cast< CThreadImpl* >( pParam );
		pThis->OnRun();
		return 0;
	}

	CThreadImpl(const CThreadImpl&);

protected:
	virtual void OnRun() = 0;

	inline bool BeginThread(const char* szName = nullptr, int32_t nPriority = 0) throw()
	{
		if ( IsThreadAlive() )
			return true;

		{
			std::lock_guard< std::mutex > oLock( m_oCancelMutex );
			m_bCancelSignaled = false;
		}
		return ( RazaBeginThread( szName, ThreadStart, this, nPriority, 0, 0, nullptr, &m_nThreadID ) != 0 );
	}

public:
	inline void CloseThread(uint32_t dwTimeout = ALMOST_INFINITE) throw()
	{
		Exit();		// Ask thread for exit
		Wakeup();	// Wakeup thread if any
		if ( ! m_bCanceling.exchange( true, std::memory_order_acq_rel ) )
		{
			if ( m_nThreadID != RazaCurrentThreadId() )
			{
				RazaCloseThread( m_nThreadID, dwTimeout );
				m_nThreadID = 0;
			}
			m_bCanceling.store( false, std::memory_order_relaxed );
		}
	}

	inline void Wait() throw()
	{
		if ( ! m_bCanceling.exchange( true, std::memory_order_acq_rel ) )
		{
			if ( m_nThreadID != RazaCurrentThreadId() )
			{
				RazaCloseThread( m_nThreadID, std::numeric_limits< uint32_t >::max() );
				m_nThreadID = 0;
			}
			m_bCanceling.store( false, std::memory_order_relaxed );
		}
	}

	inline bool Wakeup() throw()
	{
		{
			std::lock_guard< std::mutex > oLock( m_oWakeupMutex );
			m_bWakeupSignaled = true;
		}
		m_oWakeupCond.notify_all();
		return true;
	}

	inline void Doze(uint32_t dwTimeout) throw()
	{
		std::this_thread::yield();
		// 无窗口消息泵，仅等待唤醒信号或超时
		std::unique_lock< std::mutex > oLock( m_oWakeupMutex );
		m_oWakeupCond.wait_for( oLock, std::chrono::milliseconds( dwTimeout ),
			[ this ] { return m_bWakeupSignaled; } );
		m_bWakeupSignaled = false;
	}

	// Can thread continue?
	inline bool IsThreadEnabled(uint32_t dwTimeout = 0) const throw()
	{
		std::unique_lock< std::mutex > oLock( m_oCancelMutex );
		return ! m_oCancelCond.wait_for( oLock, std::chrono::milliseconds( dwTimeout ),
			[ this ] { return m_bCancelSignaled; } );
	}

	inline bool IsThreadAlive() const throw()
	{
		return RazaIsThreadAlive( m_nThreadID );
	}

	inline void Exit() throw()
	{
		{
			std::lock_guard< std::mutex > oLock( m_oCancelMutex );
			m_bCancelSignaled = true;
		}
		m_oCancelCond.notify_all();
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
