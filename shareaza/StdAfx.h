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

#if defined(_MSC_VER)
#pragma warning ( push )			// Suppress Microsoft warnings

#pragma warning ( disable : 4302 )	// afxwin4.inl : 'type cast' : truncation from 'HIMAGELIST' to 'WCHAR'
#pragma warning ( disable : 4668 )	// 'symbol' is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning ( disable : 4917 )	// ocidl.h : 'symbol' a GUID can only be associated with a class, interface or namespace
#pragma warning ( disable : 4987 )	// nonstandard extension used: 'throw (...)'
#pragma warning ( disable : 4996 )	// Function call with parameters that may be unsafe
#endif


//
// 平台原生基础头：Windows 使用 Win32 原生类型，Unix 使用 POSIX 原生类型
//

#if defined(_WIN32)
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
#include <winsock2.h>		// Windows sockets V2 (must precede iphlpapi.h)
#include <ws2tcpip.h>
#include <shlwapi.h>		// Windows Shell API
#include <ws2ipdef.h>
#else
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#endif
#include <openssl/rand.h>
#include <uv.h>			// libuv native monotonic clock (uv_hrtime)


//
// STL
//

#include <algorithm>
#include <iterator>
#include <list>
#include <map>
#include <unordered_map>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <format>
#include <cwctype>
#include <cwchar>
#include <cinttypes>
#include <ctime>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <chrono>

//
// Standard headers
//

#define BZ_NO_STDIO
#include "bzlib.h"
#include "zlib.h"
#include "BufferCompression.h"

#if defined(_MSC_VER)
#pragma warning ( pop )
#endif

// UTF-16 16-bit code-unit kernel (S2).
// Windows wchar_t is 16-bit UTF-16 and is the native Win32 ABI type, so it
// aligns with Free Pascal UnicodeString with zero transcoding; Unix wchar_t is
// 32-bit, so char16_t preserves the same UTF-16 code-unit semantics there.
#if defined(_WIN32)
using RazaChar = wchar_t;
#else
using RazaChar = char16_t;
#endif
using RazaString = std::basic_string< RazaChar >;

#if defined(_WIN32)
inline constexpr RazaChar RazaPathSep = L'\\';
inline const std::wstring RazaLongPathPrefix = L"\\\\?\\";
#else
inline constexpr RazaChar RazaPathSep = u'/';
inline const std::wstring RazaLongPathPrefix;
#endif

// Thin platform-native socket helpers (S4): Win32 on Windows, POSIX on Unix.
#if defined(_WIN32)
inline int RazaSockLastError() { return WSAGetLastError(); }
inline constexpr int RazaSockWouldBlock = WSAEWOULDBLOCK;
inline constexpr int RazaSockInProgress = WSAEINPROGRESS;
inline constexpr int RazaSockNoBufs     = WSAENOBUFS;
inline int RazaSetNonBlocking(SOCKET hSocket, bool bNonBlocking = true)
{
	u_long dwValue = bNonBlocking ? 1 : 0;
	return ioctlsocket( hSocket, FIONBIO, &dwValue );
}
inline int RazaConnect(SOCKET hSocket, const SOCKADDR* pAddr, int nAddrLen)
{
	return WSAConnect( hSocket, pAddr, nAddrLen, NULL, NULL, NULL, NULL );
}
inline int RazaSelectNfds(SOCKET) { return 0; } // Windows ignores nfds
inline int RazaSetExclusiveAddr(SOCKET hSocket)
{
	int nExclusive = 1;
	return setsockopt( hSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
		(const char*)&nExclusive, sizeof( nExclusive ) );
}
#else
inline int RazaSockLastError() { return errno; }
inline constexpr int RazaSockWouldBlock = EWOULDBLOCK;
inline constexpr int RazaSockInProgress = EINPROGRESS;
inline constexpr int RazaSockNoBufs     = ENOBUFS;
inline int RazaSetNonBlocking(int hSocket, bool bNonBlocking = true)
{
	int nFlags = ::fcntl( hSocket, F_GETFL, 0 );
	if ( nFlags < 0 ) return -1;
	return ::fcntl( hSocket, F_SETFL,
		bNonBlocking ? ( nFlags | O_NONBLOCK ) : ( nFlags & ~O_NONBLOCK ) );
}
inline int RazaConnect(int hSocket, const sockaddr* pAddr, int nAddrLen)
{
	return ::connect( hSocket, pAddr, static_cast< socklen_t >( nAddrLen ) );
}
inline int RazaSelectNfds(int hSocket) { return hSocket + 1; } // POSIX requires maxfd+1
inline int RazaSetExclusiveAddr(int hSocket)
{
	// POSIX has no SO_EXCLUSIVEADDRUSE; clearing SO_REUSEADDR gives exclusive bind.
	int nReuse = 0;
	return setsockopt( hSocket, SOL_SOCKET, SO_REUSEADDR, &nReuse, sizeof( nReuse ) );
}
#endif

