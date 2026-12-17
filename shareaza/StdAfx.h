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
#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS	// Makes certain ATL CString constructors explicit, preventing any unintentional conversions
#define _ATL_CSTRING_NO_CRT

#pragma warning ( push )			// Suppress Microsoft warnings

#pragma warning ( disable : 4302 )	// afxwin4.inl : 'type cast' : truncation from 'HIMAGELIST' to 'WCHAR'
#pragma warning ( disable : 4668 )	// 'symbol' is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning ( disable : 4917 )	// ocidl.h : 'symbol' a GUID can only be associated with a class, interface or namespace
#pragma warning ( disable : 4371 )	// boost : layout of class may have changed from a previous version of the compiler due to better packing of member
#pragma warning ( disable : 4987 )	// nonstandard extension used: 'throw (...)'
#pragma warning ( disable : 4996 )	// Function call with parameters that may be unsafe


//
// MFC
//

#include <afxwin.h>			// MFC core and standard components
#include <afxglobals.h>		// MFC afxGlobalData
#include <afxcmn.h>			// MFC support for Windows Common Controls
#include <afxdtctl.h>		// MFC date & time controls
#include <afxext.h>			// MFC extensions
#include <afxhtml.h>		// MFC HTML
#include <afxmt.h>			// MFC threads
#include <afxocc.h>			// MDC OCC
#include <afxole.h>			// MFC OLE
#include <afxpriv.h>		// MFC internals
#include <afxtempl.h>		// MFC templates
#include <../src/mfc/afximpl.h>

//
// ATL
//

#include <atlcoll.h>		// Collection classes
#include <atlfile.h>		// Thin file classes
#include <atltime.h>		// Time classes
#include <atlsafe.h>		// CComSafeArray class

//
// WIN32
//

#include <commoncontrols.h>	// IImageList interfaces
#include <dde.h>			// DDE
#include <ddeml.h>			// DDE
#include <exdispid.h>		// Internet Explorer DISPIDs
#include <iphlpapi.h>		// IP Stack
#include <math.h>			// Math
#include <mmsystem.h>		// Multimedia
#include <msidefs.h>		// Windows Installer
#include <msiquery.h>		// Windows Installer
#include <mstask.h>			// Task Scheduler 1.0 interfaces
#include <natupnp.h>		// NAT UPnP interfaces
#include <netfw.h>			// Windows Firewall interfaces
#include <powrprof.h>		// The power policy applicator
#include <propkey.h>
#include <propvarutil.h>
#include <ras.h>
#include <security.h>		// For security aware components
#include <shlwapi.h>		// Windows Shell API
#include <taskschd.h>		// Task Scheduler 2.0 interfaces
#include <upnp.h>			// Control Point API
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
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <limits>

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

#pragma warning ( pop )

//
// MFC 移除阶段 1：诊断宏自实现（替换 MFC 版 TRACE/ASSERT/VERIFY/ASSERT_VALID/DEBUG_ONLY）
//
// MFC 版依赖 AFX 线程本地状态（AFX_MODULE_THREAD_STATE）与 MFC 内部调试实现；
// 阶段 3 线程模型替换后工作线程不再是 CWinThread，须先提供等价诊断能力。
// 语义与 MFC 对齐：Release 下 ASSERT/TRACE/ASSERT_VALID 不求值参数，VERIFY 恒求值，DEBUG_ONLY 丢弃代码。
//

#include <stdio.h>
#include <tchar.h>

#ifdef _DEBUG
	inline void RazaReportAssert(LPCTSTR pszExpr, LPCTSTR pszFile, int nLine)
	{
		TCHAR szBuffer[2048];
		_sntprintf_s( szBuffer, _countof(szBuffer), _TRUNCATE,
			_T("Assertion failed: %s\n  file: %s\n  line: %d\n"), pszExpr, pszFile, nLine );
		::OutputDebugString( szBuffer );
		__debugbreak();
	}
#endif

	inline void __cdecl RazaTrace(LPCSTR pszFormat, ...)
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
		return ( reinterpret_cast< const BYTE* >( pAddress ) + nLength <=
			reinterpret_cast< const BYTE* >( mbi.BaseAddress ) + mbi.RegionSize );
#else
		( void )pAddress; ( void )nLength; ( void )bWrite;
		return true;
#endif
	}

#undef TRACE
#undef ASSERT
#undef VERIFY
#undef ASSERT_VALID
#undef DEBUG_ONLY

