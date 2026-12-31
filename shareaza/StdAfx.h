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


#if defined(_MSC_VER)
#pragma warning ( push )			// Suppress Microsoft warnings

#pragma warning ( disable : 4302 )	// afxwin4.inl : 'type cast' : truncation from 'HIMAGELIST' to 'WCHAR'
#pragma warning ( disable : 4668 )	// 'symbol' is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning ( disable : 4917 )	// ocidl.h : 'symbol' a GUID can only be associated with a class, interface or namespace
#pragma warning ( disable : 4987 )	// nonstandard extension used: 'throw (...)'
#pragma warning ( disable : 4996 )	// Function call with parameters that may be unsafe
#endif


//
// Unified platform base: libuv + C++20 standard library.
// <uv.h> supplies the native socket types on both Windows and Unix.
//

#include <uv.h>
#include <openssl/rand.h>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <format>
#include <regex>
#include <fstream>
#include <sstream>
#include <future>
#include <limits>
#include <thread>
#include <type_traits>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>

// Capability flags supplied by CMake on configured builds and defaulted here
// for standalone syntax checks. No OS API is selected by these flags.
#ifndef RAZA_POSIX_SOCKETS
# if defined(__unix__) || defined(__APPLE__)
#  define RAZA_POSIX_SOCKETS 1
# else
#  define RAZA_POSIX_SOCKETS 0
# endif
#endif
#ifndef RAZA_HAS_ADS
# if defined(__unix__) || defined(__APPLE__)
#  define RAZA_HAS_ADS 0
# else
#  define RAZA_HAS_ADS 1
# endif
#endif

// Portable 100-ns timestamp / broken-down time structs shared by the whole
// application layer (identical layout on Windows and Unix).
#if RAZA_POSIX_SOCKETS
#define RAZA_STDAFX_TYPES_DEFINED
struct FILETIME
{
	uint32_t dwLowDateTime;
	uint32_t dwHighDateTime;
};
struct SYSTEMTIME
{
	uint16_t wYear;
	uint16_t wMonth;
	uint16_t wDayOfWeek;
	uint16_t wDay;
	uint16_t wHour;
	uint16_t wMinute;
	uint16_t wSecond;
	uint16_t wMilliseconds;
};
using HANDLE = void*;
using LPBYTE = uint8_t*;
using LPCTSTR = const wchar_t*;
union ULARGE_INTEGER
{
	struct { uint32_t LowPart; uint32_t HighPart; };
	uint64_t QuadPart;
};
struct SYSTEM_INFO
{
	uint16_t wProcessorArchitecture;
	uint16_t wReserved;
	uint32_t dwPageSize;
	void* lpMinimumApplicationAddress;
	void* lpMaximumApplicationAddress;
	uintptr_t dwActiveProcessorMask;
	uint32_t dwNumberOfProcessors;
	uint32_t dwProcessorType;
	uint32_t dwAllocationGranularity;
	uint16_t wProcessorLevel;
	uint16_t wProcessorRevision;
};
#endif

// Scalar aliases retained by the existing codebase; all map to standard C++ types.
// Match the target C data model so aliases coincide with platform ABI typedefs
// on LLP64 (Windows) and stay 32-bit on LP64 (Unix), without OS #ifdefs.
using BOOL     = int;
using BYTE     = unsigned char;
using WORD     = unsigned short;
using DWORD    = std::conditional_t< sizeof(unsigned long) == 4, unsigned long, uint32_t >;
using QWORD    = uint64_t;
using LONG     = std::conditional_t< sizeof(long) == 4, long, int32_t >;
using ULONG    = std::conditional_t< sizeof(unsigned long) == 4, unsigned long, uint32_t >;
using UINT     = unsigned int;
using INT_PTR  = intptr_t;
using LPVOID   = void*;
using LPCVOID  = const void*;
using WCHAR    = wchar_t;
using LPWSTR   = wchar_t*;
using LPCWSTR  = const wchar_t*;
#if __has_include(<guiddef.h>)
#include <guiddef.h>
#elif !defined(_GUID_DEFINED)
#define _GUID_DEFINED
struct _GUID { uint32_t Data1; uint16_t Data2; uint16_t Data3; uint8_t Data4[8]; };
using GUID = _GUID;
inline bool operator==(const GUID& a, const GUID& b)
{
	return a.Data1 == b.Data1 && a.Data2 == b.Data2 && a.Data3 == b.Data3 &&
		std::memcmp( a.Data4, b.Data4, sizeof( a.Data4 ) ) == 0;
}
inline bool operator!=(const GUID& a, const GUID& b) { return ! ( a == b ); }
using CLSID = GUID;
using REFCLSID = const GUID&;
#endif

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef MB_OK
#define MB_OK 0
#endif
#ifndef IDOK
#define IDOK 1
#endif
#ifndef MB_ICONHAND
#define MB_ICONHAND 0x0010
#endif
#ifndef MB_ICONEXCLAMATION
#define MB_ICONEXCLAMATION 0x0030
#endif
#ifndef MB_ICONINFORMATION
#define MB_ICONINFORMATION 0x0040
#endif
#ifndef MB_ICONMASK
#define MB_ICONMASK 0x00F0
#endif
#ifndef LVCFMT_LEFT
#define LVCFMT_LEFT 0x0000
#endif
#ifndef LVCFMT_CENTER
#define LVCFMT_CENTER 0x0001
#endif
#ifndef LVCFMT_RIGHT
#define LVCFMT_RIGHT 0x0002
#endif
#ifndef IP6_ADDRESS_STRING_LENGTH
#define IP6_ADDRESS_STRING_LENGTH 46
#endif
#ifndef NO_ERROR
#define NO_ERROR 0
#endif
#ifndef MAX_PATH
#define MAX_PATH 32768
#endif
#ifndef MAXDWORD
#define MAXDWORD 0xFFFFFFFFu
#endif
#ifndef WAIT_OBJECT_0
#define WAIT_OBJECT_0 0
#endif
#ifndef WAIT_TIMEOUT
#define WAIT_TIMEOUT 0x102
#endif
#ifndef WAIT_FAILED
#define WAIT_FAILED 0xFFFFFFFFu
#endif
#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif
#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif
using SOCKET = uv_os_sock_t;
using RazaChar = char16_t;
using RazaString = std::u16string;
inline constexpr wchar_t RazaPathSep = L'/';

// Paths may arrive with either separator (Windows APIs and CLI arguments use
// backslashes, libuv uses forward slashes). Recognise both uniformly.
inline bool RazaIsPathSep(wchar_t c)
{
	return c == L'/' || c == L'\\';
}
inline size_t RazaFindPathSep(const std::wstring& sPath)
{
	return sPath.find_last_of( L"/\\" );
}
inline size_t RazaFindFirstPathSep(const std::wstring& sPath)
{
	return sPath.find_first_of( L"/\\" );
}
inline std::wstring RazaNormalizePath(const std::wstring& sPath)
{
	std::wstring sResult( sPath );
	for ( wchar_t& c : sResult )
		if ( c == L'\\' ) c = RazaPathSep;
	return sResult;
}
inline std::wstring RazaJoinPath(const std::wstring& sDir, const std::wstring& sName)
{
	if ( sDir.empty() ) return sName;
	if ( sName.empty() ) return sDir;
	return RazaIsPathSep( sDir.back() ) ? ( sDir + sName ) : ( sDir + RazaPathSep + sName );
}


