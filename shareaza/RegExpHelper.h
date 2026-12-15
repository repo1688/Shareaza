#pragma once

#include <string>
#include <regex>

// 原 RegExp 静态库的内联替代：统一使用 std::regex 的 ECMAScript 语法与大小写不敏感匹配。

namespace RegExp
{

inline BOOL Match(LPCTSTR szRegExp, LPCTSTR szContent)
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

inline size_t Split(LPCTSTR szRegExp, LPCTSTR szContent, LPTSTR* pszResult)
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
					const std::wstring& sMatch = results.str( i );
					memcpy( p, sMatch.c_str(), ( sMatch.size() + 1 ) * sizeof( wchar_t ) );
					p += sMatch.size() + 1;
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
