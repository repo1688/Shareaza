//! \file       StdAfx.h
//! \brief      Standard header for prcompiled header feature.
//!
//! Includes MFC header files. Contains several global definitions.

#pragma once

// Set "1" for release and "0" for alpha, beta, etc. daily builds
#ifndef RELEASE_BUILD
	#define RELEASE_BUILD 1
#endif

//
// Configuration
//

#if 1
#pragma warning ( disable : 4548 )
#pragma warning ( disable : 4619 )	// #pragma warning : there is no warning number

// Warnings that are normally ON by default
#pragma warning ( disable : 4350 )	// (Level 1)	behavior change: 'member1' called instead of 'member2'
#pragma warning ( disable : 4351 )	// (Level 1)	new behavior: elements of array 'array' will be default initialized

#pragma warning ( disable : 4347 )	// (Level 4)	behavior change: 'function template' is called instead of 'function'
#pragma warning ( disable : 4512 )	// (Level 4)	'class' : assignment operator could not be generated

// Warnings that are normally OFF by default (enabled by using /Wall)
#pragma warning ( disable : 4264 )	// (Level 1)	'virtual_function' : no override available for virtual member function from base 'class'; function is hidden
#pragma warning ( disable : 4555 )	// (Level 1)	expression has no effect; expected expression with side-effect
#pragma warning ( disable : 4711 )	// (Level 1)	function 'function' selected for inline expansion

#pragma warning ( disable : 4191 )	// (Level 3)	'operator/operation' : unsafe conversion from 'type of expression' to 'type required'
#pragma warning ( disable : 4640 )	// (Level 3)	'instance' : construction of local static object is not thread-safe
#pragma warning ( disable : 4738 )	// (Level 3)	storing 32-bit float result in memory, possible loss of performance

#pragma warning ( disable : 4061 )	// (Level 4)	enumerator 'identifier' in switch of enum 'enumeration' is not explicitly handled by a case label
#pragma warning ( disable : 4263 )	// (Level 4)	'function' : member function does not override any base class virtual member function
#pragma warning ( disable : 4266 )	// (Level 4)	'function' : no override available for virtual member function from base 'type'; function is hidden
#pragma warning ( disable : 4365 )	// (Level 4)	'action' : conversion from 'type_1' to 'type_2', signed/unsigned mismatch
#pragma warning ( disable : 4514 )	// (Level 4)	'function' : unreferenced inline function has been removed
#pragma warning ( disable : 4571 )	// (Level 4)	Informational: catch(...) semantics changed since Visual C++ 7.1; structured exceptions (SEH) are no longer caught
#pragma warning ( disable : 4625 )	// (Level 4)	'derived class' : copy constructor could not be generated because a base class copy constructor is inaccessible
#pragma warning ( disable : 4626 )	// (Level 4)	'derived class' : assignment operator could not be generated because a base class assignment operator is inaccessible
#pragma warning ( disable : 4710 )	// (Level 4)	'function' : function not inlined
#pragma warning ( disable : 4820 )	// (Level 4)	'bytes' bytes padding added after construct 'member_name'

#if _MSC_VER >= 1900 // VS 2015
#pragma warning ( disable : 5026 )	// (Level 4)	'derived class' : move constructor was implicitly defined as deleted because a base class move constructor is inaccessible or deleted
#pragma warning ( disable : 5027 )	// (Level 4)	'derived class' : move assignment operator was implicitly defined as deleted because a base class move assignment operator is inaccessible or deleted
#endif

#endif

#include "targetver.h"					// Setup versioning for windows SDK/DDK

#ifndef _SECURE_ATL
#define _SECURE_ATL 1
#endif

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#define SECURITY_WIN32

#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES 1		// Enable secure template overloads
#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES_COUNT 1	// Enable secure template overloads

#define BOOST_USE_WINDOWS_H
#define BOOST_DISABLE_ASSERTS
#ifndef _WIN64
#define BOOST_BIND_ENABLE_STDCALL 1
#define BOOST_MEM_FN_ENABLE_STDCALL 1
#endif

#define _ATL_NO_COM_SUPPORT					// Prevents ATL COM-related code from being compiled
#define _ATL_CSTRING_NO_CRT

#pragma warning ( push )			// Suppress Microsoft warnings

#pragma warning ( disable : 4302 )	// afxwin4.inl : 'type cast' : truncation from 'HIMAGELIST' to 'WCHAR'
#pragma warning ( disable : 4668 )	// 'symbol' is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning ( disable : 4917 )	// ocidl.h : 'symbol' a GUID can only be associated with a class, interface or namespace
#pragma warning ( disable : 4371 )	// boost : layout of class may have changed from a previous version of the compiler due to better packing of member
#pragma warning ( disable : 4987 )	// nonstandard extension used: 'throw (...)'
#pragma warning ( disable : 4996 )	// Function call with parameters that may be unsafe


//
// ATL（仅纯头文件模板；MFC 阶段 6 后不再包含任何 afx*.h）
//

#include <atlbase.h>		// CAutoPtr / CAutoVectorPtr 等（纯头文件模板）
#include <atlcoll.h>		// Collection classes（同时定义 POSITION）
#include <atlfile.h>		// Thin file classes（CAtlFile）
#include <atltime.h>		// Time classes（CTime / CTimeSpan）
#include <atltypes.h>		// CPoint / CSize / CRect（ATL 版本）

