#pragma once

#include <string>
#include <regex>

// 原 RegExp 静态库的内联替代：统一使用 std::regex 的 ECMAScript 语法与大小写不敏感匹配。

namespace RegExp
{

inline BOOL Match(const wchar_t* szRegExp, const wchar_t* szContent)
{
	try
	{
		const std::wregex regExpPattern( szRegExp,
			std::regex_constants::ECMAScript | std::regex_constants::icase );
		if ( std::regex_search( szContent, regExpPattern ) )
			return TRUE;
	}
	catch (...)
	{
	}

	return FALSE;
}

inline size_t Split(const wchar_t* szRegExp, const wchar_t* szContent, wchar_t** pszResult)
{
	try
	{
		const std::wregex regExpPattern( szRegExp,
			std::regex_constants::ECMAScript | std::regex_constants::icase );
		std::wcmatch results;

		if ( std::regex_search( szContent, results, regExpPattern ) )
		{
			const size_t nCount = results.size();
			size_t len = 0;

			for ( size_t i = 0; i < nCount; ++i )
			{
				len += results.str( i ).size() + 1;
			}

			if ( wchar_t* p = (wchar_t*)GlobalAlloc( GPTR, len * sizeof( wchar_t ) ) )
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