#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#define HIBYTE(w) ((BYTE)(((WORD)(w) >> 8) & 0xFF))
#define LOBYTE(w) ((BYTE)((w) & 0xFF))
#define HIWORD(w) ((WORD)(((uint32_t)(w) >> 16) & 0xFFFF))
#define LOWORD(w) ((WORD)((uint32_t)(w) & 0xFFFF))

// Unified status codes. libuv/POSIX errno values coincide with the classic
// Win32 error numbers for the errors used by the download/file layer.
inline constexpr uint32_t RazaErrorSuccess            = 0;
inline constexpr uint32_t RazaErrorFileNotFound        = 2;
inline constexpr uint32_t RazaErrorPathNotFound        = 3;
inline constexpr uint32_t RazaErrorAccessDenied        = 5;
inline constexpr uint32_t RazaErrorSharingViolation    = 32;
inline constexpr uint32_t RazaErrorDiskFull            = 112;
inline constexpr uint32_t RazaErrorInsufficientBuffer  = 122;
inline constexpr uint32_t RazaErrorFileInvalid          = 1006;

// Portable file attribute bits derived from uv_fs_stat st_mode.
inline constexpr uint32_t RazaAttrInvalid    = 0xFFFFFFFFu;
inline constexpr uint32_t RazaAttrDirectory  = 0x10u;
inline constexpr uint32_t RazaAttrHidden     = 0x02u;
inline constexpr uint32_t RazaAttrSystem     = 0x04u;
inline constexpr uint32_t RazaAttrReadonly   = 0x01u;
inline constexpr uint32_t RazaAttrEncrypted  = 0x40u;

// Portable code-page scalars (no Win32 API dependency).
inline constexpr UINT RazaEncodingAnsi = 0;
inline constexpr UINT RazaEncodingUtf8 = 65001;
inline constexpr int32_t RazaThreadPriorityBelowNormal = -1;
inline constexpr int32_t RazaThreadPriorityIdle = -15;

// libuv file descriptors are int on both platforms.
using RazaFileHandle = uv_file;
inline constexpr RazaFileHandle RazaInvalidFile = -1;
using RazaMutexHandle = uv_file;
inline constexpr RazaMutexHandle RazaInvalidMutex = -1;
struct RazaFolderWatchState;
using RazaFolderMonitor = RazaFolderWatchState*;
inline constexpr RazaFolderMonitor RazaInvalidFolderMonitor = nullptr;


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
#include <regex>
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

// Unified auto-reset / manual-reset event semantics (C++20, no Win32 HANDLE).
// "SetEvent with no waiter stays signaled" is preserved on every platform.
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
inline uint32_t RazaWaitSingleObject(RazaEvent hEvent, uint32_t dwTimeoutMs)
{
	return RazaWaitEvent( hEvent, dwTimeoutMs );
}

// Socket helpers: one API surface on both platforms. Only the low-level
// non-blocking switch differs between Winsock ioctlsocket and POSIX fcntl.
#if RAZA_POSIX_SOCKETS
using RazaSockLen = socklen_t;
inline int RazaSockLastError() { return errno; }
inline constexpr int RazaSockWouldBlock = EWOULDBLOCK;
inline constexpr int RazaSockInProgress = EINPROGRESS;
inline constexpr int RazaSockNoBufs     = ENOBUFS;
inline constexpr int RazaSockIntr       = EINTR;
inline constexpr int RazaShutRd         = SHUT_RD;
inline constexpr int RazaShutBoth       = SHUT_RDWR;
inline int RazaSetNonBlocking(SOCKET hSocket, bool bNonBlocking = true)
{
	int nFlags = ::fcntl( hSocket, F_GETFL, 0 );
	if ( nFlags < 0 ) return -1;
	return ::fcntl( hSocket, F_SETFL,
		bNonBlocking ? ( nFlags | O_NONBLOCK ) : ( nFlags & ~O_NONBLOCK ) );
}
inline int RazaConnect(SOCKET hSocket, const sockaddr* pAddr, int nAddrLen)
{
	return ::connect( hSocket, pAddr, static_cast< socklen_t >( nAddrLen ) );
}
inline int RazaSelectNfds(SOCKET hSocket) { return static_cast<int>( hSocket ) + 1; }
inline int RazaSetExclusiveAddr(SOCKET hSocket)
{
	int nReuse = 0;
	return setsockopt( hSocket, SOL_SOCKET, SO_REUSEADDR, &nReuse, sizeof( nReuse ) );
}
inline void RazaCloseSocket(SOCKET hSocket) { ::close( static_cast<int>( hSocket ) ); }
#else
using RazaSockLen = int;
inline int RazaSockLastError() { return WSAGetLastError(); }
inline constexpr int RazaSockWouldBlock = WSAEWOULDBLOCK;
inline constexpr int RazaSockInProgress = WSAEINPROGRESS;
inline constexpr int RazaSockNoBufs     = WSAENOBUFS;
inline constexpr int RazaSockIntr       = WSAEINTR;
inline constexpr int RazaShutRd         = SD_RECEIVE;
inline constexpr int RazaShutBoth       = SD_BOTH;
inline int RazaSetNonBlocking(SOCKET hSocket, bool bNonBlocking = true)
{
	u_long dwValue = bNonBlocking ? 1 : 0;
	return ioctlsocket( hSocket, FIONBIO, &dwValue );
}
inline int RazaConnect(SOCKET hSocket, const sockaddr* pAddr, int nAddrLen)
{
	return ::connect( hSocket, pAddr, nAddrLen );
}
inline int RazaSelectNfds(SOCKET) { return 0; }
inline int RazaSetExclusiveAddr(SOCKET hSocket)
{
	int nExclusive = 1;
	return setsockopt( hSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
		(const char*)&nExclusive, sizeof( nExclusive ) );
}
inline void RazaCloseSocket(SOCKET hSocket) { closesocket( hSocket ); }
#endif

// Portable libuv TCP socket descriptor (uv_tcp_t exposes no public socket field).
#if RAZA_POSIX_SOCKETS
inline SOCKET RazaUvTcpSocket(const uv_tcp_t& oTcp)
{
	return static_cast< SOCKET >( oTcp.io_watcher.fd );
}
#else
inline SOCKET RazaUvTcpSocket(const uv_tcp_t& oTcp)
{
	return oTcp.socket;
}
#endif

// Unified scheduled shutdown: spawn the OS shutdown utility through libuv.
inline bool RazaShutdownComputer()
{
	uv_loop_t oLoop;
	if ( uv_loop_init( &oLoop ) != 0 ) return false;
	uv_process_t oProc = {};
	uv_process_options_t oOpts = {};
#if RAZA_POSIX_SOCKETS
	char* argv[] = { (char*)"shutdown", (char*)"-h", (char*)"now", nullptr };
#else
	char* argv[] = { (char*)"shutdown", (char*)"/s", (char*)"/t", (char*)"30", nullptr };
#endif
	oOpts.file = "shutdown";
	oOpts.args = argv;
	oOpts.flags = UV_PROCESS_DETACHED;
	const int nRes = uv_spawn( &oLoop, &oProc, &oOpts );
	if ( nRes == 0 ) uv_unref( (uv_handle_t*)&oProc );
	uv_run( &oLoop, UV_RUN_DEFAULT );
	uv_loop_close( &oLoop );
	return nRes == 0;
}

// libuv exposes sockaddr_in / sockaddr_in6 in a union whose sin_family and
// sin6_family share the same offset and type on both platforms.
inline int RazaInterfaceFamily(const uv_interface_address_t& oAddr)
{
	return oAddr.address.address4.sin_family;
}