//
// WIN32
//

#include <commctrl.h>		// Common Controls（ImageList API）
#include <shellapi.h>		// ShellExecute 等 Shell API
#include <shlobj.h>			// Shell 文件夹 / 路径 API（替代 afxwin.h 传递包含）
#include <dde.h>			// DDE
#include <ddeml.h>			// DDE
#include <exdispid.h>		// Internet Explorer DISPIDs
#include <iphlpapi.h>		// IP Stack
#include <math.h>			// Math
#include <mmsystem.h>		// Multimedia
#include <msidefs.h>		// Windows Installer
#include <msiquery.h>		// Windows Installer
#include <netfw.h>			// Windows Firewall interfaces
#include <powrprof.h>		// The power policy applicator
#include <ras.h>
#include <security.h>		// For security aware components
#include <shlwapi.h>		// Windows Shell API
#include <wincrypt.h>		// Cryptographic API
#include <wininet.h>		// Internet
#include <winioctl.h>		// Sparse files support
#include <winsock2.h>		// Windows sockets V2
#include <winsvc.h>			// Services (excluded by VC_EXTRALEAN)
#include <ws2tcpip.h>
#include <ws2ipdef.h>
#include <wspiapi.h>

// Work-around for Microsoft double declaration
#define _interlockedbittestandset _ms_set
#define _interlockedbittestandreset _ms_reset
#define _interlockedbittestandset64 _ms_set64
#define _interlockedbittestandreset64 _ms_reset64
#include <intrin.h>
#undef _interlockedbittestandset
#undef _interlockedbittestandreset
#undef _interlockedbittestandset
#undef _interlockedbittestandreset

//
// STL
//

#include <algorithm>
#include <list>
#include <map>
#include <unordered_map>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <limits>
#include <format>
#include <cwctype>
#include <cwchar>

//
// Boost
//

#include <boost/array.hpp>
#include <boost/bind.hpp>
#include <boost/checked_delete.hpp>
#include <boost/ptr_container/ptr_list.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/type_traits.hpp>
#include <boost/utility.hpp>

//
// Standard headers
//

#define BZ_NO_STDIO
#include "bzlib.h"
#include "zlib.h"
#include "BufferCompression.h"

#pragma warning ( pop )

// 原 MFC afx.h 提供的参数未使用标记宏（阶段 6 后自行定义）
#ifndef UNUSED_ALWAYS
	#define UNUSED_ALWAYS(x) UNREFERENCED_PARAMETER(x)
#endif

#ifndef UNUSED
	#ifdef _DEBUG
		#define UNUSED(x) UNREFERENCED_PARAMETER(x)
	#else
		#define UNUSED(x)
	#endif
#endif

// 原 MFC 头文件（afx.h/afxcom_.h）传递包含的边界常量
#ifndef SIZE_T_MAX
	#define SIZE_T_MAX ((size_t)-1)
#endif

//
// 诊断宏：ASSERT 调用点已全部改为标准 <cassert> 的 assert()；TRACE/VERIFY/DEBUG_ONLY 仍为兼容宏
//
// assert() 由 NDEBUG 控制：Debug 求值并触发 CRT 断言，Release 完全不求值。
// VERIFY 保留自定义实现，确保 Release 下仍求值参数（如 setsockopt、RemoveKey 等副作用调用）。
//

#include <stdio.h>
#include <tchar.h>
#include <cassert>
#include <cstdint>		// int8_t/int16_t/int32_t/int64_t 及对应无符号定宽整数类型

#ifdef _DEBUG
	inline void RazaReportAssert(const wchar_t* pszExpr, const wchar_t* pszFile, int32_t nLine)
	{
		wchar_t szBuffer[2048];
		_sntprintf_s( szBuffer, _countof(szBuffer), _TRUNCATE,
			L"Assertion failed: %s\n  file: %s\n  line: %d\n", pszExpr, pszFile, nLine );
		::OutputDebugString( szBuffer );
		__debugbreak();
	}
#endif

	inline void __cdecl RazaTrace(const char* pszFormat, ...)
	{
		char szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		_vsnprintf_s( szBuffer, _countof(szBuffer), _TRUNCATE, pszFormat, pArgs );
		va_end( pArgs );
		::OutputDebugStringA( szBuffer );
	}

	inline void __cdecl RazaTrace(LPCWSTR pszFormat, ...)
	{
		WCHAR szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		_vsnwprintf_s( szBuffer, _countof(szBuffer), _TRUNCATE, pszFormat, pArgs );
		va_end( pArgs );
		::OutputDebugStringW( szBuffer );
	}

	// 替代 AfxIsValidAddress：Release 恒为 true（与 MFC 一致），Debug 用 VirtualQuery 检查
	inline bool RazaIsValidAddress(const void* pAddress, size_t nLength, bool bWrite = false)
	{
#ifdef _DEBUG
		if ( pAddress == NULL )
			return false;
		MEMORY_BASIC_INFORMATION mbi = {};
		if ( ::VirtualQuery( pAddress, &mbi, sizeof( mbi ) ) == 0 )
			return false;
		if ( mbi.State != MEM_COMMIT || mbi.Protect == PAGE_NOACCESS )
			return false;
		if ( bWrite && ! ( mbi.Protect & ( PAGE_READWRITE | PAGE_WRITECOPY |
			PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY ) ) )
			return false;
		return ( reinterpret_cast< const uint8_t* >( pAddress ) + nLength <=
			reinterpret_cast< const uint8_t* >( mbi.BaseAddress ) + mbi.RegionSize );
#else
		( void )pAddress; ( void )nLength; ( void )bWrite;
		return true;
#endif
	}