#ifdef _DEBUG
	#define TRACE				::RazaTrace
	#define ASSERT(expr)		do { if ( !(expr) ) ::RazaReportAssert( _T(#expr), _T(__FILE__), __LINE__ ); } while (0)
	#define VERIFY(expr)		ASSERT( expr )
	#define ASSERT_VALID(pOb)	do { ASSERT( (pOb) != NULL ); if ( (pOb) != NULL ) (pOb)->AssertValid(); } while (0)
	#define DEBUG_ONLY(code)	code
#else
	#define TRACE(...)			((void)0)
	#define ASSERT(expr)		((void)0)
	#define VERIFY(expr)		((void)(expr))
	#define ASSERT_VALID(pOb)	((void)0)
	#define DEBUG_ONLY(code)
#endif

#include "MinMax.hpp"

// MFC 移除阶段 3.1：原生同步原语（替代 afxmt.h 的 CSyncObject/CCriticalSection/CMutex/CEvent/CSingleLock）
// 注意：必须在诊断宏块之后包含，SyncPrimitives.h 内的 ASSERT 才能命中本文件的自有实现。
#include "SyncPrimitives.h"

#include "augment/augment.hpp"
using augment::implicit_cast;
using augment::auto_ptr;
using augment::auto_array;
using augment::IUnknownImplementation;

#include "../HashLib/HashLib.h"

#include "RegExpHelper.h"

typedef CString StringType;

// Case insensitive string to string map
typedef CAtlMap< CString, CString, CStringElementTraitsI< CString > > CStringIMap;
typedef CAtlList< CString, CStringElementTraitsI< CString > > CStringIList;

//! \brief Hash function needed for CMap with const CString& as ARG_KEY.

template<>
AFX_INLINE UINT AFXAPI HashKey(const CStringW& key)
{
	UINT nHash = 0;
	const wchar_t* pszKey = key;
	for ( int nSize = key.GetLength(); nSize; ++pszKey, --nSize )
	{
		nHash = ( nHash << 5 ) + nHash + *pszKey;
	}
	return nHash;
}

template<>
AFX_INLINE UINT AFXAPI HashKey(const CStringA& key)
{
	UINT nHash = 0;
	const char* pszKey = key;
	for ( int nSize = key.GetLength(); nSize; ++pszKey, --nSize )
	{
		nHash = ( nHash << 5 ) + nHash + *pszKey;
	}
	return nHash;
}

template<>
AFX_INLINE BOOL AFXAPI CompareElements(const IN_ADDR* pElement1, const IN_ADDR* pElement2)
{
	return pElement1->s_addr == pElement2->s_addr;
}

template<>
AFX_INLINE UINT AFXAPI HashKey(const IN_ADDR& key)
{
	return key.s_addr;
}

#ifdef _WIN64

template<>
AFX_INLINE UINT AFXAPI HashKey( void* key )
{
	return HashKey< __int64 >( (__int64)key );
}

template<>
AFX_INLINE UINT AFXAPI HashKey( HICON key )
{
	return HashKey< __int64 >( (__int64)key );
}

template<>
AFX_INLINE UINT AFXAPI HashKey( LPUNKNOWN key )
{
	return HashKey< __int64 >( (__int64)key );
}

#endif // _WIN64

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
#define MSG_INFO					0x0003
#define MSG_DEBUG				0x0004

// Log facility
#define MSG_FACILITY_MASK		0xff00
#define MSG_FACILITY_DEFAULT		0x0000
#define MSG_FACILITY_SEARCH		0x0100
#define MSG_FACILITY_INCOMING	0x0200
#define MSG_FACILITY_OUTGOING	0x0300

// Show message in tray also
#define MSG_TRAY					0x0010

//
// Smaller type check fix (/RTCc)
//

#ifdef _DEBUG
	#undef GetRValue
	#define GetRValue(rgb)      ((BYTE)( (rgb)        & 0xff))
	#undef GetGValue
	#define GetGValue(rgb)      ((BYTE)(((rgb) >>  8) & 0xff))
	#undef GetBValue
	#define GetBValue(rgb)      ((BYTE)(((rgb) >> 16) & 0xff))
#endif

//
// 64-bit type
//

typedef unsigned __int64 QWORD;

const QWORD SIZE_UNKNOWN = ~0ull;

#define	MAKEDWORD(a,b)	((DWORD) (((a)) | ((DWORD) ((b))) << 16))
#define	MAKEQWORD(a,b)	((QWORD) (((a)) | ((QWORD) ((b))) << 32))

inline CArchive& AFXAPI operator<<(CArchive& ar, const TRISTATE& n)
{
	int tmp = static_cast< int >( n );
	return ar << tmp;
}

inline CArchive& AFXAPI operator>>(CArchive& ar, TRISTATE& n)
{
	int tmp;
	ar >> tmp;
	n = static_cast< TRISTATE >( tmp );
	return ar;
}

