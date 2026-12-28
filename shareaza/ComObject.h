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
	CComObject& operator=(const CComObject&);
};


// To prevent direct method calling of object held by CComObjectPtr
template < class T >
class _StrictCComObjectPtr : public T
{
private:
	virtual ULONG ComAddRef() = 0;
	virtual ULONG ComRelease() = 0;
};


// Smart pointer for CComObject class (like CComPtr)
template < class T >
class CComObjectPtr
{
public:
	CComObjectPtr() throw()
		: p( NULL )
	{
	}

	CComObjectPtr(T* p2) throw()
		: p( p2 )
	{
		if ( p )
			p->ComAddRef();
	}

	CComObjectPtr(const CComObjectPtr& pObjectPtr) throw()
		: p( pObjectPtr.p )
	{
		if ( p )
			p->ComAddRef();
	}

	~CComObjectPtr() throw()
	{
		Release();
	}

	CComObjectPtr& operator=(const CComObjectPtr& pObjectPtr) throw()
	{
		if ( *this != pObjectPtr )
		{
			if ( pObjectPtr.p )
				pObjectPtr.p->ComAddRef();
			Attach( pObjectPtr.p );
		}
		return *this;
	}

	operator T*() const throw()
	{
		return p;
	}

	T& operator*() const throw()
	{
		assert( p != NULL );
		return *p;
	}

	_StrictCComObjectPtr< T >* operator->() const throw()
	{
		assert( p != NULL );
		return (_StrictCComObjectPtr< T >*)p;
	}

	operator bool() const throw()
	{
		return ( p != NULL );
	}

	bool operator!() const throw()
	{
		return ( p == NULL );
	}

	bool operator<(T* pT) const throw()
	{
		return ( p < pT );
	}

	bool operator!=(T* pT) const throw()
	{
		return ! operator==( pT );
	}

	bool operator==(_In_opt_ T* pT) const throw()
	{
		return ( p == pT );
	}

	// Attach to an existing interface (does not ComAddRef)
	void Attach(T* p2) throw()
	{
		Release();
		p = p2;
	}

	// Detach the interface (does not ComRelease)
	T* Detach() throw()
	{
		T* pTemp = p;
		p = NULL;
		return pTemp;
	}

	void Release() throw()
	{
		T* pTemp = p;
		if ( pTemp )
		{
			p = NULL;
			pTemp->ComRelease();
		}
	}

private:
	T* p;
};