// Thin platform-native event primitives (S4): preserve Win32 auto-reset
// semantics ("SetEvent with no waiter stays signaled") on Unix via condvar.
#if defined(_WIN32)
inline constexpr uint32_t RazaWaitObject0 = WAIT_OBJECT_0;
inline constexpr uint32_t RazaWaitTimeout = WAIT_TIMEOUT;
inline constexpr uint32_t RazaWaitFailed  = WAIT_FAILED;
inline constexpr uint32_t RazaInfinite    = INFINITE;
using RazaEvent = HANDLE;
inline RazaEvent RazaCreateEvent(bool bManualReset, bool bInitialState)
{
	return ::CreateEventW( NULL, bManualReset ? TRUE : FALSE, bInitialState ? TRUE : FALSE, NULL );
}
inline void RazaSetEvent(RazaEvent hEvent) { ::SetEvent( hEvent ); }
inline void RazaResetEvent(RazaEvent hEvent) { ::ResetEvent( hEvent ); }
inline uint32_t RazaWaitEvent(RazaEvent hEvent, uint32_t dwTimeoutMs)
{
	return ::WaitForSingleObject( hEvent, dwTimeoutMs );
}
inline void RazaCloseEvent(RazaEvent hEvent) { ::CloseHandle( hEvent ); }
#else
inline constexpr uint32_t RazaWaitObject0 = 0;
inline constexpr uint32_t RazaWaitTimeout = 0x102;
inline constexpr uint32_t RazaWaitFailed  = 0xFFFFFFFF;
inline constexpr uint32_t RazaInfinite    = 0xFFFFFFFF;
struct RazaEventImpl
{
	std::mutex m_oMutex;
	std::condition_variable m_oCond;
	bool m_bSignaled = false;
	bool m_bManualReset = false;
};
using RazaEvent = RazaEventImpl*;
inline RazaEvent RazaCreateEvent(bool bManualReset, bool bInitialState)
{
	RazaEventImpl* pEvent = new RazaEventImpl();
	pEvent->m_bManualReset = bManualReset;
	pEvent->m_bSignaled = bInitialState;
	return pEvent;
}
inline void RazaSetEvent(RazaEvent hEvent)
{
	if ( ! hEvent ) return;
	{
		std::lock_guard< std::mutex > oLock( hEvent->m_oMutex );
		hEvent->m_bSignaled = true;
	}
	hEvent->m_oCond.notify_all();
}
inline void RazaResetEvent(RazaEvent hEvent)
{
	if ( ! hEvent ) return;
	std::lock_guard< std::mutex > oLock( hEvent->m_oMutex );
	hEvent->m_bSignaled = false;
}
inline uint32_t RazaWaitEvent(RazaEvent hEvent, uint32_t dwTimeoutMs)
{
	if ( ! hEvent ) return RazaWaitFailed;
	std::unique_lock< std::mutex > oLock( hEvent->m_oMutex );
	auto pred = [ hEvent ] { return hEvent->m_bSignaled; };
	if ( dwTimeoutMs == RazaInfinite )
		hEvent->m_oCond.wait( oLock, pred );
	else if ( ! hEvent->m_oCond.wait_for( oLock,
		std::chrono::milliseconds( dwTimeoutMs ), pred ) )
		return RazaWaitTimeout;
	if ( ! hEvent->m_bManualReset )
		hEvent->m_bSignaled = false;
	return RazaWaitObject0;
}
inline void RazaCloseEvent(RazaEvent hEvent) { delete hEvent; }
#endif

// Native file handle type for each platform (S3).
#if defined(_WIN32)
using RazaFileHandle = HANDLE;
inline const RazaFileHandle RazaInvalidFile = INVALID_HANDLE_VALUE;
using RazaMutexHandle = HANDLE;
inline const RazaMutexHandle RazaInvalidMutex = NULL;
#else
using RazaFileHandle = int;
inline constexpr RazaFileHandle RazaInvalidFile = -1;
using RazaMutexHandle = int;
inline constexpr RazaMutexHandle RazaInvalidMutex = -1;
#endif