#pragma pack( push, 1 )

typedef struct _ICONDIRENTRY
{
	BYTE        bWidth;          // Width, in pixels, of the image
	BYTE        bHeight;         // Height, in pixels, of the image
	BYTE        bColorCount;     // Number of colors in image (0 if >=8bpp)
	BYTE        bReserved;       // Reserved ( must be 0)
	WORD        wPlanes;         // Color Planes
	WORD        wBitCount;       // Bits per pixel
	DWORD       dwBytesInRes;    // How many bytes in this resource?
	DWORD       dwImageOffset;   // Where in the file is this image?
} ICONDIRENTRY, *LPICONDIRENTRY;

typedef struct _GRPICONDIRENTRY
{
	BYTE   bWidth;               // Width, in pixels, of the image
	BYTE   bHeight;              // Height, in pixels, of the image
	BYTE   bColorCount;          // Number of colors in image (0 if >=8bpp)
	BYTE   bReserved;            // Reserved
	WORD   wPlanes;              // Color Planes
	WORD   wBitCount;            // Bits per pixel
	DWORD  dwBytesInRes;         // how many bytes in this resource?
	WORD   nID;                  // the ID
} GRPICONDIRENTRY, *LPGRPICONDIRENTRY;

typedef struct _ICONDIR
{
	WORD           idReserved;   // Reserved (must be 0)
	WORD           idType;       // Resource Type (1 for icons)
	WORD           idCount;      // How many images?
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
extern const LPCTSTR protocolNames[];
// Protocol short names (4 symbols max)
extern const LPCTSTR protocolAbbr[];
// Protocol resource IDs (for icons)
extern const UINT protocolIDs[];
// Protocol default ports
extern const WORD protocolPorts[];

inline PROTOCOLID& operator++(PROTOCOLID& arg)
{
	ASSERT( arg < PROTOCOL_LAST );
	arg = PROTOCOLID( arg + 1 );
	return arg;
}

inline PROTOCOLID& operator--(PROTOCOLID& arg)
{
	ASSERT( arg > PROTOCOL_ANY );
	arg = PROTOCOLID( arg - 1 );
	return arg;
}

inline CArchive& operator<<(CArchive& ar, const PROTOCOLID& rhs)
{
	int value = rhs;
	return ar << value;
}

inline CArchive& operator>>(CArchive& ar, PROTOCOLID& rhs)
{
	int value;
	ar >> value;
	if ( !( value >= PROTOCOL_ANY && value < PROTOCOL_LAST ) )
		AfxThrowUserException();
	rhs = ( value >= PROTOCOL_ANY && value < PROTOCOL_LAST ) ?
		PROTOCOLID( value ) : PROTOCOL_NULL;
	return ar;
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
		TCHAR szAssumeBuf[1024] = {}; \
		_sntprintf_s( szAssumeBuf, _countof(szAssumeBuf), _TRUNCATE, \
			_T("%hs\n\nThis code must be protected by " #lock "!"), __FILE__ ); \
		::RazaReportAssert( szAssumeBuf, _T(__FILE__), __LINE__ ); }

	// Assume we already entered to this lock only once
	#define ASSUME_SINGLE_LOCK(lock) \
	if ( (lock).m_nEnterCount != 1 || (lock).m_nThreadId != (LONG)GetCurrentThreadId() ) { \
		TCHAR szAssumeBuf[1024] = {}; \
		_sntprintf_s( szAssumeBuf, _countof(szAssumeBuf), _TRUNCATE, \
			_T("%hs\n\nThis code must be protected by " #lock "!"), __FILE__ ); \
		::RazaReportAssert( szAssumeBuf, _T(__FILE__), __LINE__ ); }

	class CMutexEx : public CRazaMutex
	{
	public:
		CMutexEx(BOOL bInitiallyOwn = FALSE, LPCTSTR lpszName = NULL, LPSECURITY_ATTRIBUTES lpsaAttribute = NULL)
			: CRazaMutex( bInitiallyOwn, lpszName, lpsaAttribute )
			, m_nThreadId( 0 )
			, m_nEnterCount( 0 )
		{
		}

		virtual BOOL Lock(DWORD dwTimeout = INFINITE)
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
			DWORD err = GetLastError(); \
			theApp.Message( MSG_DEBUG, _T("File error \"%s\": %s (0x%08x)"), \
				LPCTSTR( f ), LPCTSTR( GetErrorString( err ) ), err ); \
		} \
	}
#else
	#define VERIFY_FILE_ACCESS(h,f) ((void)0);
#endif

template<>
struct std::less< CLSID > : public std::binary_function< CLSID, CLSID, bool >
{
	inline bool operator()(const CLSID& _Left, const CLSID& _Right) const throw()
	{
		return _Left.Data1 < _Right.Data1 || ( _Left.Data1 == _Right.Data1 &&
			( _Left.Data2 < _Right.Data2 || ( _Left.Data2 == _Right.Data2 &&
			( _Left.Data3 < _Right.Data3 || ( _Left.Data3 == _Right.Data3 &&
			( memcmp( _Left.Data4, _Right.Data4, 8 ) < 0 ) ) ) ) ) );
	}
};

template<>
struct std::less< CString > : public std::binary_function< CString, CString, bool>
{
	inline bool operator()(const CString& _Left, const CString& _Right) const throw()
	{
		return ( _Left.CompareNoCase( _Right ) < 0 );
	}
};

typedef std::set < CString > string_set;

#define IsIn(x,y) ((x.find((y)))!=(x.end()))

inline UINT ReadArchive(CArchive& ar, void* lpBuf, const UINT nMax)
{
	UINT nReaded = ar.Read( lpBuf, nMax );
	if ( nReaded != nMax )
		AfxThrowArchiveException( CArchiveException::endOfFile );
	return nReaded;
}

// The GetMicroCount function retrieves the number of microseconds that have elapsed
// since the application was started.
__int64 GetMicroCount();

// Produces the best hash table size for CMap::InitHashTable use
UINT GetBestHashTableSize(UINT nCount);

// Compute average of values collected by specified time
template< class T, DWORD dwMilliseconds >
class CTimeAverage
{
public:
	CTimeAverage()
	{
	}

	inline T operator()(T Val)
	{
		// Add new value
		DWORD dwNow = GetTickCount();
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
	typedef std::pair< T, DWORD > CAveragePair;
	typedef std::list< CAveragePair > CAverageList;
	CAverageList m_Data;

private:
	CTimeAverage(const CTimeAverage&);
	CTimeAverage* operator&() const;
	CTimeAverage& operator=(const CTimeAverage&);
};

// Simple PROPVARIANT wrapper
class CComPropVariant : public PROPVARIANT
{
public:
	inline CComPropVariant()
	{
		::PropVariantInit( this );
	}

	inline ~CComPropVariant()
	{
		Clear();
	}

	inline HRESULT Clear()
	{
		return ::PropVariantClear( this );
	}
};

template< class T >
inline void SafeRelease(CComPtr< T >& pObj) throw()
{
	__try
	{
		pObj.Release();
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		pObj.Detach();
	}
}

inline bool IsFileNewerThan(LPCTSTR pszFile, const QWORD nMilliseconds)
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

inline QWORD GetFileSize(LPCTSTR pszFile)
{
	WIN32_FILE_ATTRIBUTE_DATA fd = {};
	if ( pszFile && pszFile[ 0 ] && GetFileAttributesEx( ( pszFile[ 0 ] == _T('\\') ) ? pszFile : (LPCTSTR)( CString( _T("\\\\?\\") ) + pszFile ), GetFileExInfoStandard, &fd ) )
		return MAKEQWORD( fd.nFileSizeLow, fd.nFileSizeHigh );
	else
		return SIZE_UNKNOWN;
}

// Powered version of AfxMessageBox()
// nType				| *pnDefault
// MB_OK				| 0 - ask, 1 - IDOK
// MB_OKCANCEL			| 0 - ask, 1 - IDOK, 2 - IDCANCEL
// MB_ABORTRETRYIGNORE	| 0 - ask, 1 - IDABORT, 2 - IDRETRY, 3 - IDIGNORE
// MB_YESNOCANCEL		| 0 - ask, 1 - IDNO, 2 - IDYES, 3 - IDCANCEL
// MB_YESNO				| 0 - ask, 1 - IDNO, 2 - IDYES
// MB_RETRYCANCEL		| 0 - ask, 1 - IDRETRY, 2 - IDCANCEL
// MB_CANCELTRYCONTINUE	| 0 - ask, 1 - IDCANCEL, 2 - IDTRYAGAIN, 3 - IDCONTINUE
INT_PTR MsgBox(LPCTSTR lpszText, UINT nType = MB_OK, UINT nIDHelp = 0, DWORD* pnDefault = NULL, DWORD nTimer = 0);
INT_PTR MsgBox(UINT nIDPrompt, UINT nType = MB_OK, UINT nIDHelp = 0, DWORD* pnDefault = NULL, DWORD nTimer = 0);
#undef AfxMessageBox
#define AfxMessageBox MsgBox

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