#undef TRACE
#undef ASSERT
#undef VERIFY
#undef DEBUG_ONLY

#ifdef _DEBUG
	#define TRACE				::RazaTrace
	#define VERIFY(expr)		assert( expr )
	#define DEBUG_ONLY(code)	code
#else
	#define TRACE(...)			((void)0)
	#define VERIFY(expr)		((void)(expr))
	#define DEBUG_ONLY(code)
#endif

#include "MinMax.hpp"

// MFC 移除阶段 3.1：原生同步原语（替代 afxmt.h 的 CSyncObject/CCriticalSection/CMutex/CEvent/CSingleLock）
// 注意：<cassert> 已在诊断宏块之前包含，SyncPrimitives.h 内的 assert() 可直接命中标准实现。
#include "SyncPrimitives.h"

// 去 MFC 完成阶段：标准 C++ 值异常（std::exception 派生），以值抛出、const 引用捕获。
#include "NativeException.h"

// 去 MFC 完成阶段：原生 Win32 文件封装（RAII）。
// 放在诊断宏与 SyncPrimitives 之后，使内部 assert/VERIFY 命中标准实现。
// （CArchive 归档层与全部旧二进制 Serialize 已移除，持久化统一走 tinyxml2。）
#include "NativeFile.h"

#include "augment/augment.hpp"
using augment::implicit_cast;
using augment::auto_ptr;
using augment::auto_array;

#include "../HashLib/HashLib.h"

#include "RegExpHelper.h"

// Pure Win32 GUID v4 generator (replaces COM CoCreateGuid).
// Uses CryptoAPI via advapi32, which is already linked by the project.
inline BOOL ShareazaCreateGuid(GUID* pGuid)
{
	if ( pGuid == NULL ) return FALSE;

	HCRYPTPROV hProv = 0;
	if ( ! CryptAcquireContext( &hProv, NULL, NULL, PROV_RSA_FULL,
		CRYPT_VERIFYCONTEXT | CRYPT_SILENT ) )
		return FALSE;

	BOOL bResult = CryptGenRandom( hProv, sizeof( GUID ), reinterpret_cast< uint8_t* >( pGuid ) );
	CryptReleaseContext( hProv, 0 );

	if ( ! bResult ) return FALSE;

	// Set UUID version 4 (Data3 high byte = offset 7 on little-endian)
	// and RFC 4122 variant bits (Data4[0] = offset 8)
	uint8_t* pBytes = reinterpret_cast< uint8_t* >( pGuid );
	pBytes[7] = ( pBytes[7] & 0x0F ) | 0x40;
	pBytes[8] = ( pBytes[8] & 0x3F ) | 0x80;
	return TRUE;
}

typedef std::wstring StringType;

// StringIMap typedef 已移到 CAtlMapCompat 类定义之后（line ~658）

// Phase 4: CListCompat<T> - 继承 std::list<T>，实现 MFC CList 兼容 API
// 这样 ~100 个文件残留的 POSITION API 代码（GetHeadPosition/GetNext/Find/RemoveAt 等）
// 全部不用改，同时也统一了底层容器实现为 std::list。
template<typename T>
class CListCompat : public std::list<T>
{
public:
	using Base = std::list<T>;

	// POSITION 指向链表节点元素本身（T*），与 MFC 的 POSITION 语义一致：
	// std::list 节点地址稳定，POSITION 拷贝不会因 GetNext 推进而失效。
	// 旧实现用堆分配 iterator* 且 GetNext 会 delete 它，导致 posCmp 等拷贝悬空
	// （Debug 迭代器调试下触发访问违规）。
private:
	inline typename Base::iterator ItFromPos( POSITION pos )
	{
		T* p = (T*)pos;
		return std::find_if( Base::begin(), Base::end(), [p]( T& x ) { return &x == p; } );
	}
	inline typename Base::const_iterator CItFromPos( POSITION pos ) const
	{
		const T* p = (const T*)pos;
		return std::find_if( Base::begin(), Base::end(), [p]( const T& x ) { return &x == p; } );
	}
	static inline POSITION PosFromIt( typename Base::iterator it )
	{
		return (POSITION)&(*it);
	}
	static inline POSITION PosFromIt( typename Base::const_iterator it )
	{
		return (POSITION)const_cast<T*>( &(*it) );
	}

public:
	// === POSITION 接口 ===
	inline POSITION GetHeadPosition()
	{
		return Base::empty() ? NULL : PosFromIt( Base::begin() );
	}
	inline POSITION GetHeadPosition() const
	{
		return Base::empty() ? NULL : PosFromIt( Base::cbegin() );
	}
	inline POSITION GetTailPosition()
	{
		return Base::empty() ? NULL : PosFromIt( std::prev( Base::end() ) );
	}
	inline POSITION GetTailPosition() const
	{
		return Base::empty() ? NULL : PosFromIt( std::prev( Base::cend() ) );
	}

