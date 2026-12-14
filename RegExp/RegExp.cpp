#include "stdafx.h"
#include "RegExp.h"

extern "C" BOOL WINAPI DllMain(HINSTANCE /*hInstance*/, DWORD /*dwReason*/, LPVOID /*lpReserved*/)
{
    return TRUE; 
}

namespace RegExp
{

REGEXP_API BOOL Match(LPCTSTR szRegExp, LPCTSTR szContent)
{
	try
	{
		const std::wstring sRegExp( (LPCWSTR)CT2CW( szRegExp ) );
		const std::wregex regExpPattern( sRegExp,
			std::regex_constants::ECMAScript | std::regex_constants::icase );
		const std::wstring sContent( (LPCWSTR)CT2CW( szContent ) );
		if ( std::regex_search( sContent, regExpPattern ) )
			return TRUE;
	}
	catch (...)
	{
	}
	return FALSE;
}

REGEXP_API size_t Split(LPCTSTR szRegExp, LPCTSTR szContent, LPTSTR* pszResult)
{
	try
	{
		const std::wstring sRegExp( (LPCWSTR)CT2CW( szRegExp ) );
		const std::wregex regExpPattern( sRegExp,
			std::regex_constants::ECMAScript | std::regex_constants::icase );
		const std::wstring sContent( (LPCWSTR)CT2CW( szContent ) );
		std::wsmatch results;
		if ( std::regex_search( sContent, results, regExpPattern ) )
		{
			const size_t nCount = results.size();
			size_t len = 0;
			for ( size_t i = 0; i < nCount; ++i )
			{
				len += results.str( i ).size() + 1;
			}
			if ( LPTSTR p = (LPTSTR)GlobalAlloc( GPTR, len * sizeof( wchar_t ) ) )
			{
				*pszResult = p;
				for ( size_t i = 0; i < nCount; ++i )
				{
					wcscpy_s( p, len - ( p - *pszResult ), results.str( i ).c_str() );
					p += results.str( i ).size() + 1;
				}
				return nCount;
			}
		}
	}
	catch (...)
	{
	}
	*pszResult = NULL;
	return 0;
}

};