inline void RazaGetSystemInfo(SYSTEM_INFO* pInfo)
{
	if ( ! pInfo ) return;
	std::memset( pInfo, 0, sizeof( *pInfo ) );
	uv_cpu_info_t* pCpus = nullptr;
	int nCount = 0;
	if ( uv_cpu_info( &pCpus, &nCount ) == 0 && pCpus )
	{
		pInfo->dwNumberOfProcessors = static_cast< uint32_t >( nCount );
		uv_free_cpu_info( pCpus, nCount );
	}
	else
		pInfo->dwNumberOfProcessors = std::thread::hardware_concurrency();
}

// Unified local-time conversion (thread-safe on both platforms).
inline int RazaLocalTime(std::tm* pTm, const std::time_t* pTime)
{
	if ( ! pTm || ! pTime ) return -1;
#if RAZA_POSIX_SOCKETS
	return localtime_r( pTime, pTm ) ? 0 : -1;
#else
	return localtime_s( pTm, pTime ) == 0 ? 0 : -1;
#endif
}

// Portable IPv6 global unicast classification (equivalent to MSVC's RazaIsGlobalIPv6).
inline bool RazaIsGlobalIPv6(const in6_addr* pAddress)
{
	if ( ! pAddress ) return false;
	const uint8_t nHigh = pAddress->s6_addr[ 0 ] & 0xF0u;
	return nHigh != 0 && nHigh != 0xF0u;
}

// Portable UTF-16 <-> UTF-8 conversion used at POSIX path boundaries.
inline std::string RazaUtf16ToUtf8(const wchar_t* psz)
{
	std::string out;
	if ( ! psz ) return out;
	for ( const wchar_t* p = psz ; *p ; ++p )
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

inline std::wstring RazaUtf8ToUtf16(const char* psz)
{
	std::wstring out;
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
			out.push_back( static_cast< wchar_t >( 0xD800 + ( c >> 10 ) ) );
			out.push_back( static_cast< wchar_t >( 0xDC00 + ( c & 0x3FF ) ) );
		}
		else
		{
			out.push_back( static_cast< wchar_t >( c ) );
		}
	}
	return out;
}

