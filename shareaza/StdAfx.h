//! \file       StdAfx.h
//! \brief      Standard header for prcompiled header feature.
//!
//! Includes MFC header files. Contains several global definitions.

#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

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

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#define SECURITY_WIN32

#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES 1		// Enable secure template overloads
#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES_COUNT 1	// Enable secure template overloads

#pragma warning ( push )			// Suppress Microsoft warnings

#pragma warning ( disable : 4302 )	// afxwin4.inl : 'type cast' : truncation from 'HIMAGELIST' to 'WCHAR'
#pragma warning ( disable : 4668 )	// 'symbol' is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning ( disable : 4917 )	// ocidl.h : 'symbol' a GUID can only be associated with a class, interface or namespace
#pragma warning ( disable : 4987 )	// nonstandard extension used: 'throw (...)'
#pragma warning ( disable : 4996 )	// Function call with parameters that may be unsafe


//
// Win32 基础类型与容器迭代句柄
//

#include <windows.h>
#include <sal.h>	// __in/__out SAL annotations (mingw needs explicit include)		// 基础 Win32 类型与宏
#ifdef __cplusplus
#ifndef __in
#define __in		// mingw sal.h skips __in/__out in C++ mode
#endif
#ifndef __out
#define __out
#endif
#endif
#include <process.h>		// _beginthreadex 等 CRT 线程函数
#include <new.h>			// _set_new_handler（原先由 atlbase.h 间接引入）

//
// WIN32
//

#include <shellapi.h>		// ShellExecute 等 Shell API
#include <shlobj.h>			// Shell 文件夹 / 路径 API（替代 afxwin.h 传递包含）
#include <winsock2.h>		// Windows sockets V2 (must precede iphlpapi.h)
#include <ws2tcpip.h>
#include <iphlpapi.h>		// IP Stack
#include <math.h>			// Math
#include <shlwapi.h>		// Windows Shell API
#include <wincrypt.h>		// Cryptographic API
#include <winioctl.h>		// Sparse files support
#include <uv.h>			// libuv native monotonic clock (uv_hrtime)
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
#include <array>
#include <iterator>
#include <list>
#include <map>
#include <unordered_map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <limits>
#include <format>
#include <cwctype>
#include <cwchar>
#include <ctime>
#include <memory>

//
// Standard headers
//

#define BZ_NO_STDIO
#include "bzlib.h"
#include "zlib.h"
#include "BufferCompression.h"

#pragma warning ( pop )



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
#include <cassert>
#include <cstdint>		// int8_t/int16_t/int32_t/int64_t 及对应无符号定宽整数类型

#ifdef _DEBUG
	inline void RazaReportAssert(const wchar_t* pszExpr, const wchar_t* pszFile, int32_t nLine)
	{
		wchar_t szBuffer[2048];
		_snwprintf_s( szBuffer, std::size(szBuffer), _TRUNCATE,
			L"Assertion failed: %s\n  file: %s\n  line: %d\n", pszExpr, pszFile, nLine );
		::OutputDebugString( szBuffer );
		__debugbreak();
	}