// Portable UTF-16 <-> UTF-8 conversion used at POSIX path boundaries.
inline std::string RazaUtf16ToUtf8(const RazaChar* psz)
{
	std::string out;
	if ( ! psz ) return out;
	for ( const RazaChar* p = psz ; *p ; ++p )
	{
		uint32_t c = static_cast< uint32_t >( *p );
		if ( c >= 0xD800 && c <= 0xDBFF &&
			static_cast< uint32_t >( p[ 1 ] ) >= 0xDC00 &&
			static_cast< uint32_t >( p[ 1 ] ) <= 0xDFFF )
		{
			c = 0x10000 + ( ( c - 0xD800 ) << 10 ) +
				( static_cast< uint32_t >( p[ 1 ] ) - 0xDC00 );
			++p;
		}
		else if ( c >= 0xD800 && c <= 0xDFFF )
		{
			c = 0xFFFD;
		}
		if ( c < 0x80 )
			out.push_back( static_cast< char >( c ) );
		else if ( c < 0x800 )
		{
			out.push_back( static_cast< char >( 0xC0 | ( c >> 6 ) ) );
			out.push_back( static_cast< char >( 0x80 | ( c & 0x3F ) ) );
		}
		else if ( c < 0x10000 )
		{
			out.push_back( static_cast< char >( 0xE0 | ( c >> 12 ) ) );
			out.push_back( static_cast< char >( 0x80 | ( ( c >> 6 ) & 0x3F ) ) );
			out.push_back( static_cast< char >( 0x80 | ( c & 0x3F ) ) );
		}
		else
		{
			out.push_back( static_cast< char >( 0xF0 | ( c >> 18 ) ) );
			out.push_back( static_cast< char >( 0x80 | ( ( c >> 12 ) & 0x3F ) ) );
			out.push_back( static_cast< char >( 0x80 | ( ( c >> 6 ) & 0x3F ) ) );
			out.push_back( static_cast< char >( 0x80 | ( c & 0x3F ) ) );
		}
	}
	return out;
}

inline RazaString RazaUtf8ToUtf16(const char* psz)
{
	RazaString out;
	if ( ! psz ) return out;
	const uint8_t* p = reinterpret_cast< const uint8_t* >( psz );
	while ( *p )
	{
		uint32_t c = *p;
		int extra = 0;
		if ( c < 0x80 ) {}
		else if ( ( c & 0xE0 ) == 0xC0 ) { c &= 0x1F; extra = 1; }
		else if ( ( c & 0xF0 ) == 0xE0 ) { c &= 0x0F; extra = 2; }
		else if ( ( c & 0xF8 ) == 0xF0 ) { c &= 0x07; extra = 3; }
		else c = 0xFFFD;
		++p;
		for ( int i = 0 ; i < extra ; ++i )
		{
			if ( ( *p & 0xC0 ) != 0x80 ) { c = 0xFFFD; break; }
			c = ( c << 6 ) | ( *p++ & 0x3F );
		}
		if ( c > 0x10FFFF ) c = 0xFFFD;
		if ( c > 0xFFFF )
		{
			c -= 0x10000;
			out.push_back( static_cast< RazaChar >( 0xD800 + ( c >> 10 ) ) );
			out.push_back( static_cast< RazaChar >( 0xDC00 + ( c & 0x3FF ) ) );
		}
		else
		{
			out.push_back( static_cast< RazaChar >( c ) );
		}
	}
	return out;
}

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
		swprintf( szBuffer, std::size(szBuffer),
			L"Assertion failed: %s\n  file: %s\n  line: %d\n", pszExpr, pszFile, nLine );
#if defined(_WIN32)
		::OutputDebugString( szBuffer );
		__debugbreak();
#else
		fwprintf( stderr, L"%ls", szBuffer );
		__builtin_trap();
#endif
	}