	inline T& GetNext( POSITION& pos )
	{
		auto it = ItFromPos( pos );
		T& val = *it;
		++it;
		pos = ( it == Base::end() ) ? NULL : PosFromIt( it );
		return val;
	}
	inline const T& GetNext( POSITION& pos ) const
	{
		auto it = CItFromPos( pos );
		const T& val = *it;
		++it;
		pos = ( it == Base::cend() ) ? NULL : PosFromIt( it );
		return val;
	}

	inline T& GetPrev( POSITION& pos )
	{
		auto it = ItFromPos( pos );
		--it;
		T& val = *it;
		pos = ( it == Base::begin() ) ? NULL : PosFromIt( it );
		return val;
	}
	inline const T& GetPrev( POSITION& pos ) const
	{
		auto it = CItFromPos( pos );
		--it;
		const T& val = *it;
		pos = ( it == Base::cbegin() ) ? NULL : PosFromIt( it );
		return val;
	}

	inline T& GetAt( POSITION pos ) { return *(T*)pos; }
	inline const T& GetAt( POSITION pos ) const { return *(const T*)pos; }
	inline void SetAt( POSITION pos, const T& val ) { *(T*)pos = val; }

	// === 插入/删除 ===
	inline POSITION InsertBefore( POSITION pos, const T& val )
	{
		auto it = ItFromPos( pos );
		return PosFromIt( Base::insert( it, val ) );
	}
	inline POSITION InsertAfter( POSITION pos, const T& val )
	{
		auto it = ItFromPos( pos );
		return PosFromIt( Base::insert( std::next( it ), val ) );
	}
	inline POSITION AddHead( const T& val )
	{
		Base::push_front( val );
		return PosFromIt( Base::begin() );
	}
	inline POSITION AddTail( const T& val )
	{
		Base::push_back( val );
		return PosFromIt( std::prev( Base::end() ) );
	}
	inline T RemoveHead()
	{
		T val = Base::front();
		Base::pop_front();
		return val;
	}
	inline T RemoveTail()
	{
		T val = Base::back();
		Base::pop_back();
		return val;
	}
	inline void RemoveAt( POSITION pos )
	{
		Base::erase( ItFromPos( pos ) );
	}

	// === 查找 ===
	inline POSITION Find( const T& val )
	{
		auto it = std::find( Base::begin(), Base::end(), val );
		return it == Base::end() ? NULL : PosFromIt( it );
	}
	inline POSITION Find( const T& val ) const
	{
		auto it = std::find( Base::begin(), Base::end(), val );
		return it == Base::end() ? NULL : PosFromIt( it );
	}

	// === 首尾访问 ===
	inline T& GetHead() { return Base::front(); }
	inline const T& GetHead() const { return Base::front(); }
	inline T& GetTail() { return Base::back(); }
	inline const T& GetTail() const { return Base::back(); }
	inline INT_PTR GetCount() const { return (INT_PTR)Base::size(); }
	inline BOOL IsEmpty() const { return Base::empty(); }
	inline void RemoveAll() { Base::clear(); }
};

// ============================================================
// Phase 5: CAtlMapCompat - 继承 std::unordered_map，实现 MFC CAtlMap 兼容 API
// POSITION 遍历、SetAt/GetAt/RemoveKey/Lookup/GetCount/IsEmpty/RemoveAll
// 对于 std::wstring key 自动使用大小写不敏感 hash/equal
// ============================================================

// 辅助：大小写不敏感 hash（towlower 遍历）
struct StringHashI
{
	size_t operator()(const std::wstring& s) const
	{
		std::wstring t;
		t.reserve( s.size() );
		for ( wchar_t c : s )
			t.push_back( (wchar_t)towlower( c ) );
		return std::hash< std::wstring >()( t );
	}
};

// 辅助：大小写不敏感 equal
struct StringEqualI
{
	bool operator()(const std::wstring& a, const std::wstring& b) const
	{
		if ( a.size() != b.size() )
			return false;
		for ( size_t i = 0; i < a.size(); i ++ )
		{
			if ( towlower( a[ i ] ) != towlower( b[ i ] ) )
				return false;
		}
		return true;
	}
};

// 主模板：通用 CAtlMapCompat<K, V>，可指定自定义 Hash/Equal
template<typename K, typename V,
		 typename Hash = std::hash<K>,
		 typename Equal = std::equal_to<K>>
class CAtlMapCompat : public std::unordered_map<K, V, Hash, Equal>
{
public:
	using Base = std::unordered_map<K, V, Hash, Equal>;

	// === POSITION 接口 ===
	// POSITION 是 MFC 定义的 void*，这里存 heap-allocated iterator*

	// 返回第一个元素的 POSITION（hash map 无序，取 begin()）
	POSITION GetStartPosition() const
	{
		if (Base::empty()) return NULL;
		auto pIt = new typename Base::const_iterator(Base::begin());
		return (POSITION)pIt;
	}

