#ifndef HASHLIB_API
#if defined(HASHLIB_STATICLIB)
#define HASHLIB_API
#elif defined(HASHLIB_EXPORTS)
#define HASHLIB_API __declspec(dllexport)
#else
#define HASHLIB_API __declspec(dllimport)
#endif
#endif

#pragma warning( push )
#pragma warning( disable: 4985 ) // 'ceil': attributes not present on previous declaration.

#include "Utility.hpp"

#include "SHA.h"
#include "MD4.h"
#include "MD5.h"
#include "TigerTree.h"
#include "ED2K.h"

#pragma warning( pop )