#endif

	inline void RazaTrace(const char* pszFormat, ...)
	{
		char szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		_vsnprintf_s( szBuffer, std::size(szBuffer), _TRUNCATE, pszFormat, pArgs );
		va_end( pArgs );
		::OutputDebugStringA( szBuffer );
	}

	inline void RazaTrace(LPCWSTR pszFormat, ...)
	{
		WCHAR szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		_vsnwprintf_s( szBuffer, std::size(szBuffer), _TRUNCATE, pszFormat, pArgs );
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

inline void Verify(bool bResult)
{
	assert( bResult );
	(void)bResult;
}

#ifdef _DEBUG
	#define TRACE				::RazaTrace
#else
	#define TRACE(...)			((void)0)
#endif

// 防止 Windows SDK 的 min/max 宏干扰 std::min / std::max
#undef min
#undef max

// MFC 移除阶段 3.1：原生同步原语（替代 afxmt.h 的 CSyncObject/CCriticalSection/CMutex/CEvent/CSingleLock）
// 注意：<cassert> 已在诊断宏块之前包含，SyncPrimitives.h 内的 assert() 可直接命中标准实现。
#include "SyncPrimitives.h"

// 去 MFC 完成阶段：标准 C++ 值异常（std::exception 派生），以值抛出、const 引用捕获。
#include "NativeException.h"

// 去 MFC 完成阶段：原生 Win32 文件封装（RAII）。
// 放在诊断宏与 SyncPrimitives 之后，使内部 assert/VERIFY 命中标准实现。
// （CArchive 归档层与全部旧二进制 Serialize 已移除，持久化统一走 tinyxml2。）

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

// Native case-insensitive string hash/equal helpers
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

// Case insensitive string to string map (native unordered_map)
typedef std::unordered_map< std::wstring, std::wstring, StringHashI, StringEqualI > StringIMap;

// Native string list
typedef std::list< std::wstring > StringIList;
#define StringList std::list<std::wstring>

#include "Hashes.hpp"

// Various string functions and classes
#include "Strings.h"

#include "Resource.h"

// 原 Shareaza.idl 中通过 cpp_quote 输出的日志级别与三态枚举，迁出以避免核心代码依赖 IDL。
typedef enum
{
	TRI_UNKNOWN = 0,
	TRI_FALSE   = 1,
	TRI_TRUE    = 2
} TRISTATE;

// Log severity (log level)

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

inline uint32_t MakeDword(uint16_t nLow, uint16_t nHigh)
{
	return (uint32_t)nLow | ((uint32_t)nHigh << 16);
}

inline QWORD MakeQword(uint32_t nLow, uint32_t nHigh)
{
	return (QWORD)nLow | ((QWORD)nHigh << 32);
}

inline uint16_t Swap16(uint16_t nValue)
{
	return (uint16_t)( ( nValue >> 8 ) | ( nValue << 8 ) );
}

inline uint32_t Swap32(uint32_t nValue)
{
	return ( ( nValue & 0x000000FFu ) << 24 ) |
		( ( nValue & 0x0000FF00u ) << 8 ) |
		( ( nValue & 0x00FF0000u ) >> 8 ) |
		( ( nValue & 0xFF000000u ) >> 24 );
}

inline QWORD Swap64(QWORD nValue)
{
	return ( ( nValue & 0x00000000000000FFull ) << 56 ) |
		( ( nValue & 0x000000000000FF00ull ) << 40 ) |
		( ( nValue & 0x0000000000FF0000ull ) << 24 ) |
		( ( nValue & 0x00000000FF000000ull ) << 8 ) |
		( ( nValue & 0x000000FF00000000ull ) >> 8 ) |
		( ( nValue & 0x0000FF0000000000ull ) >> 24 ) |
		( ( nValue & 0x00FF000000000000ull ) >> 40 ) |
		( ( nValue & 0xFF00000000000000ull ) >> 56 );
}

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
	PROTOCOL_SSL  = 10,
	PROTOCOL_FTPS = 11
};

// Protocol full names
extern const wchar_t* protocolNames[];
// Protocol short names (4 symbols max)
extern const wchar_t* protocolAbbr[];
// Protocol resource IDs (for icons)
// Protocol default ports
extern const uint16_t protocolPorts[];


class CQuickLock
{
public:
	// MFC 移除阶段 3.1：签名从 CRazaSyncObject& 解绑，改为自有同步原语基类
	explicit CQuickLock(CRazaSyncObject& oMutex) : m_oMutex( oMutex ) { oMutex.Lock(); }
	~CQuickLock() { m_oMutex.Unlock(); }
private:
	CRazaSyncObject& m_oMutex;
	CQuickLock(const CQuickLock&);
	static void* operator new(std::size_t);
	static void* operator new[](std::size_t);
	static void operator delete(void*);
	static void operator delete[](void*);
};