	// 遍历下一个，同时返回 key 和 value
	void GetNextAssoc(POSITION& pos, K& key, V& value) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		const auto& entry = *(*pIt);
		key = entry.first;
		value = entry.second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
	}

	// 遍历下一个，只返回 value（MFC CAtlMap 风格简化版）
	V& GetNext(POSITION& pos)
	{
		auto pIt = (typename Base::iterator*)pos;
		V& val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}
	const V& GetNext(POSITION& pos) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		const V& val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}

	// 只返回 value（CAtlMap 风格）
	V GetNextValue(POSITION& pos)
	{
		auto pIt = (typename Base::iterator*)pos;
		V val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}
	V GetNextValue(POSITION& pos) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		V val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}

	// === MFC CAtlMap 风格操作 ===

	// 设置/插入键值对
	void SetAt(const K& key, const V& value)
	{
		(*this)[key] = value;
	}

	// 获取元素引用（key 必须存在）
	V& GetAt(const K& key)
	{
		return (*this)[key];
	}
	const V& GetAt(const K& key) const
	{
		return Base::at(key);
	}

	// 删除指定 key
	BOOL RemoveKey(const K& key)
	{
		return Base::erase(key) > 0;
	}

	// 查找 key，成功则 value 引用更新
	BOOL Lookup(const K& key, V& value) const
	{
		auto it = Base::find(key);
		if (it != Base::end())
		{
			value = it->second;
			return TRUE;
		}
		return FALSE;
	}

	// === 兼容 CAtlMap::GetCount() / CAtlMap::IsEmpty() / CAtlMap::RemoveAll() ===
	// 基类 std::unordered_map 已有 size/empty/clear，这里提供 MFC 风格别名
	INT_PTR GetCount() const { return (INT_PTR)Base::size(); }
	BOOL IsEmpty() const { return Base::empty(); }
	void RemoveAll() { Base::clear(); }
};

// std::wstring key 特化：自动大小写不敏感（StringHashI + StringEqualI）
template<typename V>
class CAtlMapCompat<std::wstring, V>
	: public std::unordered_map<std::wstring, V, StringHashI, StringEqualI>
{
public:
	using Base = std::unordered_map<std::wstring, V, StringHashI, StringEqualI>;

	// POSITION 接口
	POSITION GetStartPosition() const
	{
		if (Base::empty()) return NULL;
		auto pIt = new typename Base::const_iterator(Base::begin());
		return (POSITION)pIt;
	}

	void GetNextAssoc(POSITION& pos, std::wstring& key, V& value) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		const auto& entry = *(*pIt);
		key = entry.first;
		value = entry.second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
	}

	V& GetNext(POSITION& pos)
	{
		auto pIt = (typename Base::iterator*)pos;
		V& val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}
	const V& GetNext(POSITION& pos) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		const V& val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end())
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}

	// 只返回 value（CAtlMap 风格）
	V GetNextValue(POSITION& pos)
	{
		auto pIt = (typename Base::iterator*)pos;
		V val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end()) { delete pIt; pos = NULL; }
		return val;
	}
	V GetNextValue(POSITION& pos) const
	{
		auto pIt = (typename Base::const_iterator*)pos;
		V val = (*(*pIt)).second;
		++(*pIt);
		if (*pIt == Base::end()) { delete pIt; pos = NULL; }
		return val;
	}

	// MFC CAtlMap 风格操作
	void SetAt(const std::wstring& key, const V& value) { (*this)[key] = value; }
	V& GetAt(const std::wstring& key) { return (*this)[key]; }
	const V& GetAt(const std::wstring& key) const { return Base::at(key); }
	BOOL RemoveKey(const std::wstring& key) { return Base::erase(key) > 0; }
	BOOL Lookup(const std::wstring& key, V& value) const
	{
		auto it = Base::find(key);
		if (it != Base::end()) { value = it->second; return TRUE; }
		return FALSE;
	}

	// 兼容 CAtlMap::GetCount() / IsEmpty() / RemoveAll()
	INT_PTR GetCount() const { return (INT_PTR)Base::size(); }
	BOOL IsEmpty() const { return Base::empty(); }
	void RemoveAll() { Base::clear(); }
};

// Case insensitive string to string map（Phase 5: CAtlMapCompat 替代 CAtlMap）
typedef CAtlMapCompat< std::wstring, std::wstring > StringIMap;

// Phase 4: StringList/StringIList -> CListCompat
typedef CListCompat< std::wstring > StringIList;
#define StringList CListCompat<std::wstring>

#include "Hashes.hpp"

// Various string functions and classes
#include "Strings.h"

#undef IDC_HAND		// Defined in Windows.h->WinUser.h and in Resource.h

#include "Resource.h"

// 原 Shareaza.idl 中通过 cpp_quote 输出的日志级别与三态枚举，迁出以避免核心代码依赖 IDL。
typedef enum
{
	TRI_UNKNOWN = 0,
	TRI_FALSE   = 1,
	TRI_TRUE    = 2
} TRISTATE;

