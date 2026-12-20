#include "StdAfx.h"
#include "Shareaza.h"
#include "ShareazaThread.h"

inline void SetThreadName(DWORD dwThreadID, LPCSTR szThreadName)
{
#ifdef _DEBUG
	struct
	{
		DWORD dwType;		// must be 0x1000
		LPCSTR szName;		// pointer to name (in user addr space)
		DWORD dwThreadID;	// thread ID (-1=caller thread)
		DWORD dwFlags;		// reserved for future use, must be zero
	} info =
	{
		0x1000,
		szThreadName,
		dwThreadID,
		0
	};
	__try
	{
		RaiseException( MS_VC_EXCEPTION, 0,
			sizeof( info ) / sizeof( ULONG_PTR ), (ULONG_PTR*)&info );
	}
	__except( EXCEPTION_CONTINUE_EXECUTION )
	{
	}
#endif
	UNUSED(dwThreadID);
	UNUSED(szThreadName);
}


CRazaCriticalSection		CRazaThread::m_ThreadMapSection;
CRazaThread::CThreadMap	CRazaThread::m_ThreadMap;

CRazaThread::CRazaThread(CRazaThreadProc pfnThreadProc /*= NULL*/, LPVOID pParam /*= NULL*/)
	: m_pfnThreadProcExt	( pfnThreadProc )
	, m_pThreadParams		( pParam )
	, m_pnOwnerThreadID		( NULL )
	, m_hThread				( NULL )
	, m_nThreadID			( 0 )
{
}

CRazaThread::~CRazaThread()
{
	Remove( m_nThreadID );

	if ( m_hThread != NULL )
		CloseHandle( m_hThread );
}

UINT CRazaThread::ThreadEntry(LPVOID pParam)
{
	CRazaThread* pThread = static_cast< CRazaThread* >( pParam );

	// 复刻 MFC m_bAutoDelete=TRUE：过程返回后自删除（析构内 Remove 注册表条目并关闭句柄）
	int32_t ret = pThread->Run();
	delete pThread;
	return (UINT)ret;
}

HANDLE CRazaThread::CreateThread(LPCSTR pszName, int32_t nPriority, DWORD dwCreateFlags, UINT nStackSize, LPSECURITY_ATTRIBUTES lpSecurityAttrs, DWORD* pnThreadID)
{
	uint32_t nThreadId = 0;

	m_hThread = (HANDLE)_beginthreadex( lpSecurityAttrs, nStackSize, ThreadEntry, this,
		dwCreateFlags | CREATE_SUSPENDED, &nThreadId );

	if ( m_hThread != NULL )
	{
		m_nThreadID = (DWORD)nThreadId;

		if ( pnThreadID )
		{
			m_pnOwnerThreadID = pnThreadID;
			*pnThreadID = m_nThreadID;
		}

		Add( this, pszName );

		VERIFY( ::SetThreadPriority( m_hThread, nPriority ) );

		if ( ! ( dwCreateFlags & CREATE_SUSPENDED ) )
			VERIFY( ::ResumeThread( m_hThread ) != (DWORD)-1 );

		return m_hThread;
	}

	if  ( pnThreadID )
		*pnThreadID = 0;

	delete this;

	return NULL;
}

int32_t CRazaThread::Run()
{
	// 彻底去 COM 后不再自动初始化每个工作线程的 COM STA（tiers 1/2 UPnP、
	// Shell PropertyStore、ShellLink 等 COM 调用点均已移除/降级）

	int32_t ret = ( *m_pfnThreadProcExt )( m_pThreadParams );

	if ( m_pnOwnerThreadID )
	{
		*m_pnOwnerThreadID = 0;
		m_pnOwnerThreadID = NULL;
	}

	return ret;
}

void CRazaThread::Add(CRazaThread* pThread, LPCSTR pszName)
{
	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	assert( pThread->m_nThreadID );
	assert( ! IsThreadAlive( pThread->m_nThreadID ) );

	if ( pszName )
	{
		SetThreadName( pThread->m_nThreadID, pszName );
	}

	CThreadTag tag = { pThread, pszName };
	m_ThreadMap[ pThread->m_nThreadID ] = tag;

	TRACE( _T("Creating '%hs' thread (0x%x). Count: %d\n"), ( pszName ? pszName : "unnamed" ), pThread->m_nThreadID, m_ThreadMap.size() );
}

