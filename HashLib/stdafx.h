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
#include <algorithm>

// define HASHLIB_USE_ASM for assembler use (several times faster)