class CGuardedGuid
{
public:
	explicit CGuardedGuid() : m_oSection(), m_oValue() {}
	explicit CGuardedGuid(const CGuardedGuid& other) : m_oSection(), m_oValue( other.Get() ) {}
	CGuardedGuid(const Hashes::Guid& oValue) : m_oSection(), m_oValue( oValue ) {}
	CGuardedGuid& Assign(const Hashes::Guid& oValue)
	{
		CQuickLock oLock( m_oSection );
		m_oValue = oValue;
		return *this;
	}
	Hashes::Guid Get() const
	{
		CQuickLock oLock( m_oSection );
		return m_oValue;
	}
	operator Hashes::Guid() const { return Get(); }
private:
	mutable CRazaCriticalSection m_oSection;
	Hashes::Guid m_oValue;
};

class CGuardedBtGuid
{
public:
	explicit CGuardedBtGuid() : m_oSection(), m_oValue() {}
	explicit CGuardedBtGuid(const CGuardedBtGuid& other) : m_oSection(), m_oValue( other.Get() ) {}
	CGuardedBtGuid(const Hashes::BtGuid& oValue) : m_oSection(), m_oValue( oValue ) {}
	CGuardedBtGuid& Assign(const Hashes::BtGuid& oValue)
	{
		CQuickLock oLock( m_oSection );
		m_oValue = oValue;
		return *this;
	}
	Hashes::BtGuid Get() const
	{
		CQuickLock oLock( m_oSection );
		return m_oValue;
	}
	operator Hashes::BtGuid() const { return Get(); }
private:
	mutable CRazaCriticalSection m_oSection;
	Hashes::BtGuid m_oValue;
};

// Class that looks like CBuffer* but with synchronization
class CLockedBuffer
{
public:
	CLockedBuffer(const CLockedBuffer& pGB) :
		m_oValue( pGB.m_oValue ),
		m_oLock( pGB.m_oLock )
	{
		m_oLock->Lock();
	}

	CLockedBuffer(CBuffer* oValue, CRazaCriticalSection* oLock) :
		m_oValue( oValue ),
		m_oLock( oLock )
	{
		m_oLock->Lock();
	}

	~CLockedBuffer()
	{
		m_oLock->Unlock();
	}

	operator CBuffer*() const throw() { return m_oValue; }
	CBuffer* operator->() const throw() { return m_oValue; }

private:
	CBuffer* m_oValue;
	CRazaCriticalSection* m_oLock;

};

#ifdef _DEBUG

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
				m_nEnterCount.fetch_add( 1, std::memory_order_relaxed );
				LONG nExpectedThread = 0;
				m_nThreadId.compare_exchange_strong( nExpectedThread, (LONG)GetCurrentThreadId(), std::memory_order_relaxed );
				return TRUE;
			}
			else
				return FALSE;
		}

		virtual BOOL Unlock()
		{
			if ( m_nThreadId.load( std::memory_order_relaxed ) && m_nEnterCount.fetch_sub( 1, std::memory_order_acq_rel ) - 1 == 0 )
				m_nThreadId.store( 0, std::memory_order_relaxed );
			return CRazaMutex::Unlock();
		}

		std::atomic<LONG> m_nThreadId;		// Owner thread
		std::atomic<LONG> m_nEnterCount;	// Re-enter counter

	private:
		CMutexEx(const CMutexEx&);
	};

	// Assume we already entered to this lock
	inline void AssumeLock(const CMutexEx& oLock, const char* pszLock,
		const char* pszFile = __FILE__, int32_t nLine = __LINE__)
	{
		if ( oLock.m_nEnterCount.load( std::memory_order_relaxed ) < 1 ||
			oLock.m_nThreadId.load( std::memory_order_relaxed ) != (LONG)GetCurrentThreadId() )
		{
			wchar_t szAssumeBuf[1024] = {};
			_snwprintf_s( szAssumeBuf, std::size(szAssumeBuf), _TRUNCATE,
				L"%hs\n\nThis code must be protected by %hs!", pszFile, pszLock );
			std::wstring wsFile( pszFile, pszFile + strlen( pszFile ) );
			::RazaReportAssert( szAssumeBuf, wsFile.c_str(), nLine );
		}
	}

	// Assume we already entered to this lock only once
	inline void AssumeSingleLock(const CMutexEx& oLock, const char* pszLock,
		const char* pszFile = __FILE__, int32_t nLine = __LINE__)
	{
		if ( oLock.m_nEnterCount.load( std::memory_order_relaxed ) != 1 ||
			oLock.m_nThreadId.load( std::memory_order_relaxed ) != (LONG)GetCurrentThreadId() )
		{
			wchar_t szAssumeBuf[1024] = {};
			_snwprintf_s( szAssumeBuf, std::size(szAssumeBuf), _TRUNCATE,
				L"%hs\n\nThis code must be protected by %hs!", pszFile, pszLock );
			std::wstring wsFile( pszFile, pszFile + strlen( pszFile ) );
			::RazaReportAssert( szAssumeBuf, wsFile.c_str(), nLine );
		}
	}