void CRazaThread::Remove(DWORD nThreadID)
{
	if ( ! nThreadID )
		return;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	CThreadTag tag;
	auto itTM = m_ThreadMap.find( nThreadID );
	if ( itTM != m_ThreadMap.end() )
	{
		tag = itTM->second;
		m_ThreadMap.erase( nThreadID );

		TRACE( _T("Removing '%hs' thread (0x%x). Count: %d\n"), ( tag.pszName ? tag.pszName : "unnamed" ), nThreadID, m_ThreadMap.size() );
	}
}

bool CRazaThread::IsThreadAlive(DWORD nThreadID)
{
	if ( ! nThreadID )
		return false;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	auto itTM = m_ThreadMap.find( nThreadID );
	return ( itTM != m_ThreadMap.end() );
}

bool CRazaThread::SetThreadPriority(DWORD nThreadID, int32_t nPriority)
{
	if ( ! nThreadID )
		return false;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	auto itTM = m_ThreadMap.find( nThreadID );
	return ( itTM != m_ThreadMap.end() && ( ::SetThreadPriority( itTM->second.pThread->m_hThread, nPriority ) != FALSE ) );
}

HANDLE CRazaThread::GetHandle(DWORD nThreadID)
{
	if ( ! nThreadID )
		return NULL;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	auto itTM = m_ThreadMap.find( nThreadID );
	return ( itTM != m_ThreadMap.end() ? itTM->second.pThread->m_hThread : NULL );
}

void CRazaThread::DeleteThread(DWORD nThreadID)
{
	if ( ! nThreadID )
		return;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	auto itTM = m_ThreadMap.find( nThreadID );
	if ( itTM != m_ThreadMap.end() )
		delete itTM->second.pThread;
}

void CRazaThread::DetachThread(DWORD nThreadID)
{
	if ( ! nThreadID )
		return;

	CRazaSingleLock oLock( &m_ThreadMapSection, TRUE );

	auto itTM = m_ThreadMap.find( nThreadID );
	if ( itTM != m_ThreadMap.end() )
		itTM->second.pThread->m_pnOwnerThreadID = NULL;
}

HANDLE CRazaThread::BeginThread(LPCSTR pszName, CRazaThreadProc pfnThreadProc, LPVOID pParam, int32_t nPriority, UINT nStackSize, DWORD dwCreateFlags, LPSECURITY_ATTRIBUTES lpSecurityAttrs, DWORD* pnThreadID)
{
	if ( CRazaThread* pThread = new CRazaThread( pfnThreadProc, pParam ) )
	{
		return pThread->CreateThread( pszName, nPriority, dwCreateFlags, nStackSize, lpSecurityAttrs, pnThreadID );
	}
	return NULL;
}

void CRazaThread::CloseThread(DWORD nThreadID, DWORD dwTimeout)
{
	__try
	{
		if ( HANDLE hThread = GetHandle( nThreadID ) )
		{
			DWORD dwExitCode;
			while ( GetExitCodeThread( hThread, &dwExitCode ) && dwExitCode == STILL_ACTIVE )
			{
				if ( ! IsThreadAlive( nThreadID ) )
					return;

				::SetThreadPriority( hThread, THREAD_PRIORITY_NORMAL );

				SafeMessageLoop();

				DWORD res = MsgWaitForMultipleObjects( 1, &hThread, FALSE, dwTimeout, QS_ALLINPUT | QS_ALLPOSTMESSAGE );
				if ( res == WAIT_OBJECT_0 + 1 )
					// Handle messages
					continue;
				else if ( res != WAIT_TIMEOUT )
					// Handle signaled state or errors
					break;
				else
				{
					// Timeout
						
					// It's a very dangerous function produces 100% unrecoverable TLS leaks/deadlocks
					if ( TerminateThread( hThread, 0 ) )
					{
						theApp.Message( MSG_DEBUG, _T("WARNING: Terminating thread (0x%x)."), nThreadID );
						TRACE( _T("WARNING: Terminating thread (0x%x).\n"), nThreadID );

						DeleteThread( nThreadID );
					}
					break;
				}
			}
		}
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		// Thread already ended
	}

	CRazaThread::Remove( nThreadID );
}