// Length-aware UTF-16 <-> UTF-8 conversion. bStrict rejects malformed UTF-8
// (empty result), matching the old true probe.
inline std::string RazaUtf16ToUtf8(const wchar_t* psz, int32_t nLength)
{
	if ( ! psz ) return std::string();
	const int32_t nEnd = nLength < 0 ? static_cast< int32_t >( wcslen( psz ) ) : nLength;
	std::string out;
	for ( int32_t i = 0 ; i < nEnd ; ++i )
	{
		uint32_t c = static_cast< uint32_t >( psz[ i ] );
		if ( c >= 0xD800 && c <= 0xDBFF && i + 1 < nEnd &&
			static_cast< uint32_t >( psz[ i + 1 ] ) >= 0xDC00 &&
			static_cast< uint32_t >( psz[ i + 1 ] ) <= 0xDFFF )
		{
			c = 0x10000 + ( ( c - 0xD800 ) << 10 ) +
				( static_cast< uint32_t >( psz[ ++i ] ) - 0xDC00 );
		}
		else if ( c >= 0xD800 && c <= 0xDFFF ) c = 0xFFFD;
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
inline std::wstring RazaUtf8ToUtf16(const char* psz, int32_t nLength, bool bStrict = false)
{
	if ( ! psz ) return std::wstring();
	const int32_t nEnd = nLength < 0 ? static_cast< int32_t >( strlen( psz ) ) : nLength;
	std::wstring out;
	for ( int32_t i = 0 ; i < nEnd ; )
	{
		uint32_t c = static_cast< uint8_t >( psz[ i ] );
		int extra = 0;
		if ( c < 0x80 ) {}
		else if ( ( c & 0xE0 ) == 0xC0 ) { c &= 0x1F; extra = 1; }
		else if ( ( c & 0xF0 ) == 0xE0 ) { c &= 0x0F; extra = 2; }
		else if ( ( c & 0xF8 ) == 0xF0 ) { c &= 0x07; extra = 3; }
		else { if ( bStrict ) return std::wstring(); c = 0xFFFD; }
		++i;
		for ( int j = 0 ; j < extra ; ++j )
		{
			if ( i >= nEnd || ( static_cast< uint8_t >( psz[ i ] ) & 0xC0 ) != 0x80 )
			{
				if ( bStrict ) return std::wstring();
				c = 0xFFFD;
				break;
			}
			c = ( c << 6 ) | ( static_cast< uint8_t >( psz[ i++ ] ) & 0x3F );
		}
		if ( c > 0x10FFFF )
		{
			if ( bStrict ) return std::wstring();
			c = 0xFFFD;
		}
		if ( c > 0xFFFF )
		{
			c -= 0x10000;
			out.push_back( static_cast< wchar_t >( 0xD800 + ( c >> 10 ) ) );
			out.push_back( static_cast< wchar_t >( 0xDC00 + ( c & 0x3FF ) ) );
		}
		else out.push_back( static_cast< wchar_t >( c ) );
	}
	return out;
}

// Unified IPC endpoint name: libuv uv_pipe_t maps to a named pipe on Windows
// and a Unix domain socket on POSIX.
inline std::wstring RazaIpcEndpointName(const std::string& sToken)
{
#if RAZA_POSIX_SOCKETS
	return RazaUtf8ToUtf16( ( "/tmp/ShareazaIpc_" + sToken.substr( 0, 24 ) ).c_str() );
#else
	return std::wstring( L"\\\\.\\pipe\\ShareazaIpc_" ) +
		RazaUtf8ToUtf16( sToken.substr( 0, 24 ).c_str() );
#endif
}

// Unified path helpers (replace Shlwapi and Win32 file attribute calls).
inline const wchar_t* RazaPathFindFileName(const wchar_t* pszPath)
{
	if ( ! pszPath ) return L"";
	const wchar_t* pLast = pszPath;
	for ( const wchar_t* p = pszPath ; *p ; ++p )
		if ( *p == L'/' || *p == L'\\' ) pLast = p + 1;
	return pLast;
}
inline const wchar_t* RazaPathFindExtension(const wchar_t* pszPath)
{
	const wchar_t* pName = RazaPathFindFileName( pszPath );
	const wchar_t* pDot = nullptr;
	for ( const wchar_t* p = pName ; *p ; ++p )
		if ( *p == L'.' ) pDot = p;
	return pDot ? pDot : ( pszPath + wcslen( pszPath ) );
}
inline bool RazaPathIsDirectory(const wchar_t* pszPath)
{
	if ( ! pszPath || ! pszPath[ 0 ] ) return false;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_stat( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nullptr );
	// libuv populates st_mode with the POSIX S_IFDIR bit (0x4000) on all platforms.
	const bool bDir = nResult == 0 && ( oReq.statbuf.st_mode & 0x4000 ) != 0;
	uv_fs_req_cleanup( &oReq );
	return bDir;
}
inline bool RazaPathFileExists(const wchar_t* pszPath)
{
	if ( ! pszPath || ! pszPath[ 0 ] ) return false;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_stat( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult == 0;
}
inline void RazaPathRemoveExtension(wchar_t* pszPath)
{
	if ( ! pszPath ) return;
	const wchar_t* pExt = RazaPathFindExtension( pszPath );
	if ( *pExt == L'.' ) const_cast< wchar_t* >( pExt )[ 0 ] = L'\0';
}
inline RazaFileHandle RazaOpenFile(const wchar_t* pszPath, int nFlags, int nMode = 0644)
{
	if ( ! pszPath ) return RazaInvalidFile;
	uv_fs_t oReq = {};
	const RazaFileHandle hFile = uv_fs_open( nullptr, &oReq,
		RazaUtf16ToUtf8( pszPath ).c_str(), nFlags, nMode, nullptr );
	uv_fs_req_cleanup( &oReq );
	return hFile;
}
inline int RazaCloseFile(RazaFileHandle hFile)
{
	if ( hFile == RazaInvalidFile ) return 0;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_close( nullptr, &oReq, hFile, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int64_t RazaReadFile(RazaFileHandle hFile, void* pBuffer, size_t nLength, int64_t nOffset)
{
	if ( hFile == RazaInvalidFile || nLength == 0 ) return -1;
	uv_buf_t oBuf = uv_buf_init( static_cast< char* >( pBuffer ), static_cast< unsigned int >( nLength ) );
	uv_fs_t oReq = {};
	const int64_t nResult = uv_fs_read( nullptr, &oReq, hFile, &oBuf, 1, nOffset, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int64_t RazaWriteFile(RazaFileHandle hFile, const void* pBuffer, size_t nLength, int64_t nOffset)
{
	if ( hFile == RazaInvalidFile || nLength == 0 ) return -1;
	uv_buf_t oBuf = uv_buf_init( static_cast< char* >( const_cast< void* >( pBuffer ) ),
		static_cast< unsigned int >( nLength ) );
	uv_fs_t oReq = {};
	const int64_t nResult = uv_fs_write( nullptr, &oReq, hFile, &oBuf, 1, nOffset, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int64_t RazaGetFileSizeHandle(RazaFileHandle hFile)
{
	if ( hFile == RazaInvalidFile ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_fstat( nullptr, &oReq, hFile, nullptr );
	const int64_t nSize = nResult < 0 ? -1 : static_cast< int64_t >( oReq.statbuf.st_size );
	uv_fs_req_cleanup( &oReq );
	return nSize;
}
inline int RazaTruncateFile(RazaFileHandle hFile, int64_t nLength)
{
	if ( hFile == RazaInvalidFile ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_ftruncate( nullptr, &oReq, hFile, nLength, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int RazaDeleteFile(const wchar_t* pszPath)
{
	if ( ! pszPath ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_unlink( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int RazaRenameFile(const wchar_t* pszFrom, const wchar_t* pszTo)
{
	if ( ! pszFrom || ! pszTo ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_rename( nullptr, &oReq,
		RazaUtf16ToUtf8( pszFrom ).c_str(), RazaUtf16ToUtf8( pszTo ).c_str(), nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
using RazaProgressRoutine = bool (*)(uint64_t nTotal, uint64_t nTransferred, void* pData);

// Unified file move: uv_fs_rename when possible, chunked copy + unlink across volumes.
inline uint32_t RazaMoveFile(const wchar_t* pszFrom, const wchar_t* pszTo,
	RazaProgressRoutine pfnProgress = nullptr, void* pData = nullptr)
{
	const std::string sFrom = RazaUtf16ToUtf8( pszFrom );
	const std::string sTo = RazaUtf16ToUtf8( pszTo );
	uv_fs_t oReq = {};
	int nResult = uv_fs_rename( nullptr, &oReq, sFrom.c_str(), sTo.c_str(), nullptr );
	uv_fs_req_cleanup( &oReq );
	if ( nResult >= 0 )
	{
		if ( pfnProgress )
		{
			RazaFileHandle hMoved = RazaOpenFile( pszTo, UV_FS_O_RDONLY );
			const int64_t nTotal = RazaGetFileSizeHandle( hMoved );
			RazaCloseFile( hMoved );
			pfnProgress( nTotal > 0 ? static_cast< uint64_t >( nTotal ) : 0,
				nTotal > 0 ? static_cast< uint64_t >( nTotal ) : 0, pData );
		}
		return 0;
	}
	if ( nResult != -UV_EXDEV )
		return static_cast< uint32_t >( -nResult );

	RazaFileHandle hSrc = RazaOpenFile( pszFrom, UV_FS_O_RDONLY );
	if ( hSrc == RazaInvalidFile ) return static_cast< uint32_t >( -nResult );
	const int64_t nTotal = RazaGetFileSizeHandle( hSrc );
	RazaFileHandle hDst = RazaOpenFile( pszTo, UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC );
	if ( hDst == RazaInvalidFile )
	{
		RazaCloseFile( hSrc );
		return static_cast< uint32_t >( -uv_translate_sys_error( errno ) );
	}

	std::vector< uint8_t > oBuf( 1024 * 1024 );
	int64_t nCopied = 0;
	while ( nTotal < 0 || nCopied < nTotal )
	{
		const size_t nWant = nTotal < 0 ? oBuf.size()
			: static_cast< size_t >( std::min< int64_t >( oBuf.size(), nTotal - nCopied ) );
		const int64_t nRead = RazaReadFile( hSrc, oBuf.data(), nWant, nCopied );
		if ( nRead <= 0 ) break;
		if ( RazaWriteFile( hDst, oBuf.data(), static_cast< size_t >( nRead ), nCopied ) != nRead )
			break;
		nCopied += nRead;
		if ( pfnProgress )
			pfnProgress( nTotal > 0 ? static_cast< uint64_t >( nTotal ) : 0,
				static_cast< uint64_t >( nCopied ), pData );
	}
	RazaCloseFile( hDst );
	RazaCloseFile( hSrc );
	if ( nTotal >= 0 && nCopied != nTotal )
		return static_cast< uint32_t >( UV_EIO );
	RazaDeleteFile( pszFrom );
	return 0;
}

// Recursive directory creation (unified replacement for SHCreateDirectoryEx).
inline int RazaMakePath(const wchar_t* pszPath, int nMode = 0755)
{
	const std::string sUtf8 = RazaUtf16ToUtf8( pszPath );
	if ( sUtf8.empty() ) return -1;
	std::string sCur;
	for ( size_t i = 0 ; i < sUtf8.size() ; ++i )
	{
		const char c = sUtf8[ i ];
		if ( c == '/' || c == '\\' )
		{
			if ( ! sCur.empty() )
			{
				uv_fs_t oReq = {};
				const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), nMode, nullptr );
				uv_fs_req_cleanup( &oReq );
				if ( nRes < 0 && nRes != -UV_EEXIST )
					return nRes;
			}
		}
		sCur.push_back( c );
	}
	if ( ! sCur.empty() )
	{
		uv_fs_t oReq = {};
		const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), nMode, nullptr );
		uv_fs_req_cleanup( &oReq );
		if ( nRes < 0 && nRes != -UV_EEXIST )
			return nRes;
	}
	return 0;
}

inline int RazaMakeDir(const wchar_t* pszPath, int nMode = 0755)
{
	if ( ! pszPath ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_mkdir( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nMode, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}
inline int RazaFlushFile(RazaFileHandle hFile)
{
	if ( hFile == RazaInvalidFile ) return -1;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_fsync( nullptr, &oReq, hFile, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult;
}

// Unified file open helpers: libuv O flags mean the same on both platforms.
inline RazaFileHandle RazaOpenRead(const wchar_t* pszPath)
{
	return RazaOpenFile( pszPath, UV_FS_O_RDONLY, 0 );
}
inline RazaFileHandle RazaOpenWrite(const wchar_t* pszPath)
{
	return RazaOpenFile( pszPath, UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644 );
}
inline RazaFileHandle RazaOpenReadWrite(const wchar_t* pszPath)
{
	return RazaOpenFile( pszPath, UV_FS_O_RDWR | UV_FS_O_CREAT, 0644 );
}
inline bool RazaMoveFileReplace(const wchar_t* pszFrom, const wchar_t* pszTo)
{
	return RazaMoveFile( pszFrom, pszTo ) == 0;
}
inline void RazaSleep(uint32_t dwMilliseconds)
{
	if ( dwMilliseconds == 0 ) std::this_thread::yield();
	else std::this_thread::sleep_for( std::chrono::milliseconds( dwMilliseconds ) );
}
inline std::wstring RazaGetModuleFileName()
{
	char szBuf[ 65536 ] = {};
	size_t nSize = sizeof( szBuf );
	if ( uv_exepath( szBuf, &nSize ) != 0 ) return std::wstring();
	return RazaUtf8ToUtf16( szBuf );
}

inline uint64_t RazaFileTimeToU64(const FILETIME& ft)
{
	return ( static_cast< uint64_t >( ft.dwHighDateTime ) << 32 ) | ft.dwLowDateTime;
}
inline void RazaU64ToFileTime(uint64_t n, FILETIME& ft)
{
	ft.dwLowDateTime = static_cast< DWORD >( n );
	ft.dwHighDateTime = static_cast< DWORD >( n >> 32 );
}

struct RazaFileAttributes
{
	uint32_t dwFileAttributes = 0;
	FILETIME ftCreationTime = {};
	FILETIME ftLastAccessTime = {};
	FILETIME ftLastWriteTime = {};
	uint64_t nFileSize = 0;
};
inline void RazaStatToAttributes(const uv_stat_t& st, RazaFileAttributes& oOut)
{
	oOut.dwFileAttributes = 0;
	if ( ( st.st_mode & 0x4000 ) != 0 ) oOut.dwFileAttributes |= RazaAttrDirectory;
	if ( ( st.st_mode & 0x0100 ) == 0 ) oOut.dwFileAttributes |= RazaAttrReadonly;
	oOut.nFileSize = static_cast< uint64_t >( st.st_size );
	RazaU64ToFileTime( static_cast< uint64_t >( st.st_ctim.tv_sec ) * 10000000ULL
		+ static_cast< uint64_t >( st.st_ctim.tv_nsec / 100 ), oOut.ftCreationTime );
	RazaU64ToFileTime( static_cast< uint64_t >( st.st_atim.tv_sec ) * 10000000ULL
		+ static_cast< uint64_t >( st.st_atim.tv_nsec / 100 ), oOut.ftLastAccessTime );
	RazaU64ToFileTime( static_cast< uint64_t >( st.st_mtim.tv_sec ) * 10000000ULL
		+ static_cast< uint64_t >( st.st_mtim.tv_nsec / 100 ), oOut.ftLastWriteTime );
}
inline bool RazaGetFileAttributesEx(const wchar_t* pszPath, RazaFileAttributes& oOut)
{
	if ( ! pszPath || ! pszPath[ 0 ] ) return false;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_stat( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nullptr );
	if ( nResult < 0 )
	{
		uv_fs_req_cleanup( &oReq );
		return false;
	}
	RazaStatToAttributes( oReq.statbuf, oOut );
	uv_fs_req_cleanup( &oReq );
	return true;
}
inline bool RazaGetDiskFreeSpace(const wchar_t* pszPath, uint64_t& nFreeBytes)
{
	if ( ! pszPath || ! pszPath[ 0 ] ) return false;
	uv_fs_t oReq = {};
	const int nRes = uv_fs_statfs( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nullptr );
	if ( nRes < 0 )
	{
		uv_fs_req_cleanup( &oReq );
		return false;
	}
	const uv_statfs_t* pStat = static_cast< const uv_statfs_t* >( oReq.ptr );
	if ( ! pStat )
	{
		uv_fs_req_cleanup( &oReq );
		return false;
	}
	nFreeBytes = pStat->f_bavail * pStat->f_bsize;
	uv_fs_req_cleanup( &oReq );
	return true;
}

inline uint32_t RazaGetFileAttributes(const wchar_t* pszPath)
{
	RazaFileAttributes oAttr;
	return RazaGetFileAttributesEx( pszPath, oAttr ) ? oAttr.dwFileAttributes : RazaAttrInvalid;
}
inline bool RazaSetFileAttributes(const wchar_t* pszPath, uint32_t dwAttributes)
{
	RazaFileAttributes oAttr;
	if ( ! RazaGetFileAttributesEx( pszPath, oAttr ) ) return false;
	unsigned int nMode = ( oAttr.dwFileAttributes & RazaAttrReadonly ) ? 0444 : 0644;
	if ( dwAttributes & RazaAttrReadonly ) nMode &= ~0222u;
	else nMode |= 0200u;
	uv_fs_t oReq = {};
	const int nResult = uv_fs_chmod( nullptr, &oReq, RazaUtf16ToUtf8( pszPath ).c_str(), nMode, nullptr );
	uv_fs_req_cleanup( &oReq );
	return nResult == 0;
}

// Unified directory enumeration built on uv_fs_scandir.
struct RazaFindData
{
	wchar_t cFileName[ 4096 ];
	uint32_t dwFileAttributes = 0;
	uint64_t nFileSize = 0;
	FILETIME ftLastWriteTime = {};
};
struct RazaFindState
{
	std::vector< RazaFindData > oEntries;
	size_t nIndex = 0;
};
using RazaFind = RazaFindState*;
inline bool RazaWildcardMatch(const wchar_t* pszPattern, const wchar_t* pszText)
{
	const wchar_t* pStar = nullptr;
	const wchar_t* pMatch = nullptr;
	while ( *pszText )
	{
		const int cText = std::towlower( static_cast< wint_t >( *pszText & 0xFFFF ) );
		if ( *pszPattern == L'?' ||
			std::towlower( static_cast< wint_t >( *pszPattern & 0xFFFF ) ) == cText )
		{
			++pszPattern; ++pszText;
		}
		else if ( *pszPattern == L'*' )
		{
			pStar = pszPattern++; pMatch = pszText;
		}
		else if ( pStar )
		{
			pszPattern = pStar + 1; pszText = ++pMatch;
		}
		else return false;
	}
	while ( *pszPattern == L'*' ) ++pszPattern;
	return *pszPattern == L'\0';
}
inline RazaFind RazaFindFirst(const wchar_t* pszPattern, RazaFindData& oData)
{
	if ( ! pszPattern ) return nullptr;
	const std::wstring sPattern( pszPattern );
	const wchar_t* pName = RazaPathFindFileName( pszPattern );
	std::wstring sDir = sPattern.substr( 0, static_cast< size_t >( pName - pszPattern ) );
	if ( sDir.size() >= 2 && ( sDir.back() == L'\\' || sDir.back() == L'/' ) ) sDir.pop_back();
	if ( sDir.empty() ) sDir = L".";
	uv_fs_t oReq = {};
	if ( uv_fs_scandir( nullptr, &oReq, RazaUtf16ToUtf8( sDir.c_str() ).c_str(), 0, nullptr ) < 0 )
	{
		uv_fs_req_cleanup( &oReq );
		return nullptr;
	}
	RazaFindState* pState = new RazaFindState();
	uv_dirent_t oEnt = {};
	while ( uv_fs_scandir_next( &oReq, &oEnt ) == 0 )
	{
		const std::wstring sName = RazaUtf8ToUtf16( oEnt.name );
		if ( sName.empty() || sName == L"." || sName == L".." ) continue;
		if ( ! RazaWildcardMatch( pName, sName.c_str() ) ) continue;
		RazaFindData oItem = {};
		wcsncpy( oItem.cFileName, sName.c_str(), std::min< size_t >( sName.size(), 4095 ) );
		RazaFileAttributes oAttr;
		if ( RazaGetFileAttributesEx( ( sDir + L"/" + sName ).c_str(), oAttr ) )
		{
			oItem.dwFileAttributes = oAttr.dwFileAttributes;
			oItem.nFileSize = oAttr.nFileSize;
			oItem.ftLastWriteTime = oAttr.ftLastWriteTime;
		}
		pState->oEntries.push_back( oItem );
	}
	uv_fs_req_cleanup( &oReq );
	if ( pState->oEntries.empty() ) { delete pState; return nullptr; }
	oData = pState->oEntries[ 0 ];
	pState->nIndex = 1;
	return pState;
}
inline bool RazaFindNext(RazaFind hFind, RazaFindData& oData)
{
	if ( ! hFind || hFind->nIndex >= hFind->oEntries.size() ) return false;
	oData = hFind->oEntries[ hFind->nIndex++ ];
	return true;
}
inline void RazaFindClose(RazaFind hFind) { delete hFind; }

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
		const std::string sExpr = RazaUtf16ToUtf8( pszExpr );
		const std::string sFile = RazaUtf16ToUtf8( pszFile );
		fprintf( stderr, "Assertion failed: %s\n  file: %s\n  line: %d\n",
			sExpr.c_str(), sFile.c_str(), nLine );
		fflush( stderr );
		std::abort();
	}
#endif

	inline void RazaTrace(const char* pszFormat, ...)
	{
		char szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		vsnprintf( szBuffer, std::size(szBuffer), pszFormat, pArgs );
		va_end( pArgs );
		fputs( szBuffer, stderr );
	}

	inline void RazaTrace(LPCWSTR pszFormat, ...)
	{
		WCHAR szBuffer[2048];
		va_list pArgs;
		va_start( pArgs, pszFormat );
		vswprintf( szBuffer, std::size(szBuffer), pszFormat, pArgs );
		va_end( pArgs );
		const std::string sUtf8 = RazaUtf16ToUtf8( szBuffer );
		fputs( sUtf8.c_str(), stderr );
	}

	// 替代 AfxIsValidAddress：Release 恒为 true；Debug 仅做空指针检查。
	inline bool RazaIsValidAddress(const void* pAddress, size_t nLength, bool bWrite = false)
	{
		( void )nLength; ( void )bWrite;
#ifdef _DEBUG
		return pAddress != NULL;
#else
		( void )pAddress;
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

// Native byte-order reversal for integer words.
template< typename T >
inline constexpr T swapEndianess(T value)
{
	static_assert( std::is_integral_v< T > && std::is_unsigned_v< T > );
	T result = 0;
	for ( size_t i = 0; i < sizeof( T ); ++i )
		result = static_cast< T >( ( result << 8 ) | ( ( value >> ( 8 * i ) ) & T( 0xFF ) ) );
	return result;
}

#include "NativeDigest.h"
#include "TigerTree.h"
#include "ED2K.h"

// Unified IPv4 octet access. BSD in_addr::s_addr and Winsock's
// IN_ADDR::S_un.S_addr hold the identical network-order 32-bit value, so byte
// extraction by shift is identical on both platforms (octet 1 == first dotted
// decimal component).
inline uint8_t RazaIpv4Octet(const in_addr& addr, unsigned nIndex)
{
	return static_cast< uint8_t >( ( addr.s_addr >> ( 8 * ( nIndex - 1 ) ) ) & 0xFFu );
}
inline void RazaSetIpv4Octet(in_addr& addr, unsigned nIndex, uint8_t nValue)
{
	const unsigned nShift = 8 * ( nIndex - 1 );
	addr.s_addr = ( addr.s_addr & ~( 0xFFu << nShift ) )
		| ( static_cast< uint32_t >( nValue ) << nShift );
}

// Unified UTC time conversion and last-error accessor. Pure standard C++20,
// identical on Windows and Unix; no OS-specific time API.
inline int RazaCompareFileTime(const FILETIME* pLeft, const FILETIME* pRight)
{
	const uint64_t nLeft  = pLeft  ? RazaFileTimeToU64( *pLeft )  : 0;
	const uint64_t nRight = pRight ? RazaFileTimeToU64( *pRight ) : 0;
	return ( nLeft < nRight ) ? -1 : ( nLeft > nRight ) ? 1 : 0;
}
inline int64_t RazaDaysFromCivil(int64_t nYear, unsigned nMonth, unsigned nDay)
{
	nYear -= ( nMonth <= 2 );
	const int64_t nEra = ( nYear >= 0 ? nYear : nYear - 399 ) / 400;
	const unsigned nYoe = static_cast< unsigned >( nYear - nEra * 400 );
	const unsigned nDoy = ( 153 * ( nMonth + ( nMonth > 2 ? -3 : 9 ) ) + 2 ) / 5 + nDay - 1;
	const unsigned nDoe = nYoe * 365 + nYoe / 4 - nYoe / 100 + nDoy;
	return nEra * 146097 + static_cast< int64_t >( nDoe ) - 719468;
}
inline uint64_t RazaFileTimeFromUnix(int64_t nUnixSec, uint32_t nMillis = 0)
{
	return static_cast< uint64_t >( nUnixSec + 11644473600LL ) * 10000000ULL
		+ static_cast< uint64_t >( nMillis ) * 10000ULL;
}
inline int64_t RazaUnixFromFileTime(uint64_t nFt)
{
	return static_cast< int64_t >( nFt / 10000000ULL ) - 11644473600LL;
}
inline void RazaGetSystemTimeAsFileTime(FILETIME* pFt)
{
	const auto nNow = std::chrono::system_clock::now().time_since_epoch();
	const int64_t nSec = std::chrono::duration_cast< std::chrono::seconds >( nNow ).count();
	const uint32_t nMs = static_cast< uint32_t >(
		std::chrono::duration_cast< std::chrono::milliseconds >( nNow ).count() % 1000 );
	RazaU64ToFileTime( RazaFileTimeFromUnix( nSec, nMs ), *pFt );
}
inline int RazaGmtime(std::tm* pTm, const std::time_t* pTime)
{
	static std::mutex s_oGmtimeLock;
	std::lock_guard< std::mutex > oLock( s_oGmtimeLock );
	std::tm* pResult = std::gmtime( pTime );
	if ( ! pResult || ! pTm ) return -1;
	*pTm = *pResult;
	return 0;
}
inline std::time_t RazaMkGmTime(std::tm* pTm)
{
	if ( ! pTm ) return static_cast< std::time_t >( -1 );
	const int64_t nDays = RazaDaysFromCivil(
		static_cast< int64_t >( pTm->tm_year ) + 1900,
		static_cast< unsigned >( pTm->tm_mon + 1 ),
		static_cast< unsigned >( pTm->tm_mday ) );
	return static_cast< std::time_t >( nDays * 86400
		+ static_cast< int64_t >( pTm->tm_hour ) * 3600
		+ static_cast< int64_t >( pTm->tm_min ) * 60
		+ static_cast< int64_t >( pTm->tm_sec ) );
}
inline bool RazaSystemTimeToFileTime(const SYSTEMTIME* pSt, FILETIME* pFt)
{
	if ( ! pSt || ! pFt ) return false;
	const int64_t nDays = RazaDaysFromCivil( pSt->wYear, pSt->wMonth, pSt->wDay );
	const int64_t nSec = nDays * 86400 + static_cast< int64_t >( pSt->wHour ) * 3600
		+ static_cast< int64_t >( pSt->wMinute ) * 60 + static_cast< int64_t >( pSt->wSecond );
	RazaU64ToFileTime( RazaFileTimeFromUnix( nSec, pSt->wMilliseconds ), *pFt );
	return true;
}
inline bool RazaFileTimeToSystemTime(const FILETIME* pFt, SYSTEMTIME* pSt)
{
	if ( ! pFt || ! pSt ) return false;
	const uint64_t nU64 = RazaFileTimeToU64( *pFt );
	std::time_t tValue = static_cast< std::time_t >( RazaUnixFromFileTime( nU64 ) );
	std::tm oTm = {};
	if ( RazaGmtime( &oTm, &tValue ) != 0 ) return false;
	pSt->wYear = static_cast< WORD >( oTm.tm_year + 1900 );
	pSt->wMonth = static_cast< WORD >( oTm.tm_mon + 1 );
	pSt->wDayOfWeek = static_cast< WORD >( oTm.tm_wday );
	pSt->wDay = static_cast< WORD >( oTm.tm_mday );
	pSt->wHour = static_cast< WORD >( oTm.tm_hour );
	pSt->wMinute = static_cast< WORD >( oTm.tm_min );
	pSt->wSecond = static_cast< WORD >( oTm.tm_sec );
	pSt->wMilliseconds = static_cast< WORD >( ( nU64 / 10000ULL ) % 1000ULL );
	return true;
}
inline void RazaGetSystemTime(SYSTEMTIME* pSt)
{
	FILETIME ft = {};
	RazaGetSystemTimeAsFileTime( &ft );
	RazaFileTimeToSystemTime( &ft, pSt );
}
inline void RazaGetLocalTime(SYSTEMTIME* pSt)
{
	RazaGetSystemTime( pSt );
}
inline uint32_t RazaGetLastError()
{
	return static_cast< uint32_t >( errno );
}
inline void RazaSetLastError(uint32_t dwError)
{
	errno = static_cast< int >( dwError );
}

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

inline int RazaStrICmp(const char* a, const char* b)
{
	if ( a == b ) return 0;
	if ( ! a ) return -1;
	if ( ! b ) return 1;
	while ( *a && *b )
	{
		int ca = std::tolower( static_cast< unsigned char >( *a++ ) );
		int cb = std::tolower( static_cast< unsigned char >( *b++ ) );
		if ( ca != cb ) return ca - cb;
	}
	return std::tolower( static_cast< unsigned char >( *a ) )
		- std::tolower( static_cast< unsigned char >( *b ) );
}
inline int RazaStrNICmp(const char* a, const char* b, size_t n)
{
	if ( a == b || n == 0 ) return 0;
	if ( ! a ) return -1;
	if ( ! b ) return 1;
	for ( size_t i = 0; i < n; ++i )
	{
		int ca = std::tolower( static_cast< unsigned char >( a[ i ] ) );
		int cb = std::tolower( static_cast< unsigned char >( b[ i ] ) );
		if ( ca != cb ) return ca - cb;
		if ( ca == 0 ) break;
	}
	return 0;
}

inline int RazaStrToInt(const wchar_t* s)
{
	return s ? (int)wcstol( s, NULL, 10 ) : 0;
}

inline double RazaStrToDouble(const wchar_t* s)
{
	return s ? std::wcstod( s, NULL ) : 0.0;
}
inline void RazaSetAddrUnspecified(in6_addr* addr)
{
	if ( addr ) std::memset( addr, 0, sizeof( *addr ) );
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

#include <Hashes.hpp>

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

std::wstring GetErrorString(uint32_t dwError);

inline void VerifyFileAccess(RazaFileHandle hFile, const wchar_t* pszFile)
{
#ifdef _DEBUG
	if ( hFile == RazaInvalidFile )
		wprintf( L"File error \"%s\": %s", pszFile,
			RazaUtf8ToUtf16( uv_strerror( uv_translate_sys_error( errno ) ) ).c_str() );
#else
	( void )hFile; ( void )pszFile;
#endif
}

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
	if ( ! pszFile || ! pszFile[ 0 ] ) return false;
	const std::string sUtf8 = RazaUtf16ToUtf8( pszFile );
	uv_fs_t oReq = {};
	if ( uv_fs_stat( nullptr, &oReq, sUtf8.c_str(), nullptr ) < 0 )
	{
		uv_fs_req_cleanup( &oReq );
		return false;
	}
	const uint64_t nMtimeMs = static_cast< uint64_t >( oReq.statbuf.st_mtim.tv_sec ) * 1000ull +
		static_cast< uint64_t >( oReq.statbuf.st_mtim.tv_nsec / 1000000 );
	uv_fs_req_cleanup( &oReq );
	const int64_t nowMs = std::chrono::duration_cast< std::chrono::milliseconds >(
		std::chrono::system_clock::now().time_since_epoch() ).count();
	return ( nowMs - static_cast< int64_t >( nMilliseconds ) ) <= static_cast< int64_t >( nMtimeMs );
}

inline QWORD GetFileSize(const wchar_t* pszFile)
{
	if ( ! pszFile || ! pszFile[ 0 ] ) return SIZE_UNKNOWN;
	const std::string sUtf8 = RazaUtf16ToUtf8( pszFile );
	uv_fs_t oReq = {};
	const int nResult = uv_fs_stat( nullptr, &oReq, sUtf8.c_str(), nullptr );
	const QWORD nSize = nResult < 0 ? SIZE_UNKNOWN : static_cast< QWORD >( oReq.statbuf.st_size );
	uv_fs_req_cleanup( &oReq );
	return nSize;
}

// Unified OS version capability checks (legacy XP/Vista half-open limit logic).
inline bool RazaIsOsAtLeast(uint32_t nMajor, uint32_t nMinor, uint32_t nServicePack)
{
#if RAZA_POSIX_SOCKETS
	( void )nMajor; ( void )nMinor; ( void )nServicePack;
	return true;
#else
	OSVERSIONINFOEX oInfo = { sizeof( oInfo ) };
	oInfo.dwMajorVersion = nMajor;
	oInfo.dwMinorVersion = nMinor;
	oInfo.wServicePackMajor = static_cast< WORD >( nServicePack );
	const uint64_t nMask = VerSetConditionMask(
		VerSetConditionMask(
			VerSetConditionMask( 0, VER_MAJORVERSION, VER_GREATER_EQUAL ),
			VER_MINORVERSION, VER_GREATER_EQUAL ),
		VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL );
	return VerifyVersionInfo( &oInfo,
		VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, nMask ) != FALSE;
#endif
}

inline bool RazaIsWorkstation()
{
#if RAZA_POSIX_SOCKETS
	return true;
#else
	OSVERSIONINFOEX oInfo = { sizeof( oInfo ) };
	oInfo.wProductType = VER_NT_WORKSTATION;
	return VerifyVersionInfo( &oInfo, VER_PRODUCT_TYPE,
		VerSetConditionMask( 0, VER_PRODUCT_TYPE, VER_EQUAL ) ) != FALSE;
#endif
}

// Unified administrator/elevated privilege check.
inline bool RazaIsRunAsAdmin()
{
#if RAZA_POSIX_SOCKETS
	return geteuid() == 0;
#else
	BOOL bIsAdmin = FALSE;
	PSID pAdministratorsGroup = NULL;
	SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
	if ( AllocateAndInitializeSid( &NtAuthority, 2,
		SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
		0, 0, 0, 0, 0, 0, &pAdministratorsGroup ) )
	{
		CheckTokenMembership( NULL, pAdministratorsGroup, &bIsAdmin );
		FreeSid( pAdministratorsGroup );
	}
	return bIsAdmin != FALSE;
#endif
}

// Unified .ini-style profile string reader (used by .url internet shortcuts).
inline uint32_t RazaGetPrivateProfileString(const wchar_t* pszSection,
	const wchar_t* pszKey, const wchar_t* pszDefault, wchar_t* pszOut,
	uint32_t nOutSize, const wchar_t* pszFile)
{
	if ( ! pszOut || ! nOutSize ) return 0;
	std::wstring sValue = pszDefault ? pszDefault : L"";
	if ( pszFile )
	{
		std::ifstream oFile( RazaUtf16ToUtf8( pszFile ) );
		std::string sLine;
		bool bInSection = false;
		const std::string sSection = RazaUtf16ToUtf8( pszSection );
		const std::string sKey = RazaUtf16ToUtf8( pszKey );
		while ( std::getline( oFile, sLine ) )
		{
			while ( ! sLine.empty() && ( sLine.back() == '\r' || sLine.back() == '\n' ) )
				sLine.pop_back();
			const size_t nFirst = sLine.find_first_not_of( " \t" );
			if ( nFirst == std::string::npos ) continue;
			if ( sLine[ nFirst ] == '[' )
			{
				const size_t nEnd = sLine.find( ']', nFirst );
				bInSection = ( nEnd != std::string::npos ) &&
					( sLine.substr( nFirst + 1, nEnd - nFirst - 1 ) == sSection );
				continue;
			}
			if ( ! bInSection ) continue;
			const size_t nEq = sLine.find( '=', nFirst );
			if ( nEq == std::string::npos ) continue;
			size_t nKeyEnd = nEq;
			while ( nKeyEnd > nFirst && ( sLine[ nKeyEnd - 1 ] == ' ' || sLine[ nKeyEnd - 1 ] == '\t' ) )
				--nKeyEnd;
			if ( sLine.substr( nFirst, nKeyEnd - nFirst ) == sKey )
			{
				size_t nValStart = sLine.find_first_not_of( " \t", nEq + 1 );
				if ( nValStart == std::string::npos ) nValStart = sLine.size();
				sValue = RazaUtf8ToUtf16( sLine.substr( nValStart ).c_str() );
				break;
			}
		}
	}
	const uint32_t nCopy = static_cast< uint32_t >( std::min< size_t >( sValue.size(), nOutSize - 1 ) );
	std::memcpy( pszOut, sValue.data(), nCopy * sizeof( wchar_t ) );
	pszOut[ nCopy ] = 0;
	return nCopy;
}

// Unified physical memory query (total and available bytes).
inline void RazaGetMemoryStatus(uint64_t& nTotalPhys, uint64_t& nAvailPhys)
{
	nTotalPhys = 0;
	nAvailPhys = 0;
#if RAZA_POSIX_SOCKETS
	std::ifstream oFile( "/proc/meminfo" );
	std::string sLine;
	while ( std::getline( oFile, sLine ) )
	{
		uint64_t nKb = 0;
		if ( sLine.rfind( "MemTotal:", 0 ) == 0 )
		{
			if ( std::istringstream( sLine.substr( 9 ) ) >> nKb ) nTotalPhys = nKb * 1024ull;
		}
		else if ( sLine.rfind( "MemAvailable:", 0 ) == 0 )
		{
			if ( std::istringstream( sLine.substr( 13 ) ) >> nKb ) nAvailPhys = nKb * 1024ull;
		}
	}
#else
	MEMORYSTATUSEX oStatus = { sizeof( MEMORYSTATUSEX ) };
	if ( GlobalMemoryStatusEx( &oStatus ) )
	{
		nTotalPhys = oStatus.ullTotalPhys;
		nAvailPhys = oStatus.ullAvailPhys;
	}
#endif
}

// Unified Shift-key query (headless builds never receive local keyboard input).
inline bool RazaIsShiftPressed()
{
#if RAZA_POSIX_SOCKETS
	return false;
#else
	return ( GetAsyncKeyState( VK_SHIFT ) & 0x8000 ) != 0;
#endif
}

// Unified sleep-prevention hint used while the network thread is active.
inline void RazaSetSystemAwake(bool bAwake)
{
#if ! RAZA_POSIX_SOCKETS
	SetThreadExecutionState( bAwake ? ( ES_SYSTEM_REQUIRED | ES_CONTINUOUS ) : ES_CONTINUOUS );
#else
	( void )bAwake;
#endif
}

// Unified CT_CTYPE3 character classification (identical GDF keyword rules on
// Windows and Unix; does not depend on OS NLS tables or process locale).
inline constexpr uint16_t RAZA_C3_NOTAPPLICABLE = 0x0000;
inline constexpr uint16_t RAZA_C3_ALPHA         = 0x0001;
inline constexpr uint16_t RAZA_C3_DIACRITIC     = 0x0002;
inline constexpr uint16_t RAZA_C3_SYMBOL        = 0x0008;
inline constexpr uint16_t RAZA_C3_KATAKANA      = 0x0010;
inline constexpr uint16_t RAZA_C3_HIRAGANA      = 0x0020;
inline constexpr uint16_t RAZA_C3_IDEOGRAPH     = 0x0040;
inline constexpr uint16_t RAZA_C3_HIGHSURROGATE = 0x0200;
inline constexpr uint16_t RAZA_C3_LOWSURROGATE  = 0x0400;

inline uint16_t RazaGetStringType3(wchar_t nChar)
{
	const uint32_t c = static_cast< uint32_t >( nChar );
	if ( c >= 0xD800 && c <= 0xDBFF ) return RAZA_C3_HIGHSURROGATE;
	if ( c >= 0xDC00 && c <= 0xDFFF ) return RAZA_C3_LOWSURROGATE;
	if ( c >= 0x3041 && c <= 0x3096 ) return RAZA_C3_HIRAGANA | RAZA_C3_ALPHA;
	if ( ( c >= 0x30A1 && c <= 0x30FA ) || ( c >= 0x31F0 && c <= 0x31FF ) ||
		( c >= 0xFF66 && c <= 0xFF9D ) ) return RAZA_C3_KATAKANA | RAZA_C3_ALPHA;
	if ( ( c >= 0x3400 && c <= 0x4DBF ) || ( c >= 0x4E00 && c <= 0x9FFF ) ||
		( c >= 0xF900 && c <= 0xFAFF ) ) return RAZA_C3_IDEOGRAPH | RAZA_C3_ALPHA;
	if ( ( c >= 0x0300 && c <= 0x036F ) || c == 0x3099 || c == 0x309A )
		return RAZA_C3_DIACRITIC;
	if ( std::iswalpha( nChar ) ) return RAZA_C3_ALPHA;
	return RAZA_C3_NOTAPPLICABLE;
}

// Windows SDK rpcndr.h defines "small" as a MIDL keyword; undo it so
// portable C++ identifiers (e.g. FileFragments) remain valid.
#if defined(small)
#undef small
#endif

// Headless diagnostic output; never displays a modal dialog
INT_PTR MsgBox(const wchar_t* lpszText, UINT nType = MB_OK);

