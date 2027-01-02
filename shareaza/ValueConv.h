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
		return UTF8Encode( str );
	}

	inline std::string Utf8(const wchar_t* pszValue)
	{
		if ( pszValue == nullptr || *pszValue == 0 )
			return std::string();
		return UTF8Encode( pszValue, (int32_t)wcslen( pszValue ) );
	}

	inline std::wstring Wide(const char* pszValue, int32_t nLength = -1)
	{
		if ( pszValue == nullptr )
			return std::wstring();
		if ( nLength < 0 )
			return UTF8Decode( pszValue, (int32_t)strlen( pszValue ) );
		if ( nLength == 0 )
			return std::wstring();

		return RazaUtf8ToUtf16( pszValue, nLength, true );
	}

	inline const char* Base64Alphabet()
	{
		return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	}

	inline std::string Base64Encode(const void* pData, size_t nLength)
	{
		if ( pData == nullptr || nLength == 0 )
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
		if ( pszValue == nullptr || *pszValue == 0 )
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

	inline std::string FileTimeToIso(const std::chrono::system_clock::time_point& ft)
	{
		if ( ft == std::chrono::system_clock::time_point() )
			return std::string();

		const std::time_t tVal = std::chrono::system_clock::to_time_t( ft );
		std::tm st = {};
		if ( RazaGmtime( &st, &tVal ) != 0 )
			return std::string();

		const auto nWholeSec = std::chrono::system_clock::from_time_t( tVal );
		const auto nFraction = std::chrono::duration_cast< std::chrono::duration< uint32_t, std::ratio< 1, 10000000 > > >( ft - nWholeSec ).count();

		char szValue[48];
		std::snprintf( szValue, sizeof( szValue ),
			"%04u-%02u-%02uT%02u:%02u:%02u.%07uZ",
			st.tm_year + 1900, st.tm_mon + 1, st.tm_mday, st.tm_hour, st.tm_min, st.tm_sec, nFraction );
		return std::string( szValue );
	}

	inline bool IsoToFileTime(const char* pszValue, std::chrono::system_clock::time_point& ft)
	{
		if ( pszValue == nullptr || *pszValue == 0 )
			return false;

		uint32_t nYear = 0, nMonth = 0, nDay = 0, nHour = 0, nMinute = 0, nSecond = 0;
		int32_t nUsed = 0;
		if ( std::sscanf( pszValue, "%u-%u-%uT%u:%u:%u%n",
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

		std::tm st = {};
		st.tm_year	= (int)nYear - 1900;
		st.tm_mon	= (int)nMonth - 1;
		st.tm_mday	= (int)nDay;
		st.tm_hour	= (int)nHour;
		st.tm_min	= (int)nMinute;
		st.tm_sec	= (int)nSecond;

		const std::time_t tBase = RazaMkGmTime( &st );
		if ( tBase == static_cast< std::time_t >( -1 ) )
			return false;

		ft = std::chrono::system_clock::from_time_t( tBase )
			+ std::chrono::duration_cast< std::chrono::system_clock::duration >(
				std::chrono::duration< uint64_t, std::ratio< 1, 10000000 > >( nFraction ) );
		return true;
	}

	inline const char* TriToStr(TRISTATE nValue)
	{
		return ( nValue == TRI_TRUE ) ? "true" : ( ( nValue == TRI_FALSE ) ? "false" : "unknown" );
	}

	inline TRISTATE StrToTri(const char* pszValue, TRISTATE nDefault = TRI_UNKNOWN)
	{
		if ( pszValue == nullptr || *pszValue == 0 )
			return nDefault;
		if ( ! RazaStrICmp( pszValue, "true" ) || ! RazaStrICmp( pszValue, "yes" ) || ! strcmp( pszValue, "1" ) )
			return TRI_TRUE;
		if ( ! RazaStrICmp( pszValue, "false" ) || ! RazaStrICmp( pszValue, "no" ) || ! strcmp( pszValue, "0" ) )
			return TRI_FALSE;
		return nDefault;
	}

	inline std::string UnixTimeToIso(uint32_t tValue)
	{
		if ( tValue == 0 )
			return std::string();

		time_t tTime = (time_t)tValue;
		tm oTime = {};
		if ( RazaGmtime( &oTime, &tTime ) != 0 )
			return std::string();

		char szValue[32];
		std::snprintf( szValue, sizeof( szValue ), "%04d-%02d-%02dT%02d:%02d:%02dZ",
			oTime.tm_year + 1900, oTime.tm_mon + 1, oTime.tm_mday,
			oTime.tm_hour, oTime.tm_min, oTime.tm_sec );
		return std::string( szValue );
	}

	inline uint32_t IsoToUnixTime(const char* pszValue)
	{
		if ( pszValue == nullptr || *pszValue == 0 )
			return 0;

		int32_t nYear = 0, nMonth = 0, nDay = 0, nHour = 0, nMinute = 0, nSecond = 0;
		if ( std::sscanf( pszValue, "%d-%d-%dT%d:%d:%d",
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

		const time_t tValue = RazaMkGmTime( &oTime );
		return ( tValue == (time_t)-1 ) ? 0 : (uint32_t)tValue;
	}
}
