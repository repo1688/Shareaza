//! \file       Hashes/HashStringConversion.cpp
//! \brief      Defines functions for conversion between hashes and strings.

#include "..\StdAfx.h"

namespace Hashes
{

	const wchar_t base16[] = L"0123456789abcdef";
	const wchar_t base32[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567=";

	bool Unhex(const wchar_t* psz, uint8_t* pOut)
	{
		wchar_t c = *psz++;
		if ( c >= '0' && c <= '9' )
			*pOut = uint8_t( ( c - '0' ) << 4 );
		else if ( c >= 'A' && c <= 'F' )
			*pOut = uint8_t( ( c - 'A' + 10 ) << 4 );
		else if ( c >= 'a' && c <= 'f' )
			*pOut = uint8_t( ( c - 'a' + 10 ) << 4 );
		else
			return false;
		c = *psz;
		if ( c >= '0' && c <= '9' )
			*pOut |= uint8_t( c - '0' );
		else if ( c >= 'A' && c <= 'F' )
			*pOut |= uint8_t( c - 'A' + 10 );
		else if ( c >= 'a' && c <= 'f' )
			*pOut |= uint8_t( c - 'a' + 10 );
		else
			return false;
		return true;
	}

	StringType toGuid(const uint8_t* hash)
	{
		const uint32_t nData1 = ( uint32_t( hash[ 3 ] ) << 24 ) | ( uint32_t( hash[ 2 ] ) << 16 )
			| ( uint32_t( hash[ 1 ] ) << 8 ) | hash[ 0 ];
		const uint32_t nData2 = ( uint32_t( hash[ 5 ] ) << 8 ) | hash[ 4 ];
		const uint32_t nData3 = ( uint32_t( hash[ 7 ] ) << 8 ) | hash[ 6 ];
		return std::format( L"{:08X}-{:04X}-{:04X}-{:02X}{:02X}-{:02X}{:02X}{:02X}{:02X}{:02X}{:02X}",
			nData1, nData2, nData3,
			hash[ 8 ], hash[ 9 ], hash[ 10 ], hash[ 11 ],
			hash[ 12 ], hash[ 13 ], hash[ 14 ], hash[ 15 ] );
	}

	bool fromGuid(uint8_t* hash, const wchar_t* input)
	{
		if ( input == nullptr ) return false;

		switch ( wcslen( input ) )
		{
		case 38:
			// {xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}
			if ( input[0] != L'{' || input[37] != L'}' ) return false;
			input ++;
			break;
		case 36:
			// xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx
			break;
		default:
			return false;
		}

		if ( ! Unhex( input + 0, hash + 3 ) ) return false;
		if ( ! Unhex( input + 2, hash + 2 ) ) return false;
		if ( ! Unhex( input + 4, hash + 1 ) ) return false;
		if ( ! Unhex( input + 6, hash + 0 ) ) return false;
		if ( ! Unhex( input + 9, hash + 5 ) ) return false;
		if ( ! Unhex( input + 11, hash + 4 ) ) return false;
		if ( ! Unhex( input + 14, hash + 7 ) ) return false;
		if ( ! Unhex( input + 16, hash + 6 ) ) return false;
		if ( ! Unhex( input + 19, hash + 8 ) ) return false;
		if ( ! Unhex( input + 21, hash + 9 ) ) return false;
		if ( ! Unhex( input + 24, hash + 10 ) ) return false;
		if ( ! Unhex( input + 26, hash + 11 ) ) return false;
		if ( ! Unhex( input + 28, hash + 12 ) ) return false;
		if ( ! Unhex( input + 30, hash + 13 ) ) return false;
		if ( ! Unhex( input + 32, hash + 14 ) ) return false;
		if ( ! Unhex( input + 34, hash + 15 ) ) return false;

		return true;
	}

	StringType toBase16(const uint8_t* hash, size_t byteCount)
	{
		wchar_t result[ maxByteCount * 2 + 1 ];
		for ( size_t i = 0; i < byteCount; ++i )
		{
			result[ i * 2     ] = base16[ hash[ i ] / 16 ];
			result[ i * 2 + 1 ] = base16[ hash[ i ] % 16 ];
		}
		result[ byteCount * 2 ] = 0;
		return result;
	}

	bool fromBase16(uint8_t* hash, const wchar_t* input, size_t byteCount)
	{
		for ( size_t i = 0; i < byteCount; ++i )
		{
			uint16_t tmp = input[ i * 2 ];
			if ( tmp - '0' < 10u )
				hash[ i ] = uint8_t( ( tmp - '0' ) * 16 );
			else if ( tmp - 'A' < 6u )
				hash[ i ] = uint8_t( ( tmp - 'A' + 10 ) * 16 );
			else if ( tmp - 'a' < 6u )
				hash[ i ] = uint8_t( ( tmp - 'a' + 10 ) * 16 );
			else
				return false;
			tmp = input[ i * 2 + 1 ];
			if ( tmp - '0' < 10u )
				hash[ i ] |= tmp - '0';
			else if ( tmp - 'A' < 6u )
				hash[ i ] |= tmp - 'A' + 10;
			else if ( tmp - 'a' < 6u )
				hash[ i ] |= tmp - 'a' + 10;
			else
				return false;
		}
		return true;
	}

	StringType toBase32(const uint8_t* hash, size_t byteCount)
	{
		const size_t base32Chars = ( byteCount * CHAR_BIT + 4 ) / 5;
		wchar_t result[ ( maxByteCount * CHAR_BIT + 4 ) / 5 + 1 ];

		int32_t shift = 11;
		size_t i = 0, ch = 0;
		do
		{
			result[ ch ] = base32[ ( ( hash[ i ] * 256 + hash[ i + 1 ] )
				>> shift ) & 0x1f ];
			shift -= 5;
			if ( shift <= 0 )
			{
				shift += CHAR_BIT;
				++i;
			}
		}
		while ( ++ch < base32Chars - 1 );

		result[ base32Chars - 1 ]
				= base32[ ( hash[ byteCount - 1 ]
						<< ( base32Chars * 5 % CHAR_BIT ) ) & 0x1f ];
		result[ base32Chars ] = 0;
		return result;
	}

	bool fromBase32(uint8_t* hash, const wchar_t* input, size_t byteCount)
	{
		const size_t base32Chars = ( byteCount * CHAR_BIT + 4 ) / 5;

		int32_t shift = 11;
		size_t ch = 0, i = 0;
		uint32_t carry = 0;
		do
		{
			uint32_t tmp;
			if ( ( tmp = input[ ch ] - 'A' ) < 26 )
				carry |= tmp << shift;
			else if ( ( tmp = input[ ch ] - 'a' ) < 26 )
				carry |= tmp << shift;
			else if ( ( tmp = input[ ch ] - '2' ) < 6 )
				carry |= ( tmp + 26 ) << shift;
			else
				return false;
			shift -= 5;
			if ( shift < 0 )
			{
				shift += 8;
				hash[ i++ ] = uint8_t( carry >> 8 & 0xff );
				carry <<= 8;
			}
		}
		while ( ++ch < base32Chars );
		hash[ i ] = uint8_t( carry >> 8 & 0xff );
		return true;
	}

} // namespace Hashes