// Log severity (log level)
#define MSG_SEVERITY_MASK		0x000f
#define MSG_ERROR				0x0000
#define MSG_WARNING				0x0001
#define MSG_NOTICE				0x0002
#define MSG_INFO				0x0003
#define MSG_DEBUG				0x0004

// Log facility
#define MSG_FACILITY_MASK		0xff00
#define MSG_FACILITY_DEFAULT	0x0000
#define MSG_FACILITY_SEARCH		0x0100
#define MSG_FACILITY_INCOMING	0x0200
#define MSG_FACILITY_OUTGOING	0x0300

// Show message in tray also
#define MSG_TRAY				0x0010

//
// Smaller type check fix (/RTCc)
//

#ifdef _DEBUG
	#undef GetRValue
	#define GetRValue(rgb)      ((uint8_t)( (rgb)        & 0xff))
	#undef GetGValue
	#define GetGValue(rgb)      ((uint8_t)(((rgb) >>  8) & 0xff))
	#undef GetBValue
	#define GetBValue(rgb)      ((uint8_t)(((rgb) >> 16) & 0xff))
#endif

//
// 64-bit type
//

typedef uint64_t QWORD;

const QWORD SIZE_UNKNOWN = ~0ull;

#define	MAKEDWORD(a,b)	((uint32_t) (((a)) | ((uint32_t) ((b))) << 16))
#define	MAKEQWORD(a,b)	((QWORD) (((a)) | ((QWORD) ((b))) << 32))

#pragma pack( push, 1 )

typedef struct _ICONDIRENTRY
{
	uint8_t        bWidth;          // Width, in pixels, of the image
	uint8_t        bHeight;         // Height, in pixels, of the image
	uint8_t        bColorCount;     // Number of colors in image (0 if >=8bpp)
	uint8_t        bReserved;       // Reserved ( must be 0)
	uint16_t        wPlanes;         // Color Planes
	uint16_t        wBitCount;       // Bits per pixel
	uint32_t       dwBytesInRes;    // How many bytes in this resource?
	uint32_t       dwImageOffset;   // Where in the file is this image?
} ICONDIRENTRY, *LPICONDIRENTRY;

typedef struct _GRPICONDIRENTRY
{
	uint8_t   bWidth;               // Width, in pixels, of the image
	uint8_t   bHeight;              // Height, in pixels, of the image
	uint8_t   bColorCount;          // Number of colors in image (0 if >=8bpp)
	uint8_t   bReserved;            // Reserved
	uint16_t   wPlanes;              // Color Planes
	uint16_t   wBitCount;            // Bits per pixel
	uint32_t  dwBytesInRes;         // how many bytes in this resource?
	uint16_t   nID;                  // the ID
} GRPICONDIRENTRY, *LPGRPICONDIRENTRY;

typedef struct _ICONDIR
{
	uint16_t           idReserved;   // Reserved (must be 0)
	uint16_t           idType;       // Resource Type (1 for icons)
	uint16_t           idCount;      // How many images?
//	ICONDIRENTRY   idEntries[];  // An entry for each image (idCount of 'em)
} ICONDIR, *LPICONDIR;

#pragma pack( pop )

//
// Protocol IDs
//

enum PROTOCOLID
{
	PROTOCOL_ANY  = -1,
	PROTOCOL_NULL = 0,
	PROTOCOL_G1   = 1,
	PROTOCOL_G2   = 2,
	PROTOCOL_ED2K = 3,
	PROTOCOL_HTTP = 4,
	PROTOCOL_FTP  = 5,
	PROTOCOL_BT   = 6,
	PROTOCOL_KAD  = 7,
	PROTOCOL_DC   = 8,
	PROTOCOL_LAST = 9,
	PROTOCOL_SSL  = 10
};

// Protocol full names
extern const wchar_t* protocolNames[];
// Protocol short names (4 symbols max)
extern const wchar_t* protocolAbbr[];
// Protocol resource IDs (for icons)
extern const UINT protocolIDs[];
// Protocol default ports
extern const uint16_t protocolPorts[];

inline PROTOCOLID& operator++(PROTOCOLID& arg)
{
	assert( arg < PROTOCOL_LAST );
	arg = PROTOCOLID( arg + 1 );
	return arg;
}

inline PROTOCOLID& operator--(PROTOCOLID& arg)
{
	assert( arg > PROTOCOL_ANY );
	arg = PROTOCOLID( arg - 1 );
	return arg;
}

class CQuickLock
{
public:
	// MFC 移除阶段 3.1：签名从 CRazaSyncObject& 解绑，改为自有同步原语基类
	explicit CQuickLock(CRazaSyncObject& oMutex) : m_oMutex( oMutex ) { oMutex.Lock(); }
	~CQuickLock() { m_oMutex.Unlock(); }
private:
	CRazaSyncObject& m_oMutex;
	CQuickLock(const CQuickLock&);
	CQuickLock& operator=(const CQuickLock&);
	static void* operator new(std::size_t);
	static void* operator new[](std::size_t);
	static void operator delete(void*);
	static void operator delete[](void*);
	CQuickLock* operator&() const;
};

