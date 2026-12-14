#pragma once

#include "targetver.h"

#define WIN32_LEAN_AND_MEAN

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#pragma warning(disable:4350) // behavior change
#pragma warning(disable:4365) // conversion from '' to '', signed/unsigned mismatch
#pragma warning(disable:4548) // expression before comma has no effect; expected expression with side-effect
#pragma warning(disable:4668) // is not defined as a preprocessor macro, replacing with '0' for '#if/#elif'
#pragma warning(disable:4710) // function not inlined
#pragma warning(disable:4820) // X bytes padding added after data member 'Y'

#include <atlconv.h>
#include <tchar.h>

#include <string>
#include <regex>

using namespace ATL;
