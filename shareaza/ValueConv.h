#pragma once

// 纯值转换辅助（UTF-8、Base64、时间、三态），供直接使用 tinyxml2 的代码调用。
// 这里不封装任何 XML 元素/文档读写，XML 一律直接调用 tinyxml2。

#include <cstdint>
#include <string>
#include <vector>

namespace Conv
{
	inline std::string Utf8(const std::wstring& str)
	{
		if ( str.empty() )
			return std::string();
		std::string a( CW2A( str.c_str(), CP_UTF8 ) );
		return std::string( a.c_str() );
	}

	inline std::string Utf8(const wchar_t* pszValue)
	{
		if ( pszValue == NULL || *pszValue == 0 )
			return std::string();
		std::string a( CW2A( pszValue, CP_UTF8 ) );
		return std::string( a.c_str() );
	}

	inline std::wstring Wide(const char* pszValue, int32_t nLength = -1)
	{
		if ( pszValue == NULL )
			return std::wstring();
		if ( nLength < 0 )
			return std::wstring( CA2W( pszValue, CP_UTF8 ) );
		if ( nLength == 0 )
			return std::wstring();

		int32_t nWide = MultiByteToWideChar( CP_UTF8, 0, pszValue, nLength, NULL, 0 );
		if ( nWide <= 0 )
			return std::wstring();

		std::wstring str;
		wchar_t* pszBuffer = ( str.resize( (std::max)( size_t( nWide ), str.size() ) ), &str[0] );
		MultiByteToWideChar( CP_UTF8, 0, pszValue, nLength, pszBuffer, nWide );
		str.resize( nWide );
		return str;
	}

	inline const char* Base64Alphabet()
	{
		return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	}

	inline std::string Base64Encode(const void* pData, size_t nLength)
	{
		if ( pData == NULL || nLength == 0 )
			return std::string();

		const uint8_t* pBytes = (const uint8_t*)pData;
		const char* pszAlpha = Base64Alphabet();
		std::string strData;
		strData.reserve( ( ( nLength + 2 ) / 3 ) * 4 );

		for ( size_t nPos = 0 ; nPos < nLength ; nPos += 3 )
		{
			const uint32_t nA = pBytes[ nPos ];
			const uint32_t nB = ( nPos + 1 < nLength ) ? pBytes[ nPos + 1 ] : 0;
			const uint32_t nC = ( nPos + 2 < nLength ) ? pBytes[ nPos + 2 ] : 0;
			const uint32_t nTriple = ( nA << 16 ) | ( nB << 8 ) | nC;

			strData += pszAlpha[ ( nTriple >> 18 ) & 0x3F ];
			strData += pszAlpha[ ( nTriple >> 12 ) & 0x3F ];
			strData += ( nPos + 1 < nLength ) ? pszAlpha[ ( nTriple >> 6 ) & 0x3F ] : '=';
			strData += ( nPos + 2 < nLength ) ? pszAlpha[ nTriple & 0x3F ] : '=';
		}

		return strData;
	}

	inline bool Base64Decode(const char* pszValue, std::vector<uint8_t>& oData)
	{
		oData.clear();
		if ( pszValue == NULL || *pszValue == 0 )
			return false;

		const char* pszAlpha = Base64Alphabet();
		int32_t aAutoTable[ 256 ];
		for ( int32_t i = 0 ; i < 256 ; i++ )
			aAutoTable[ i ] = -1;
		for ( int32_t i = 0 ; i < 64 ; i++ )
			aAutoTable[ (uint8_t)pszAlpha[ i ] ] = i;

		uint32_t nBuffer = 0;
		int32_t nBits = 0;

		for ( const char* pszChar = pszValue ; *pszChar ; ++pszChar )
		{
			const char c = *pszChar;
			if ( c == '=' )
				break;
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' )
				continue;

			const int32_t nValue = aAutoTable[ (uint8_t)c ];
			if ( nValue < 0 )
			{
				oData.clear();
				return false;
			}

			nBuffer = ( nBuffer << 6 ) | (uint32_t)nValue;
			nBits += 6;
			if ( nBits >= 8 )
			{
				nBits -= 8;
				oData.push_back( (uint8_t)( ( nBuffer >> nBits ) & 0xFF ) );
			}
		}

		return ! oData.empty();
	}

	inline std::string FileTimeToIso(const FILETIME& ft)
	{
		if ( ft.dwLowDateTime == 0 && ft.dwHighDateTime == 0 )
			return std::string();

		SYSTEMTIME st;
		if ( ! FileTimeToSystemTime( &ft, &st ) )
			return std::string();

		// 保留 100ns 精度：FileTimeToSystemTime 只有毫秒，余数从原始 tick 计算
		FILETIME ftBase = {};
		st.wMilliseconds = 0;
		if ( ! SystemTimeToFileTime( &st, &ftBase ) )
			return std::string();

		const uint64_t nTotal = ( (uint64_t)ft.dwHighDateTime << 32 ) | ft.dwLowDateTime;
		const uint64_t nBase = ( (uint64_t)ftBase.dwHighDateTime << 32 ) | ftBase.dwLowDateTime;
		if ( nTotal < nBase || nTotal - nBase >= 10000000ULL )
			return std::string();

		const uint32_t nFraction = (uint32_t)( nTotal - nBase );

		char szValue[48];
		_snprintf_s( szValue, sizeof( szValue ), _TRUNCATE,
			"%04u-%02u-%02uT%02u:%02u:%02u.%07uZ",
			st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, nFraction );
		return std::string( szValue );
	}