template< class T >
class CGuarded
{
public:
	explicit CGuarded() : m_oSection(), m_oValue() { }
	explicit CGuarded(const CGuarded& other) : m_oSection(), m_oValue( other ) { }
	CGuarded(const T& oValue) : m_oSection(), m_oValue( oValue ) { }
	CGuarded& operator=(const T& oValue)
	{
		CQuickLock oLock( m_oSection );
		m_oValue = oValue;
		return *this;
	}
	operator T() const
	{
		CQuickLock oLock( m_oSection );
		return m_oValue;
	}
private:
	mutable CRazaCriticalSection m_oSection;
	T m_oValue;

	CGuarded* operator&() const; // too unsafe
	CGuarded& operator=(const CGuarded&);
};

typedef boost::shared_ptr< CRazaCriticalSection > CCriticalSectionPtr;

template< typename T, typename L >
class CLocked
{
public:
	CLocked(const CLocked& pGB) :
		m_oValue( pGB.m_oValue ),
		m_oLock( pGB.m_oLock )
	{
		m_oLock->Lock();
	}

	CLocked(T oValue, L oLock) :
		m_oValue( oValue ),
		m_oLock( oLock )
	{
		m_oLock->Lock();
	}

	~CLocked()
	{
		m_oLock->Unlock();
	}
	
	operator T() const throw()
	{
		return m_oValue;
	}

	T operator->() const throw()
	{
		return m_oValue;
	}

private:
	T	m_oValue;
	L	m_oLock;

	CLocked* operator&() const;
	CLocked& operator=(const CLocked&);
};

