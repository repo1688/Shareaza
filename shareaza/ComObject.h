#pragma once

#include <atomic>

// MFC 移除阶段 6：CComObject 不再继承 MFC CCmdTarget，引用计数自实现。
// 原 MFC 行为（ccmsupport/oleunk.cpp）：
//   - 构造时 m_dwRef = 1（派生类构造末尾常置 0 表示“尚无持有者”）
//   - ComAddRef → InterlockedIncrement；ComRelease → 先判 0 直接返回，
//     否则 InterlockedDecrement，减到 0 时 delete this（原 OnFinalRelease）。
// CQuerySearchPtr / CSearchPtr 等智能指针的生命周期管理不变。
class CComObject
{
public:
	ULONG ComAddRef()
	{
		return (ULONG)( m_dwRef.fetch_add( 1, std::memory_order_relaxed ) + 1 );
	}

	ULONG ComRelease()
	{
		// 与 MFC CCmdTarget::InternalRelease 一致：已为 0 时不再减为负
		if ( m_dwRef.load( std::memory_order_relaxed ) == 0 )
			return 0;
		LONG lResult = m_dwRef.fetch_sub( 1, std::memory_order_acq_rel ) - 1;
		if ( lResult == 0 )
			delete this;
		return (ULONG)lResult;
	}

	// 与 MFC CCmdTarget::m_dwRef 同语义：派生类可直接读写
	std::atomic<LONG> m_dwRef;

protected:
	CComObject() : m_dwRef( 1 ) {}
	virtual ~CComObject() {}

private:
	CComObject(const CComObject&);
};


// Non-template reference-counted smart pointer base for CComObject.
// Concrete typed wrappers (CSearchPtr, CQuerySearchPtr) derive from this.
class CComObjectPtr
{
public:
	CComObjectPtr() throw() : p( NULL ) {}
	CComObjectPtr(CComObject* p2) throw() : p( p2 ) { if ( p ) p->ComAddRef(); }
	CComObjectPtr(const CComObjectPtr& o) throw() : p( o.p ) { if ( p ) p->ComAddRef(); }
	~CComObjectPtr() throw() { Release(); }

	CComObjectPtr& operator=(const CComObjectPtr& o) throw()
	{
		if ( p != o.p )
		{
			if ( o.p ) o.p->ComAddRef();
			Attach( o.p );
		}
		return *this;
	}

	operator bool() const throw() { return ( p != NULL ); }
	bool operator!() const throw() { return ( p == NULL ); }

	void Attach(CComObject* p2) throw() { Release(); p = p2; }
	CComObject* Detach() throw() { CComObject* t = p; p = NULL; return t; }
	void Release() throw()
	{
		CComObject* t = p;
		if ( t ) { p = NULL; t->ComRelease(); }
	}

protected:
	CComObject* p;
};