#else	// _DEBUG

	inline void AssumeLock(const CRazaMutex&, const char*,
		const char* = NULL, int32_t = 0) {}
	inline void AssumeSingleLock(const CRazaMutex&, const char*,
		const char* = NULL, int32_t = 0) {}
	typedef CRazaMutex CMutexEx;

#endif	// _DEBUG

#ifdef _DEBUG
std::wstring GetErrorString(uint32_t dwError);

inline void VerifyFileAccess(HANDLE hFile, const wchar_t* pszFile)
{
	if ( hFile == INVALID_HANDLE_VALUE )
	{
		uint32_t err = GetLastError();
		wprintf( L"File error \"%s\": %s (0x%08x)",
			pszFile, GetErrorString( err ).c_str(), err );
	}
}
#else
inline void VerifyFileAccess(HANDLE, const wchar_t*) {}
#endif

struct WStringCompareNoCase
{
	inline bool operator()(const std::wstring& _Left, const std::wstring& _Right) const throw()
	{
		int32_t nResult = _wcsicmp( _Left.c_str(), _Right.c_str() );
		return ( nResult < 0 );
	}
};

typedef std::set < std::wstring, WStringCompareNoCase > string_set;

inline bool IsIn(const string_set& sValues, const wchar_t* pszValue)
{
	return sValues.find( pszValue ) != sValues.end();
}

// Produces the best hash table size for CMap::InitHashTable use
UINT GetBestHashTableSize(UINT nCount);

// Compute average of values collected by specified time
// Rolling 2-second average of download speed samples
class CSpeedAverage
{
public:
	CSpeedAverage() {}

	inline uint32_t operator()(uint32_t Val)
	{
		uint64_t dwNow = uv_hrtime();
		m_Data.push_back( CAveragePair( Val, dwNow ) );

		while ( m_Data.size() > 1 )
		{
			if ( dwNow - (*(++m_Data.begin())).second < 2000000000ull )
				break;
			m_Data.pop_front();
		}

		uint32_t sum = 0;
		for ( CAverageList::const_iterator i = m_Data.begin(); i != m_Data.end(); ++i )
			sum += (*i).first;
		return sum / (uint32_t)m_Data.size();
	}

protected:
	typedef std::pair< uint32_t, uint64_t > CAveragePair;
	typedef std::list< CAveragePair > CAverageList;
	CAverageList m_Data;

private:
	CSpeedAverage(const CSpeedAverage&);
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

	if ( ( MakeQword( ftNow.dwLowDateTime, ftNow.dwHighDateTime ) -
		10000ull * nMilliseconds ) > MakeQword( fd.ftLastWriteTime.dwLowDateTime,
		fd.ftLastWriteTime.dwHighDateTime ) )
		return false;

	return true;
}

inline QWORD GetFileSize(const wchar_t* pszFile)
{
	WIN32_FILE_ATTRIBUTE_DATA fd = {};
	if ( pszFile && pszFile[ 0 ] && GetFileAttributesEx( ( pszFile[ 0 ] == L'\\' ) ?
		pszFile : ( std::wstring( L"\\\\?\\" ) + pszFile ).c_str(), GetFileExInfoStandard, &fd ) )
		return MakeQword( fd.nFileSizeLow, fd.nFileSizeHigh );
	else
		return SIZE_UNKNOWN;
}

// Headless diagnostic output; never displays a modal dialog
INT_PTR MsgBox(const wchar_t* lpszText, UINT nType = MB_OK);


#if defined _M_IX86
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_IA64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#else
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