#ifdef _DEBUG

	// Assume we already entered to this lock
	#define ASSUME_LOCK(lock) \
	if ( (lock).m_nEnterCount < 1 || (lock).m_nThreadId != (LONG)GetCurrentThreadId() ) { \
		wchar_t szAssumeBuf[1024] = {}; \
		_sntprintf_s( szAssumeBuf, _countof(szAssumeBuf), _TRUNCATE, \
			L"%hs\n\nThis code must be protected by " #lock "!", __FILE__ ); \
		::RazaReportAssert( szAssumeBuf, L"" __FILE__, __LINE__ ); }

	// Assume we already entered to this lock only once
	#define ASSUME_SINGLE_LOCK(lock) \
	if ( (lock).m_nEnterCount != 1 || (lock).m_nThreadId != (LONG)GetCurrentThreadId() ) { \
		wchar_t szAssumeBuf[1024] = {}; \
		_sntprintf_s( szAssumeBuf, _countof(szAssumeBuf), _TRUNCATE, \
			L"%hs\n\nThis code must be protected by " #lock "!", __FILE__ ); \
		::RazaReportAssert( szAssumeBuf, L"" __FILE__, __LINE__ ); }

	class CMutexEx : public CRazaMutex
	{
	public:
		CMutexEx(BOOL bInitiallyOwn = FALSE, const wchar_t* lpszName = NULL, LPSECURITY_ATTRIBUTES lpsaAttribute = NULL)
			: CRazaMutex( bInitiallyOwn, lpszName, lpsaAttribute )
			, m_nThreadId( 0 )
			, m_nEnterCount( 0 )
		{
		}

		virtual BOOL Lock(uint32_t dwTimeout = INFINITE)
		{
			if ( CRazaMutex::Lock( dwTimeout ) )
			{
				InterlockedIncrement( &m_nEnterCount );
				InterlockedCompareExchange( &m_nThreadId, (LONG)GetCurrentThreadId(), 0 );
				return TRUE;
			}
			else
				return FALSE;
		}

		virtual BOOL Unlock()
		{
			if ( m_nThreadId && InterlockedDecrement( &m_nEnterCount ) == 0 )
				InterlockedExchange( &m_nThreadId, 0 );
			return CRazaMutex::Unlock();
		}

		volatile LONG m_nThreadId;		// Owner thread
		volatile LONG m_nEnterCount;	// Re-enter counter

	private:
		CMutexEx(const CMutexEx&);
		CMutexEx& operator=(const CMutexEx&);
	};

#else	// _DEBUG

	#define ASSUME_LOCK(lock) ((void)0)
	#define ASSUME_SINGLE_LOCK(lock) ((void)0)
	typedef CRazaMutex CMutexEx;

#endif	// _DEBUG

#ifdef _DEBUG
	#define VERIFY_FILE_ACCESS(h,f) \
	{ \
		if ( ( h ) == INVALID_HANDLE_VALUE ) \
		{ \
			uint32_t err = GetLastError(); \
			wprintf( L"File error \"%s\": %s (0x%08x)", \
				(const wchar_t*)( f ), GetErrorString( err ).c_str(), err ); \
		} \
	}
#else
	#define VERIFY_FILE_ACCESS(h,f) ((void)0);
#endif

template<>
struct std::less< CLSID >
{
	inline bool operator()(const CLSID& _Left, const CLSID& _Right) const throw()
	{
		return _Left.Data1 < _Right.Data1 || ( _Left.Data1 == _Right.Data1 &&
			( _Left.Data2 < _Right.Data2 || ( _Left.Data2 == _Right.Data2 &&
			( _Left.Data3 < _Right.Data3 || ( _Left.Data3 == _Right.Data3 &&
			( memcmp( _Left.Data4, _Right.Data4, 8 ) < 0 ) ) ) ) ) );
	}
};

// 大小写不敏感字符串比较器（原 std::less<CString> 特化改为具名类型）
struct WStringCompareNoCase
{
	inline bool operator()(const std::wstring& _Left, const std::wstring& _Right) const throw()
	{
		int32_t nResult = _wcsicmp( _Left.c_str(), _Right.c_str() );
		return ( nResult < 0 );
	}
};

typedef std::set < std::wstring, WStringCompareNoCase > string_set;

#define IsIn(x,y) ((x.find((y)))!=(x.end()))

// The GetMicroCount function retrieves the number of microseconds that have elapsed
// since the application was started.
int64_t GetMicroCount();

// Produces the best hash table size for CMap::InitHashTable use
UINT GetBestHashTableSize(UINT nCount);

// Compute average of values collected by specified time
template< class T, uint32_t dwMilliseconds >
class CTimeAverage
{
public:
	CTimeAverage()
	{
	}

	inline T operator()(T Val)
	{
		// Add new value
		uint32_t dwNow = GetTickCount();
		m_Data.push_back( CAveragePair( Val, dwNow ) );

		// Remove outdated values
		while ( m_Data.size() > 1 )
		{
			if ( dwNow - (*(++m_Data.begin())).second < dwMilliseconds )
				break;
			m_Data.pop_front();
		}

		// Calculate average
		T sum = 0;
		for ( CAverageList::const_iterator i = m_Data.begin(); i != m_Data.end(); ++i )
			sum += (*i).first;
		return sum / (T)m_Data.size();
	}

protected:
	typedef std::pair< T, uint32_t > CAveragePair;
	typedef CListCompat< CAveragePair > CAverageList;
	CAverageList m_Data;

private:
	CTimeAverage(const CTimeAverage&);
	CTimeAverage* operator&() const;
	CTimeAverage& operator=(const CTimeAverage&);
};



// Widen an ASCII string (e.g. from inet_ntoa) into a wide string
inline std::wstring WideFromAscii( const char* psz )
{
	return psz ? std::wstring( psz, psz + strlen( psz ) ) : std::wstring();
}

inline bool IsFileNewerThan(const wchar_t* pszFile, const QWORD nMilliseconds)
{
	WIN32_FILE_ATTRIBUTE_DATA fd = {};
	if ( ! GetFileAttributesEx( pszFile, GetFileExInfoStandard, &fd ) )
		return false;

	FILETIME ftNow = {};
	GetSystemTimeAsFileTime( &ftNow );

	if ( ( MAKEQWORD( ftNow.dwLowDateTime, ftNow.dwHighDateTime ) -
		10000ull * nMilliseconds ) > MAKEQWORD( fd.ftLastWriteTime.dwLowDateTime,
		fd.ftLastWriteTime.dwHighDateTime ) )
		return false;

	return true;
}

inline QWORD GetFileSize(const wchar_t* pszFile)
{
	WIN32_FILE_ATTRIBUTE_DATA fd = {};
	if ( pszFile && pszFile[ 0 ] && GetFileAttributesEx( ( pszFile[ 0 ] == L'\\' ) ?
		pszFile : ( std::wstring( L"\\\\?\\" ) + pszFile ).c_str(), GetFileExInfoStandard, &fd ) )
		return MAKEQWORD( fd.nFileSizeLow, fd.nFileSizeHigh );
	else
		return SIZE_UNKNOWN;
}

// Powered version of MsgBox()
// nType				| *pnDefault
// MB_OK				| 0 - ask, 1 - IDOK
// MB_OKCANCEL			| 0 - ask, 1 - IDOK, 2 - IDCANCEL
// MB_ABORTRETRYIGNORE	| 0 - ask, 1 - IDABORT, 2 - IDRETRY, 3 - IDIGNORE
// MB_YESNOCANCEL		| 0 - ask, 1 - IDNO, 2 - IDYES, 3 - IDCANCEL
// MB_YESNO				| 0 - ask, 1 - IDNO, 2 - IDYES
// MB_RETRYCANCEL		| 0 - ask, 1 - IDRETRY, 2 - IDCANCEL
// MB_CANCELTRYCONTINUE	| 0 - ask, 1 - IDCANCEL, 2 - IDTRYAGAIN, 3 - IDCONTINUE
INT_PTR MsgBox(const wchar_t* lpszText, UINT nType = MB_OK, UINT nIDHelp = 0, uint32_t* pnDefault = NULL, uint32_t nTimer = 0);
INT_PTR MsgBox(UINT nIDPrompt, UINT nType = MB_OK, UINT nIDHelp = 0, uint32_t* pnDefault = NULL, uint32_t nTimer = 0);

#undef  _stscanf
#define _stscanf _stscanf_s	// Don't forget that %s, %c and [ requires buffer size parameter.

#define SERVERLOST(hr) \
	(((hr)==MAKE_HRESULT(SEVERITY_ERROR,FACILITY_WIN32,RPC_S_SERVER_UNAVAILABLE))||\
	((hr)==CO_E_OBJNOTCONNECTED)||\
	((hr)==RPC_E_SERVERFAULT)||\
	((hr)==RPC_E_INVALID_OBJECT))

#ifdef _UNICODE
#if defined _M_IX86
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_IA64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#else
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#endif
