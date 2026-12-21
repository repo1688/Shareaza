

#pragma once

#include "Shareaza.h"
#include "ShareazaThread.h"


class CThreadImpl
{
public:
	CThreadImpl()
		: m_pCancel		( FALSE, TRUE )
		, m_nThreadID	( 0 )
		, m_bCanceling	( FALSE )
	{
	}

	virtual ~CThreadImpl()
	{
		CRazaThread::DetachThread( m_nThreadID );
	}

private:
	CRazaEvent			m_pCancel;		// Thread cancel event (signaled if abort requested)
	uint32_t			m_nThreadID;	// Thread ID
	CRazaEvent			m_pWakeup;		// Thread wakeup event (optional)
	volatile LONG	m_bCanceling;	// Thread is canceling

	static UINT ThreadStart(LPVOID pParam)
	{
		CThreadImpl* pThis = reinterpret_cast< CThreadImpl* >( pParam );
		pThis->OnRun();
		return 0;
	}

	CThreadImpl(const CThreadImpl&);
	CThreadImpl& operator=(const CThreadImpl&);

protected:
	virtual void OnRun() = 0;

	inline bool BeginThread(const char* szName = NULL, int32_t nPriority = THREAD_PRIORITY_NORMAL) throw()
	{
		if ( IsThreadAlive() )
			return true;

		m_pCancel.ResetEvent();	// Enable thread run
		return ( CRazaThread::BeginThread( szName, ThreadStart, this, nPriority, 0, 0, NULL, &m_nThreadID ) != NULL );
	}

public:
	inline void CloseThread(uint32_t dwTimeout = ALMOST_INFINITE) throw()
	{
		m_pCancel.SetEvent();	// Ask thread for exit
		m_pWakeup.SetEvent();	// Wakeup thread if any
		if ( ! InterlockedCompareExchange( &m_bCanceling, TRUE, FALSE ) )
		{
			if ( m_nThreadID != GetCurrentThreadId() )
			{
				CRazaThread::CloseThread( m_nThreadID, dwTimeout );
				m_nThreadID = 0;
			}
			InterlockedExchange( &m_bCanceling, FALSE );
		}
	}

	inline void Wait() throw()
	{
		if ( ! InterlockedCompareExchange( &m_bCanceling, TRUE, FALSE ) )
		{
			if ( m_nThreadID != GetCurrentThreadId() )
			{
				CRazaThread::CloseThread( m_nThreadID, INFINITE );
				m_nThreadID = 0;
			}
			InterlockedExchange( &m_bCanceling, FALSE );
		}
	}

	inline bool Wakeup() throw()
	{
		return ( m_pWakeup.SetEvent() != FALSE );
	}

	inline void Doze(uint32_t dwTimeout) throw()
	{
		SwitchToThread();
		do
		{
			SafeMessageLoop();
		}
		while( MsgWaitForMultipleObjects( 1, &m_pWakeup.m_hObject, FALSE, dwTimeout,
			QS_ALLINPUT | QS_ALLPOSTMESSAGE ) == WAIT_OBJECT_0 + 1 );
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
		return CRazaThread::IsThreadAlive( m_nThreadID );
	}

	inline void Exit() throw()
	{
		m_pCancel.SetEvent();
	}

	inline bool SetThreadPriority(int32_t nPriority) throw()
	{
		return CRazaThread::SetThreadPriority( m_nThreadID, nPriority );
	}
};