	inline bool IsoToFileTime(const char* pszValue, FILETIME& ft)
	{
		if ( pszValue == NULL || *pszValue == 0 )
			return false;

		uint32_t nYear = 0, nMonth = 0, nDay = 0, nHour = 0, nMinute = 0, nSecond = 0;
		int32_t nUsed = 0;
		if ( sscanf_s( pszValue, "%u-%u-%uT%u:%u:%u%n",
				&nYear, &nMonth, &nDay, &nHour, &nMinute, &nSecond, &nUsed ) < 6 )
			return false;

		uint32_t nFraction = 0;
		const char* pszFraction = pszValue + nUsed;
		if ( *pszFraction == '.' )
		{
			pszFraction++;
			int32_t nDigits = 0;
			for ( ; *pszFraction >= '0' && *pszFraction <= '9' ; pszFraction++ )
			{
				if ( nDigits < 7 )
				{
					nFraction = nFraction * 10 + (uint32_t)( *pszFraction - '0' );
					nDigits++;
				}
			}
			for ( ; nDigits < 7 ; nDigits++ )
				nFraction *= 10;
		}
		if ( *pszFraction != 'Z' && *pszFraction != 0 )
			return false;

		SYSTEMTIME st;
		ZeroMemory( &st, sizeof( st ) );
		st.wYear	= (uint16_t)nYear;
		st.wMonth	= (uint16_t)nMonth;
		st.wDay		= (uint16_t)nDay;
		st.wHour	= (uint16_t)nHour;
		st.wMinute	= (uint16_t)nMinute;
		st.wSecond	= (uint16_t)nSecond;

		FILETIME ftBase = {};
		if ( ! SystemTimeToFileTime( &st, &ftBase ) )
			return false;

		const uint64_t nBase = ( (uint64_t)ftBase.dwHighDateTime << 32 ) | ftBase.dwLowDateTime;
		const uint64_t nTotal = nBase + nFraction;

		ft.dwLowDateTime  = (uint32_t)( nTotal & 0xFFFFFFFFULL );
		ft.dwHighDateTime = (uint32_t)( nTotal >> 32 );
		return true;
	}

	inline const char* TriToStr(TRISTATE nValue)
	{
		return ( nValue == TRI_TRUE ) ? "true" : ( ( nValue == TRI_FALSE ) ? "false" : "unknown" );
	}

	inline TRISTATE StrToTri(const char* pszValue, TRISTATE nDefault = TRI_UNKNOWN)
	{
		if ( pszValue == NULL || *pszValue == 0 )
			return nDefault;
		if ( ! _stricmp( pszValue, "true" ) || ! _stricmp( pszValue, "yes" ) || ! strcmp( pszValue, "1" ) )
			return TRI_TRUE;
		if ( ! _stricmp( pszValue, "false" ) || ! _stricmp( pszValue, "no" ) || ! strcmp( pszValue, "0" ) )
			return TRI_FALSE;
		return nDefault;
	}

	inline std::string UnixTimeToIso(uint32_t tValue)
	{
		if ( tValue == 0 )
			return std::string();

		time_t tTime = (time_t)tValue;
		tm oTime = {};
		if ( gmtime_s( &oTime, &tTime ) != 0 )
			return std::string();

		char szValue[32];
		_snprintf_s( szValue, sizeof( szValue ), _TRUNCATE, "%04d-%02d-%02dT%02d:%02d:%02dZ",
			oTime.tm_year + 1900, oTime.tm_mon + 1, oTime.tm_mday,
			oTime.tm_hour, oTime.tm_min, oTime.tm_sec );
		return std::string( szValue );
	}

	inline uint32_t IsoToUnixTime(const char* pszValue)
	{
		if ( pszValue == NULL || *pszValue == 0 )
			return 0;

		int32_t nYear = 0, nMonth = 0, nDay = 0, nHour = 0, nMinute = 0, nSecond = 0;
		if ( sscanf_s( pszValue, "%d-%d-%dT%d:%d:%d",
				&nYear, &nMonth, &nDay, &nHour, &nMinute, &nSecond ) != 6 )
			return 0;
		if ( nYear < 1970 || nMonth < 1 || nMonth > 12 || nDay < 1 || nDay > 31 )
			return 0;

		tm oTime = {};
		oTime.tm_year = nYear - 1900;
		oTime.tm_mon = nMonth - 1;
		oTime.tm_mday = nDay;
		oTime.tm_hour = nHour;
		oTime.tm_min = nMinute;
		oTime.tm_sec = nSecond;

		const time_t tValue = _mkgmtime( &oTime );
		return ( tValue == (time_t)-1 ) ? 0 : (uint32_t)tValue;
	}
}
