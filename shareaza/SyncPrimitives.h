//! \file       SyncPrimitives.h
//! \brief      MFC 移除阶段 3.1：原生 Win32 同步原语，替代 MFC 的 CCriticalSection/CMutex/CEvent/CSingleLock/CSyncObject。
//!
//! 语义与被替换的 MFC 类逐项对齐（见 docs/mfc-thread-message-pump-audit.md F12/F15）：
//! - CRazaCriticalSection：包装 CRITICAL_SECTION（递归锁），Lock(DWORD) 忽略超时——与 MFC 行为一致；
//! - CRazaMutex：包装内核互斥体（递归、可超时），等待语义与 MFC CMutex 一致（WAIT_ABANDONED 视为失败）；
//! - CRazaEvent：包装内核事件，必须保持真实 HANDLE：m_pWakeup 是 UVWakeup（libuv uv_poll_t）的通知目标，
//!   且 ThreadImpl/LibraryBuilder 依赖隐式 operator HANDLE 与公有 m_hObject 成员；
//! - CRazaSingleLock：镜像 MFC CSingleLock 的 Lock/Unlock/析构解锁语义。
//! 注意：MFC 头尚未移除，故使用 CRaza* 前缀避免与 afxmt.h 中的类名冲突。

#pragma once

#ifndef INFINITE
	#define INFINITE 0xFFFFFFFF
#endif

class CRazaSyncObject
{
public:
	CRazaSyncObject() : m_hObject( NULL ) { }
	explicit CRazaSyncObject( HANDLE hObject ) : m_hObject( hObject ) { }
	virtual ~CRazaSyncObject() { }

	virtual BOOL Lock( uint32_t dwTimeout = INFINITE ) = 0;
	virtual BOOL Unlock() = 0;

#ifdef _DEBUG
	// 替代经 MFC CObject 继承获得的 AssertValid，供 assert( (&syncObj) != NULL ) 使用
	virtual void AssertValid() const { }
#endif

	operator HANDLE() const throw() { return m_hObject; }

	HANDLE m_hObject;	// 内核句柄（CRITICAL_SECTION 派生类中为 NULL）

private:
	CRazaSyncObject(const CRazaSyncObject&);
	CRazaSyncObject& operator=(const CRazaSyncObject&);
};

class CRazaCriticalSection : public CRazaSyncObject
{
public:
	CRazaCriticalSection()
	{
		(void)::InitializeCriticalSectionAndSpinCount( &m_sect, 400 );
	}

	virtual ~CRazaCriticalSection()
	{
		::DeleteCriticalSection( &m_sect );
	}

	virtual BOOL Lock( uint32_t /*dwTimeout*/ = INFINITE )
	{
		// 与 MFC CCriticalSection::Lock(DWORD) 一致：EnterCriticalSection 无超时，参数被忽略
		::EnterCriticalSection( &m_sect );
		return TRUE;
	}

	virtual BOOL Unlock()
	{
		::LeaveCriticalSection( &m_sect );
		return TRUE;
	}

private:
	CRITICAL_SECTION m_sect;

	CRazaCriticalSection(const CRazaCriticalSection&);
	CRazaCriticalSection& operator=(const CRazaCriticalSection&);
};

class CRazaMutex : public CRazaSyncObject
{
public:
	CRazaMutex( BOOL bInitiallyOwn = FALSE, const wchar_t* lpszName = NULL,
		LPSECURITY_ATTRIBUTES lpsaAttribute = NULL )
		: CRazaSyncObject( ::CreateMutex( lpsaAttribute, bInitiallyOwn, lpszName ) )
	{
	}

	virtual ~CRazaMutex()
	{
		if ( m_hObject != NULL )
			::CloseHandle( m_hObject );
	}

	virtual BOOL Lock( uint32_t dwTimeout = INFINITE )
	{
		// 与 MFC CSyncObject::Lock 一致：WAIT_ABANDONED 视为失败
		return ( ::WaitForSingleObject( m_hObject, dwTimeout ) == WAIT_OBJECT_0 );
	}

	virtual BOOL Unlock()
	{
		return ( ::ReleaseMutex( m_hObject ) != FALSE );
	}

private:
	CRazaMutex(const CRazaMutex&);
	CRazaMutex& operator=(const CRazaMutex&);
};

class CRazaEvent : public CRazaSyncObject
{
public:
	CRazaEvent( BOOL bInitiallyOwn = FALSE, BOOL bManualReset = FALSE,
		const wchar_t* lpszName = NULL, LPSECURITY_ATTRIBUTES lpsaAttribute = NULL )
		: CRazaSyncObject( ::CreateEvent( lpsaAttribute, bManualReset, bInitiallyOwn, lpszName ) )
	{
	}

	virtual ~CRazaEvent()
	{
		if ( m_hObject != NULL )
			::CloseHandle( m_hObject );
	}

	virtual BOOL Lock( uint32_t dwTimeout = INFINITE )
	{
		return ( ::WaitForSingleObject( m_hObject, dwTimeout ) == WAIT_OBJECT_0 );
	}

	virtual BOOL Unlock()
	{
		return TRUE;	// 事件无需解锁（与 MFC CEvent::Unlock 一致）
	}

	BOOL SetEvent() throw()  { return ( ::SetEvent( m_hObject )   != FALSE ); }
	BOOL ResetEvent() throw(){ return ( ::ResetEvent( m_hObject ) != FALSE ); }
	BOOL PulseEvent() throw(){ return ( ::PulseEvent( m_hObject ) != FALSE ); }

private:
	CRazaEvent(const CRazaEvent&);
	CRazaEvent& operator=(const CRazaEvent&);
};

class CRazaSingleLock
{
public:
	explicit CRazaSingleLock( CRazaSyncObject* pObject, BOOL bInitialLock = FALSE )
		: m_pObject( pObject )
		, m_bAcquired( FALSE )
	{
		assert( m_pObject != NULL );
		if ( m_pObject != NULL && bInitialLock )
			Lock( INFINITE );
	}

	~CRazaSingleLock()
	{
		Unlock();
	}

	BOOL Lock( uint32_t dwTimeout = INFINITE )
	{
		assert( m_pObject != NULL );
		if ( m_pObject != NULL && ! m_bAcquired )
			m_bAcquired = m_pObject->Lock( dwTimeout );
		return m_bAcquired;
	}

	BOOL Unlock()
	{
		if ( m_pObject != NULL && m_bAcquired )
			m_bAcquired = ! m_pObject->Unlock();
		return ! m_bAcquired;
	}

	BOOL IsLocked() const throw() { return m_bAcquired; }

private:
	CRazaSyncObject*	m_pObject;
	BOOL				m_bAcquired;

	CRazaSingleLock(const CRazaSingleLock&);
	CRazaSingleLock& operator=(const CRazaSingleLock&);
};
