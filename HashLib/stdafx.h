#pragma once

// For /Wall
#pragma warning(disable:4668)
#pragma warning(disable:4820)
#pragma warning(disable:4548)

#define _WIN32_WINNT 0x0501
#include <SDKDDKVer.h>

#define STRICT
#define WIN32_LEAN_AND_MEAN
#define BOOST_USE_WINDOWS_H
#define _HAS_EXCEPTIONS 0

#include <windows.h>
#include <sal.h>	// __in/__out SAL annotations (mingw needs explicit include)

// windows.h 的 min/max 宏会破坏 std::min/std::max 调用，与 shareaza/StdAfx.h 保持一致
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#ifdef __cplusplus
#ifndef __in
#define __in		// mingw sal.h skips __in/__out in C++ mode
#endif
#ifndef __out
#define __out
#endif
#endif
#include <algorithm>

// define HASHLIB_USE_ASM for assembler use (several times faster)