#endif

	inline void RazaTrace(const char* pszFormat, ...)
	{
		char szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		vsnprintf( szBuffer, std::size(szBuffer), pszFormat, pArgs );
		va_end( pArgs );
#if defined(_WIN32)
		::OutputDebugStringA( szBuffer );
#else
		fputs( szBuffer, stderr );
#endif
	}

	inline void RazaTrace(LPCWSTR pszFormat, ...)
	{
		WCHAR szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		vswprintf( szBuffer, std::size(szBuffer), pszFormat, pArgs );
		va_end( pArgs );
#if defined(_WIN32)
		::OutputDebugStringW( szBuffer );
#else
		fwprintf( stderr, L"%ls", szBuffer );
#endif
	}

	// 替代 AfxIsValidAddress：Release 恒为 true（与 MFC 一致），Debug 做平台检查
	inline bool RazaIsValidAddress(const void* pAddress, size_t nLength, bool bWrite = false)
	{
#ifdef _DEBUG
		if ( pAddress == NULL )
			return false;
#if defined(_WIN32)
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
		( void )nLength; ( void )bWrite;
		return true;
#endif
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
// <cassert> 已在诊断宏块之前包含，assert() 命中标准实现。

// 去 MFC 完成阶段：标准 C++ 值异常（std::exception 派生），以值抛出、const 引用捕获。
#include "NativeException.h"

// 去 MFC 完成阶段：原生 Win32 文件封装（RAII）。
// 放在诊断宏之后，使内部 assert/VERIFY 命中标准实现。
// （CArchive 归档层与全部旧二进制 Serialize 已移除，持久化统一走 tinyxml2。）

#include "../HashLib/HashLib.h"

#include "RegExpHelper.h"

// GUID v4 generator backed by OpenSSL RAND_bytes (cross-platform, no CryptoAPI).
inline BOOL ShareazaCreateGuid(GUID* pGuid)
{
	if ( pGuid == NULL ) return FALSE;

	if ( RAND_bytes( reinterpret_cast< unsigned char* >( pGuid ), sizeof( GUID ) ) != 1 )
		return FALSE;

	// Explicit UUID version/variant bits independent of byte-swap assumptions.
	pGuid->Data3 = static_cast< uint16_t >( ( pGuid->Data3 & 0x0FFF ) | 0x4000 );
	pGuid->Data4[ 0 ] = static_cast< uint8_t >( ( pGuid->Data4[ 0 ] & 0x3F ) | 0x80 );
	return TRUE;
}

// UTF-16 code-unit case folding shared by RazaChar (wchar_t on Windows,
// char16_t on Unix) and StringHashI/StringEqualI. Masking to 16 bits keeps
// case folding and hash keys identical across platforms.
inline int RazaToLower16(uint32_t c)
{
	if ( c >= L'A' && c <= L'Z' ) return int(c + 32);
	if ( c < 0x80 ) return int(c);
	return towlower( static_cast< wint_t >( c & 0xFFFF ) );
}

inline int RazaToUpper16(uint32_t c)
{
	if ( c >= L'a' && c <= L'z' ) return int(c - 32);
	if ( c < 0x80 ) return int(c);
	return towupper( static_cast< wint_t >( c & 0xFFFF ) );
}

inline int RazaStrICmp(const wchar_t* a, const wchar_t* b)
{
	if ( a == b ) return 0;
	if ( ! a ) return -1;
	if ( ! b ) return 1;
	while ( *a && *b )
	{
		int ca = RazaToLower16( *a++ );
		int cb = RazaToLower16( *b++ );
		if ( ca != cb ) return ca - cb;
	}
	return RazaToLower16( *a ) - RazaToLower16( *b );
}

inline int RazaStrNICmp(const wchar_t* a, const wchar_t* b, size_t n)
{
	if ( a == b || n == 0 ) return 0;
	if ( ! a ) return -1;
	if ( ! b ) return 1;
	for ( size_t i = 0; i < n; ++i )
	{
		int ca = RazaToLower16( a[ i ] );
		int cb = RazaToLower16( b[ i ] );
		if ( ca != cb ) return ca - cb;
		if ( ca == 0 ) break;
	}
	return 0;
}

inline int RazaStrToInt(const wchar_t* s)
{
	return s ? (int)wcstol( s, NULL, 10 ) : 0;
}

inline int64_t RazaStrToInt64(const wchar_t* s)
{
	return s ? (int64_t)wcstoll( s, NULL, 10 ) : 0;
}

// Portable 64-bit decimal parsing from UTF-16 strings.
// MSVC's wide swscanf rejects C99 %llu/%lld while Unix rejects MSVC %I64u/%I64i,
// so all 64-bit wide numeric parsing goes through wcstoull/wcstoll instead.
inline bool RazaParseU64(const wchar_t* psz, uint64_t* pnOut, const wchar_t** ppEnd = nullptr)
{
	if ( ! psz || ! pnOut ) return false;
	wchar_t* pEnd = nullptr;
	errno = 0;
	const unsigned long long nValue = std::wcstoull( psz, &pEnd, 10 );
	if ( pEnd == psz || errno == ERANGE ) return false;
	*pnOut = static_cast< uint64_t >( nValue );
	if ( ppEnd ) *ppEnd = pEnd;
	return true;
}

inline bool RazaParseI64(const wchar_t* psz, int64_t* pnOut, const wchar_t** ppEnd = nullptr)
{
	if ( ! psz || ! pnOut ) return false;
	wchar_t* pEnd = nullptr;
	errno = 0;
	const long long nValue = std::wcstoll( psz, &pEnd, 10 );
	if ( pEnd == psz || errno == ERANGE ) return false;
	*pnOut = static_cast< int64_t >( nValue );
	if ( ppEnd ) *ppEnd = pEnd;
	return true;
}

inline void RazaSkipWideSpace(const wchar_t*& p)
{
	while ( *p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n' ) ++p;
}

inline bool RazaScanU64Pair(const wchar_t* psz, wchar_t cSep, uint64_t* pnFirst, uint64_t* pnLast, const wchar_t** ppEnd = nullptr)
{
	const wchar_t* p = psz;
	uint64_t nFirst = 0, nLast = 0;
	if ( ! RazaParseU64( p, &nFirst, &p ) ) return false;
	RazaSkipWideSpace( p );
	if ( *p != cSep ) return false;
	++p;
	if ( ! RazaParseU64( p, &nLast, &p ) ) return false;
	*pnFirst = nFirst;
	*pnLast = nLast;
	if ( ppEnd ) *ppEnd = p;
	return true;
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
			t.push_back( (wchar_t)RazaToLower16( c ) );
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
			if ( RazaToLower16( a[ i ] ) != RazaToLower16( b[ i ] ) )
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

#include "resource.h"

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


class CGuardedGuid
{
public:
	explicit CGuardedGuid() : m_oSection(), m_oValue() {}
	explicit CGuardedGuid(const CGuardedGuid& other) : m_oSection(), m_oValue( other.Get() ) {}
	CGuardedGuid(const Hashes::Guid& oValue) : m_oSection(), m_oValue( oValue ) {}
	CGuardedGuid& Assign(const Hashes::Guid& oValue)
	{
		std::lock_guard< std::recursive_mutex > oLock( m_oSection );
		m_oValue = oValue;
		return *this;
	}
	Hashes::Guid Get() const
	{
		std::lock_guard< std::recursive_mutex > oLock( m_oSection );
		return m_oValue;
	}
	operator Hashes::Guid() const { return Get(); }
private:
	mutable std::recursive_mutex m_oSection;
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
		std::lock_guard< std::recursive_mutex > oLock( m_oSection );
		m_oValue = oValue;
		return *this;
	}
	Hashes::BtGuid Get() const
	{
		std::lock_guard< std::recursive_mutex > oLock( m_oSection );
		return m_oValue;
	}
	operator Hashes::BtGuid() const { return Get(); }
private:
	mutable std::recursive_mutex m_oSection;
	Hashes::BtGuid m_oValue;
};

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
		int32_t nResult = RazaStrICmp( _Left.c_str(), _Right.c_str() );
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
#if defined(_WIN32)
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
#else
	struct stat st = {};
	if ( ! pszFile || stat( RazaUtf16ToUtf8( pszFile ).c_str(), &st ) != 0 )
		return false;
	const int64_t nowMs = std::chrono::duration_cast< std::chrono::milliseconds >(
		std::chrono::system_clock::now().time_since_epoch() ).count();
	const int64_t mtimeMs = static_cast< int64_t >( st.st_mtime ) * 1000;
	return ( nowMs - static_cast< int64_t >( nMilliseconds ) ) <= mtimeMs;
#endif
}

inline QWORD GetFileSize(const wchar_t* pszFile)
{
#if defined(_WIN32)
	WIN32_FILE_ATTRIBUTE_DATA fd = {};
	if ( pszFile && pszFile[ 0 ] && GetFileAttributesEx( ( pszFile[ 0 ] == L'\\' ) ?
		pszFile : ( std::wstring( RazaLongPathPrefix ) + pszFile ).c_str(), GetFileExInfoStandard, &fd ) )
		return MakeQword( fd.nFileSizeLow, fd.nFileSizeHigh );
	else
		return SIZE_UNKNOWN;
#else
	struct stat st = {};
	if ( pszFile && pszFile[ 0 ] && stat( RazaUtf16ToUtf8( pszFile ).c_str(), &st ) == 0 )
		return static_cast< QWORD >( st.st_size );
	return SIZE_UNKNOWN;
#endif
}

// Headless diagnostic output; never displays a modal dialog
INT_PTR MsgBox(const wchar_t* lpszText, UINT nType = MB_OK);


#if defined(_MSC_VER)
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
