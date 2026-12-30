#include "StdAfx.h"
#include "Strings.h"
#include <WinDNS.h>

// Split text into non-empty tokens separated by any character in pszDelims.
std::vector< std::wstring > SplitTokens(const std::wstring& sText, const wchar_t* pszDelims)
{
	std::vector< std::wstring > pTokens;
	if ( pszDelims == NULL || pszDelims[ 0 ] == L'\0' )
	{
		if ( ! sText.empty() )
			pTokens.push_back( sText );
		return pTokens;
	}

	size_t nBegin = sText.find_first_not_of( pszDelims );
	while ( nBegin != std::wstring::npos )
	{
		size_t nEnd = sText.find_first_of( pszDelims, nBegin );
		if ( nEnd == std::wstring::npos )
		{
			pTokens.push_back( sText.substr( nBegin ) );
			break;
		}
		pTokens.push_back( sText.substr( nBegin, nEnd - nBegin ) );
		nBegin = sText.find_first_not_of( pszDelims, nEnd );
	}
	return pTokens;
}

bool IsCharacter(const wchar_t nChar)
{
	uint16_t nCharType = 0;

	if ( GetStringTypeW( CT_CTYPE3, &nChar, 1, &nCharType ) )
		return ( nCharType & C3_ALPHA
			|| ( ( nCharType & ( C3_KATAKANA | C3_HIRAGANA ) ) && ( nCharType & C3_DIACRITIC ) )
			|| iswdigit( nChar ) );

	return false;
}

bool IsHiragana(const wchar_t nChar)
{
	uint16_t nCharType = 0;

	if ( GetStringTypeW( CT_CTYPE3, &nChar, 1, &nCharType ) )
		return ( nCharType & C3_HIRAGANA ) != 0;

	return false;
}

bool IsKatakana(const wchar_t nChar)
{
	uint16_t nCharType = 0;

	if ( GetStringTypeW( CT_CTYPE3, &nChar, 1, &nCharType ) )
		return ( nCharType & C3_KATAKANA ) != 0;

	return false;
}

bool IsKanji(const wchar_t nChar)
{
	uint16_t nCharType = 0;

	if ( GetStringTypeW( CT_CTYPE3, &nChar, 1, &nCharType ) )
		return ( nCharType & C3_IDEOGRAPH ) != 0;

	return false;
}

bool IsWord(const wchar_t* pszString, size_t nStart, size_t nLength)
{
	for ( pszString += nStart ; *pszString && nLength ; ++pszString, --nLength )
	{
		if ( iswdigit( *pszString ) )
			return false;
	}
	return true;
}

void IsType(const wchar_t* pszString, size_t nStart, size_t nLength, bool& bWord, bool& bDigit, bool& bMix)
{
	bWord = false;
	bDigit = false;
	for ( pszString += nStart ; *pszString && nLength ; ++pszString, --nLength )
	{
		if ( iswdigit( *pszString ) )
			bDigit = true;
		else if ( IsCharacter( *pszString ) )
			bWord = true;
	}

	bMix = bWord && bDigit;
	if ( bMix )
	{
		bWord = false;
		bDigit = false;
	}
}

const CLowerCaseTable ToLower;

CLowerCaseTable::CLowerCaseTable()
{
	for ( size_t i = 0; i < 65536; ++i ) cTable[ i ] = wchar_t( i );
	for ( size_t i = 0; i < 65536; ++i ) cTable[ i ] = (wchar_t)RazaToLower16( uint32_t( i ) );
	
	cTable[ 0x0130 ] = 0x0069;	// Turkish Capital I with dot above to Latin Small I

	cTable[ 0x03A3 ] = 0x03C3;	// Greek Capital Sigma to Greek Small Sigma
	cTable[ 0x03C2 ] = 0x03C3;	// Greek Small Final Sigma to Greek Small Sigma

	cTable[ 0x0401 ] = 0x0435;	// Russian Capital Io to Russian Small Ie
	cTable[ 0x0451 ] = 0x0435;	// Russian Small Io to Russian Small Ie
	cTable[ 0x0419 ] = 0x0438;	// Russian Capital Short I to Russian Small I
	cTable[ 0x0439 ] = 0x0438;	// Russian Small Short I to Russian Small I

	// Convert fullwidth latin characters to halfwidth
	for ( size_t i = 65281 ; i < 65313 ; ++i ) cTable[ i ] = wchar_t( i - 65248 );
	for ( size_t i = 65313 ; i < 65339 ; ++i ) cTable[ i ] = wchar_t( i - 65216 );
	for ( size_t i = 65339 ; i < 65375 ; ++i ) cTable[ i ] = wchar_t( i - 65248 );

	// Convert circled katakana to ordinary katakana
	for ( size_t i = 13008 ; i < 13028 ; ++i ) cTable[ i ] = wchar_t( 2 * i - 13566 );
	for ( size_t i = 13028 ; i < 13033 ; ++i ) cTable[ i ] = wchar_t( i - 538 );
	for ( size_t i = 13033 ; i < 13038 ; ++i ) cTable[ i ] = wchar_t( 3 * i - 26604 );
	for ( size_t i = 13038 ; i < 13043 ; ++i ) cTable[ i ] = wchar_t( i - 528 );
	for ( size_t i = 13043 ; i < 13046 ; ++i ) cTable[ i ] = wchar_t( 2 * i - 13571 );
	for ( size_t i = 13046 ; i < 13051 ; ++i ) cTable[ i ] = wchar_t( i - 525 );
	cTable[ 13051 ] = wchar_t( 12527 );
	for ( size_t i = 13052 ; i < 13055 ; ++i ) cTable[ i ] = wchar_t( i - 524 );

	// Map Katakana middle dot to space, since no API identifies it as a punctuation
	cTable[ 12539 ] = cTable[ 65381 ] = L' ';

	// Map CJK Fullwidth space to halfwidth space
	cTable[ 12288 ] = L' ';

	// Convert japanese halfwidth sound marks to fullwidth
	// all forms should be mapped; we need NFKD here
	cTable[ 65392 ] = wchar_t( 12540 );
	cTable[ 65438 ] = wchar_t( 12443 );
	cTable[ 65439 ] = wchar_t( 12444 );
}

wchar_t CLowerCaseTable::operator()(wchar_t cLookup) const
{
	if ( cLookup <= 127 )
	{
		// A..Z -> a..z
		if ( cLookup >= L'A' && cLookup <= L'Z' )
			return (wchar_t)( cLookup + 32 );
		else
			return cLookup;
	}
	else
		return cTable[ cLookup ];
}

std::wstring& CLowerCaseTable::operator()(std::wstring& strSource) const
{
	const int32_t nLength = strSource.length();
	wchar_t* str = &strSource[0];
	for ( int32_t i = 0; i < nLength; ++i, ++str )
	{
		wchar_t l = *str;
		wchar_t r = ToLower( l );
		if ( l != r ) *str = r;
	}
	strSource.resize( nLength );
	return strSource;
}

std::wstring& CLowerCaseTable::Clean(std::wstring& strSource) const
{
	const int32_t nLength = strSource.length();
	wchar_t* str = &strSource[0];
	for ( int32_t i = 0; i < nLength; ++i, ++str )
	{
		wchar_t l = *str;
		switch ( l )
		{
		case L'_':
		case L'.':
		case L'+':
			*str = L' ';
			break;

		case L'[':
		case L'{':
			*str = L'(';
			break;

		case L']':
		case L'}':
			*str = L')';
			break;

		default:
			wchar_t r = ToLower( l );
			if ( l != r ) *str = r;
		}
	}
	strSource.resize( nLength );
	return strSource;
}

std::string UTF8Encode(__in const std::wstring& strInput)
{
	return UTF8Encode( strInput.c_str(), strInput.length() );
}

std::string UTF8Encode(__in_bcount(nInput) const wchar_t* psInput, __in int32_t nInput)
{
	std::string strUTF8;
	int32_t nUTF8 = ::WideCharToMultiByte( CP_UTF8, 0, psInput, nInput,
		( strUTF8.resize( std::max( size_t( nInput * 4 + 1 ), strUTF8.size() ) ), &strUTF8[0] ), nInput * 4 + 1, NULL, NULL );

	if ( nUTF8 == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER )
	{
		nUTF8 = ::WideCharToMultiByte( CP_UTF8, 0, psInput, nInput,
			NULL, 0, NULL, NULL );

		nUTF8 = ::WideCharToMultiByte( CP_UTF8, 0, psInput, nInput,
			( strUTF8.resize( std::max( size_t( nUTF8 ), strUTF8.size() ) ), &strUTF8[0] ), nUTF8, NULL, NULL );
	}
	strUTF8.resize( nUTF8 );

	return strUTF8;
}

std::wstring UTF8Decode(__in const std::string& strInput)
{
	return UTF8Decode( strInput.c_str(), strInput.length() );
}

std::wstring UTF8Decode(__in_bcount(nInput) const char* psInput, __in int32_t nInput)
{
	std::wstring strWide;

	// Try UTF-8
	int32_t nWide = ::MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS,
		psInput, nInput, NULL, 0 );
	if ( nWide > 0 )
	{
		nWide = ::MultiByteToWideChar( CP_UTF8, 0, psInput, nInput,
			( strWide.resize( std::max( size_t( nWide ), strWide.size() ) ), &strWide[0] ), nWide );
		strWide.resize( nWide );
		return strWide;
	}

	// Try ANSI
	nWide = ::MultiByteToWideChar( CP_ACP, MB_ERR_INVALID_CHARS,
		psInput, nInput, NULL, 0 );
	if ( nWide > 0 )
	{
		nWide = ::MultiByteToWideChar( CP_ACP, 0, psInput, nInput,
			( strWide.resize( std::max( size_t( nWide ), strWide.size() ) ), &strWide[0] ), nWide );
		strWide.resize( nWide );
		return strWide;
	}

	// As-is
	return std::wstring( psInput, psInput + nInput );
}

std::string AnsiEncode(const wchar_t* psInput, int32_t nInput)
{
	int32_t nAnsi = ::WideCharToMultiByte( CP_ACP, 0, psInput, nInput, NULL, 0, NULL, NULL );
	if ( nAnsi <= 0 )
		return std::string();

	std::string strAnsi( (size_t)nAnsi, '\0' );
	::WideCharToMultiByte( CP_ACP, 0, psInput, nInput, &strAnsi[0], nAnsi, NULL, NULL );
	if ( nInput < 0 )
		strAnsi.resize( (size_t)( nAnsi - 1 ) );
	return strAnsi;
}

std::string AnsiEncode(const std::wstring& strInput)
{
	return AnsiEncode( strInput.c_str(), (int32_t)strInput.length() );
}

std::wstring AnsiDecode(const char* psInput, int32_t nInput)
{
	int32_t nWide = ::MultiByteToWideChar( CP_ACP, 0, psInput, nInput, NULL, 0 );
	if ( nWide <= 0 )
		return std::wstring();

	std::wstring strWide( (size_t)nWide, L'\0' );
	::MultiByteToWideChar( CP_ACP, 0, psInput, nInput, &strWide[0], nWide );
	if ( nInput < 0 )
		strWide.resize( (size_t)( nWide - 1 ) );
	return strWide;
}

std::wstring AnsiDecode(const std::string& strInput)
{
	return AnsiDecode( strInput.c_str(), (int32_t)strInput.length() );
}

// Encodes unsafe characters in a string, turning "hello world" into "hello%20world", for instance
// Takes text and returns a string
std::wstring URLEncode(const wchar_t* pszInputT)
{
	// Setup two strings, one with all the hexidecimal digits, the other with all the characters to find and encode
	static const wchar_t* pszHex	= L"0123456789ABCDEF";	// A string with all the hexidecimal digits
	static const char* pszUnsafe	= "<>\"#%{}|\\^~[]+?&@=:,$/";// A string with all the characters unsafe for a URL

	// The output string starts blank
	std::wstring strOutput;

	// If the input character pointer points to null or points to the null terminator, just return the blank output string
	if ( pszInputT == NULL || *pszInputT == 0 ) return strOutput;

	// Map the wide character string to a new character set
	int32_t nUTF8 = WideCharToMultiByte(
		CP_UTF8,	// Translate using UTF-8, the default encoding for Unicode
		0,			// Must be 0 for UTF-8 encoding
		pszInputT,	// Points to the wide character string to be converted
		-1,			// The string is null terminated
		NULL,		// We just want to find out how long the buffer for the output string needs to be
		0,
		NULL,		// Both must be NULL for UTF-8 encoding
		NULL );

	// If the converted text would take less than 2 bytes, which is 1 character, just return blank
	if ( nUTF8 < 2 ) return strOutput;

	// Make a new array of CHARs which is nUTF8 bytes long
	std::vector< CHAR > pszUTF8( static_cast< UINT>( nUTF8 ) );
	if ( pszUTF8.empty() )
		// Out of memory
		return strOutput;

	// Call WideCharToMultiByte again, this time it has the output buffer and will actually do the conversion
	WideCharToMultiByte( CP_UTF8, 0, pszInputT, -1, pszUTF8.data(), nUTF8, NULL, NULL );

	// Set the null terminator in pszUTF8 to right where you think it should be, and point a new character pointer at it
	pszUTF8[ nUTF8 - 1 ] = 0;
	const CHAR* pszInput = pszUTF8.data();

	// Get the character buffer inside the output string, specifying how much larger to make it
	wchar_t* pszOutput = ( strOutput.resize( std::max( size_t( static_cast< int32_t >( ( nUTF8 - 1 ) * 3 + 1 ) ), strOutput.size() ) ), &strOutput[0] ); // Times 3 in case every character gets encoded

	// Loop for each character of input text
	for ( ; *pszInput ; pszInput++ )
	{
		// If the character code is 32 or less, more than 127, or in the unsafe list
		if ( *pszInput <= 32 || *pszInput > 127 || strchr( pszUnsafe, *pszInput ) != NULL )
		{
			// Write a three letter code for it like %20 in the output text
			*pszOutput++ = L'%';
			*pszOutput++ = pszHex[ ( *pszInput >> 4 ) & 0x0F ];
			*pszOutput++ = pszHex[ *pszInput & 0x0F ];

		} // The character doesn't need to be encoded
		else
		{
			// Just copy it across
			*pszOutput++ = (wchar_t)*pszInput;
		}
	}

	// Null terminate the output text, and then close our direct manipulation of the string
	*pszOutput = 0;
	strOutput.resize( wcslen( strOutput.c_str() ) ); // This closes the string so Windows can again start managing its memory for us

	// Return the URL-encoded, %20-filled text
	return strOutput;
}

std::wstring URLDecode(__in_bcount(nInput) const char* psInput, __in int32_t nInput)
{
	return URLDecode( UTF8Decode( psInput, nInput ).c_str() );
}

std::wstring URLDecode(__in const std::string& strInput)
{
	return URLDecode( UTF8Decode( strInput ).c_str() );
}

// Decodes unsafe characters in a string, turning "hello%20world" into "hello world", for instance
// Takes text and returns a string
std::wstring URLDecode(const wchar_t* pszInput)
{
	const wchar_t* pszLoop = pszInput;
	// Check each character of input text
	for ( ; *pszLoop ; pszLoop++ )
	{
		if ( *pszLoop > 255 )
		{
			// This URI is not properly encoded, and has unicode characters in it. URL-decode only
			return URLDecodeUnicode( pszInput );
		}
	}

	// This is a correctly formatted URI, which must be url-decoded, then UTF-8 decoded.
	return URLDecodeANSI( pszInput );
}

// Decodes a properly formatted URI, then UTF-8 decodes it
std::wstring URLDecodeANSI(const wchar_t* pszInput)
{
	wchar_t szHex[3] = { 0, 0, 0 };	// A 3 character long array filled with 3 null terminators
	std::string strOutput;				// The output string, which starts out blank
	int32_t nHex;						// The hex code of the character we found

	int32_t nLength = (int32_t)wcslen( pszInput );
	CHAR* pszOutput = ( strOutput.resize( std::max( size_t( nLength + 1 ), strOutput.size() ) ), &strOutput[0] );

	// Loop for each character of input text
	for ( ; *pszInput ; pszInput++ )
	{
		// We hit a %, which might be the start of something like %20
		if ( *pszInput == '%' )
		{
			if ( ( szHex[0] = pszInput[1] ) != 0 &&
				 ( szHex[1] = pszInput[2] ) != 0 &&
				 swscanf_s( szHex, L"%x", &nHex ) == 1 &&
				 nHex > 0 )
			{
				*pszOutput++ = (CHAR)nHex;
				pszInput += 2;
			}
			else
			{
				*pszOutput++ = '%';
			}
		} // We hit a +, which is shorthand for space
		else if ( *pszInput == '+' )
		{
			// Add a space to the output text, and move the pointer forward
			*pszOutput++ = ' ';
		}
		else if ( *pszInput == '&' )
		{
			if ( RazaStrNICmp( pszInput + 1, L"amp;", 4 ) == 0 )
			{
				*pszOutput++ = '&';
				pszInput += 4;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"lt;", 3 ) == 0 )
			{
				*pszOutput++ = '<';
				pszInput += 3;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"gt;", 3 ) == 0 )
			{
				*pszOutput++ = '>';
				pszInput += 3;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"quot;", 5 ) == 0 )
			{
				*pszOutput++ = '\"';
				pszInput += 5;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"apos;", 5 ) == 0 )
			{
				*pszOutput++ = '\'';
				pszInput += 5;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"nbsp;", 5 ) == 0 )
			{
				*pszOutput++ = ' ';
				pszInput += 5;
			}
			else if ( pszInput[ 1 ] == '#' &&
				swscanf_s( &pszInput[ 2 ], L"%d;", &nHex ) == 1 &&
				nHex > 0 )
			{
				*pszOutput++ = (CHAR)nHex;
				while ( *pszInput && *pszInput != ';' ) ++pszInput;
			}
			else
			{
				*pszOutput++ = '&';
			}
		} // The input pointer is just on a normal character
		else
		{
			// Copy it across
			*pszOutput++ = (CHAR)*pszInput;
		}
	}

	*pszOutput = 0;
	strOutput.resize( strlen( strOutput.c_str() ) );
	return UTF8Decode( strOutput );
}

// Decodes encoded characters in a unicode string
std::wstring URLDecodeUnicode(const wchar_t* pszInput)
{
	wchar_t szHex[3] = { 0, 0, 0 };	// A 3 character long array filled with 3 null terminators
	std::wstring strOutput;				// The output string, which starts out blank
	int32_t nHex;						// The hex code of the character we found

	int32_t nLength = (int32_t)wcslen( pszInput );
	wchar_t* pszOutput = ( strOutput.resize( std::max( size_t( nLength + 1 ), strOutput.size() ) ), &strOutput[0] );

	for ( ; *pszInput ; ++pszInput )
	{
		// We hit a %, which might be the start of something like %20
		if ( *pszInput == '%' )
		{
			if ( ( szHex[0] = pszInput[1] ) != 0 &&
				( szHex[1] = pszInput[2] ) != 0 &&
				swscanf_s( szHex, L"%x", &nHex ) == 1 &&
				nHex > 0 )
			{
				*pszOutput++ = (wchar_t)nHex;
				pszInput += 2;
			}
			else
			{
				*pszOutput++ = '%';
			}
		} // We hit a +, which is shorthand for space
		else if ( *pszInput == '+' )
		{
			// Add a space to the output text, and move the pointer forward
			*pszOutput++ = ' ';
		}
		else if ( *pszInput == '&' )
		{
			if ( RazaStrNICmp( pszInput + 1, L"amp;", 4 ) == 0 )
			{
				*pszOutput++ = '&';
				pszInput += 4;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"lt;", 3 ) == 0 )
			{
				*pszOutput++ = '<';
				pszInput += 3;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"gt;", 3 ) == 0 )
			{
				*pszOutput++ = '>';
				pszInput += 3;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"quot;", 5 ) == 0 )
			{
				*pszOutput++ = '\"';
				pszInput += 5;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"apos;", 5 ) == 0 )
			{
				*pszOutput++ = '\'';
				pszInput += 5;
			}
			else if ( RazaStrNICmp( pszInput + 1, L"nbsp;", 5 ) == 0 )
			{
				*pszOutput++ = ' ';
				pszInput += 5;
			}
			else if ( pszInput[ 1 ] == '#' &&
				swscanf_s( &pszInput[ 2 ], L"%d;", &nHex ) == 1 &&
				nHex > 0 )
			{
				*pszOutput++ = (wchar_t)nHex;
				while ( *pszInput && *pszInput != ';' ) ++pszInput;
			}
			else
			{
				*pszOutput++ = '&';
			}
		} // The input pointer is just on a normal character
		else
		{
			// Copy it across
			*pszOutput++ = (wchar_t)*pszInput;
		}
	}

	*pszOutput = 0;
	strOutput.resize( wcslen( strOutput.c_str() ) );
	return strOutput;
}

const wchar_t* StrIStr(const wchar_t* pszString, const wchar_t* pszSubString)
{
	// Return null if string or substring is empty
	if ( !*pszString || !*pszSubString )
		return NULL;

	// Return if string is too small to hold the substring
	size_t nString( wcslen( pszString ) );
	size_t nSubString( wcslen( pszSubString ) );
	if ( nString < nSubString )
		return NULL;

	// Get the first character from the substring and lowercase it
	const wchar_t cFirstPatternChar = ToLower( *pszSubString );

	// Loop over the part of the string that the substring could fit into
	const wchar_t* pszCutOff = pszString + nString - nSubString;
	while ( pszString <= pszCutOff )
	{
		// Search for the start of the substring
		while ( pszString <= pszCutOff
			&& ToLower( *pszString ) != cFirstPatternChar )
		{
			++pszString;
		}

		// Exit loop if no match found
		if ( pszString > pszCutOff )
			break;

		// Check the rest of the substring
		size_t nChar( 1 );
		while ( pszSubString[nChar]
			&& ToLower( pszString[nChar] ) == ToLower( pszSubString[nChar] ) )
		{
			++nChar;
		}

		// If the substring matched return a pointer to the start of the match
		if ( !pszSubString[nChar] )
			return pszString;

		// Move on to the next character and continue search
		++pszString;
	}

	// No match found, return a null pointer
	return NULL;
}

const wchar_t* StrNIStr(const wchar_t* pszString, const wchar_t* pszSubString, size_t nlen)
{
	if ( ! *pszString || ! *pszSubString || ! nlen ) return NULL;

	const wchar_t cFirstPatternChar = ToLower( *pszSubString );

	for ( ; ; ++pszString )
	{
		while ( *pszString && ToLower( *pszSubString )
			!= cFirstPatternChar ) ++pszString;

		if ( !*pszString )
			return NULL;

		uint32_t i = 0;
		while ( ++i < nlen )
		{
			if ( const wchar_t cStringChar = ToLower( pszString[ i ] ) )
			{
				if ( cStringChar != ToLower( pszSubString[ i ] ) )
					break;
			}
			else
			{
				return NULL;
			}
		}

		if ( i == nlen )
			return pszString;
	}
}

bool atoin(__in_bcount(nLen) const char* pszString, __in size_t nLen, int64_t& nNum)
{
	bool bNeg = false;
	nNum = 0;
	for ( size_t i = 0; i < nLen; ++i )
	{
		if ( pszString[ i ] >= '0' && pszString[ i ] <= '9' )
			nNum = nNum * 10 + ( pszString[ i ] - '0' );
		else if ( i == 0 && nLen > 1 && pszString[ i ] == '-' )
			bNeg = true;
		else
			return false;
	}
	if ( bNeg )
		nNum = - nNum;
	return true;
}

// Split string using delimiter to string vector（原 CStringArray → std::vector<std::wstring>）
void Split(const std::wstring& strSource, wchar_t cDelimiter, std::vector<std::wstring>& pAddIt, BOOL bAddFirstEmpty)
{
	for ( const wchar_t* start = strSource.c_str(); *start; start++ )
	{
		const wchar_t* c = wcschr( start, cDelimiter );
		int32_t len = c ? (int32_t) ( c - start ) : (int32_t) wcslen( start );
		if ( len > 0 )
			pAddIt.push_back( std::wstring( start, len ) );
		else
			if ( bAddFirstEmpty && ( start == strSource ) )
				pAddIt.push_back( std::wstring() );
		if ( ! c )
			break;
		start = c;
	}
}

BOOL StartsWith(const std::wstring& sInput, const wchar_t* pszText, size_t nLen)
{
	return ( (size_t)sInput.length() >= nLen ) &&
		! RazaStrNICmp( sInput.c_str(), pszText, nLen );
}

std::wstring LoadFile(const wchar_t* pszPath)
{
	std::wstring strXML;

	HANDLE hFile = CreateFileW( pszPath, GENERIC_READ, 0, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
		// File open error
		return strXML;

	LARGE_INTEGER liSize = {};
	GetFileSizeEx( hFile, &liSize );
	uint32_t nByte = (uint32_t)liSize.QuadPart;
	if ( nByte > 4096 * 1024 )
	{
		// Too big file (> 4 MB)
		CloseHandle( hFile );
		return strXML;
	}

	std::vector< uint8_t > pBuf( nByte );
	if ( pBuf.empty() )
	{
		// Out of memory
		CloseHandle( hFile );
		return strXML;
	}

	DWORD dwRead = 0;
	if ( ! ReadFile( hFile, pBuf.data(), nByte, &dwRead, NULL ) )
	{
		// File read error
		CloseHandle( hFile );
		return strXML;
	}
	CloseHandle( hFile );
	nByte = dwRead;

	uint8_t* pByte = pBuf.data();
	if ( nByte >= 2 &&
		( ( pByte[0] == 0xFE && pByte[1] == 0xFF ) ||
		  ( pByte[0] == 0xFF && pByte[1] == 0xFE ) ) )
	{
		nByte = nByte / 2 - 1;
		if ( pByte[0] == 0xFE && pByte[1] == 0xFF )
		{
			pByte += 2;
			for ( uint32_t nSwap = 0 ; nSwap < nByte ; nSwap ++ )
			{
				uint8_t nTemp = pByte[ ( nSwap << 1 ) + 0 ];
				pByte[ ( nSwap << 1 ) + 0 ] = pByte[ ( nSwap << 1 ) + 1 ];
				pByte[ ( nSwap << 1 ) + 1 ] = nTemp;
			}
		}
		else
		{
			pByte += 2; 
		}

		CopyMemory( ( strXML.resize( std::max( size_t( nByte ), strXML.size() ) ), &strXML[0] ), pByte, nByte * sizeof( wchar_t ) );
		strXML.resize( nByte );
	}
	else
	{
		if ( nByte >= 3 && pByte[0] == 0xEF && pByte[1] == 0xBB && pByte[2] == 0xBF )
		{
			pByte += 3;
			nByte -= 3;
		}

		strXML = UTF8Decode( (const char*)pByte, nByte );
	}

	return strXML;
}

BOOL ReplaceNoCase(std::wstring& sInStr, const wchar_t* pszOldStr, const wchar_t* pszNewStr)
{
	BOOL bModified = FALSE;
	uint32_t nInLength = sInStr.length();
	const wchar_t* pszInStr = sInStr.c_str();

	std::wstring result;
	result.reserve( nInLength );

	wchar_t nOldChar = pszOldStr[ 0 ];
	for ( uint32_t nPos = 0; nPos < nInLength; )
	{
		wchar_t nChar = pszInStr[ nPos ];
		if ( ToLower( nChar ) == nOldChar )
		{
			uint32_t nOffset = 0;
			while ( wchar_t nChar2 = pszOldStr[ ++nOffset ] )
			{
				if ( nChar2 != ToLower( pszInStr[ nPos + nOffset ] ) ) goto fail;
			}
			nPos += nOffset;
			result.append( pszNewStr );
			bModified = TRUE;
		}
		else
		{
fail:
			result.push_back( nChar );
			++nPos;
		}
	}

	sInStr = result;

	return bModified;
}

#ifdef _WINSOCKAPI_

BOOL IPv6FromString(std::wstring sIPv6, IN6_ADDR* pAddress)
{
	SOCKADDR_IN6 nHost = { AF_INET6 };
	if ( IPv6FromString( sIPv6, &nHost ) )
	{
		*pAddress = nHost.sin6_addr;
		return TRUE;
	}
	return FALSE;
}

BOOL IPv6FromString(std::wstring sIPv6, SOCKADDR_IN6* pAddress)
{
	wchar_t* psIPv6 = &sIPv6[0];

	int32_t size = sizeof(SOCKADDR_IN6);
	BOOL bCoverted = ( WSAStringToAddress( psIPv6, AF_INET6, NULL, (struct sockaddr *) pAddress, &size ) == 0 );
	sIPv6.resize( wcslen( sIPv6.c_str() ) );
	return bCoverted;
}

std::wstring IPv4Or6ToString(IN_ADDR* pIPv4, IN6_ADDR* pIPv6)
{
	if ( pIPv4 && pIPv6 )
	{
		if ( ( pIPv4->s_addr == 0 ) && !IN6_IS_ADDR_UNSPECIFIED( pIPv6 ) )
			return IPv6ToString( pIPv6 );
		else
			return WideFromAscii( inet_ntoa( *pIPv4  ) );
	}
	else if( pIPv6 )
		return IPv6ToString( pIPv6 );
	else if( pIPv4 )
		return WideFromAscii( inet_ntoa( *pIPv4  ) );
	else
		return std::wstring();
}

std::wstring IPv6ToString(const IN6_ADDR* pAddress, bool bForUrl)
{
	// #TODO: check why this assert fails
	SOCKADDR_IN6 pHost = { AF_INET6 };
	pHost.sin6_addr = (*pAddress);
	if ( bForUrl )
	{
		pHost.sin6_port = htons( 1 );
		std::wstring IPv6 = HostToString( &pHost );
		return IPv6.substr( 0,  IPv6.length() - 2  );
	}
	return HostToString( &pHost );
}

std::wstring HostToString(const SOCKADDR* pHost)
{
	if ( pHost->sa_family == AF_INET )
		return HostToString( (SOCKADDR_IN*) pHost );
	else if( pHost->sa_family == AF_INET6 )
		return HostToString( (SOCKADDR_IN6*) pHost );
	else
		return std::wstring();
}

std::wstring HostToString(const SOCKADDR_IN* pHost)
{
	std::wstring sHost;
	sHost = std::format( L"{}:{}",  WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(),  ntohs( pHost->sin_port )  );
	return sHost;
}

std::wstring HostToString(const SOCKADDR_IN6* pHost)
{
	std::wstring sIPv6;

	wchar_t* pBuffer = ( sIPv6.resize( std::max( size_t( IP6_ADDRESS_STRING_LENGTH + 1 ), sIPv6.size() ) ), &sIPv6[0] );
	uint32_t nBuffer = ( IP6_ADDRESS_STRING_LENGTH + 1 ) * sizeof(wchar_t) ;
	
	WSAAddressToString( (struct sockaddr *) pHost, sizeof( SOCKADDR_IN6 ), NULL, pBuffer, (LPDWORD)&nBuffer );

	sIPv6.resize( wcslen( sIPv6.c_str() ) );
	return sIPv6;
}
#endif // _WINSOCKAPI_

std::wstring MakeKeywords(const std::wstring& strPhrase, bool bExpression)
{
	if ( strPhrase.empty() )
		return std::wstring();

	std::wstring str( L" " );
	const wchar_t* pszPtr = strPhrase.c_str();
	ScriptType boundary[ 2 ] = { sNone, sNone };
	int32_t nPos = 0;
	int32_t nPrevWord = 0;
	BOOL bNegative = FALSE;

	for ( ; *pszPtr ; nPos++, pszPtr++ )
	{
		// boundary[ 0 ] -- previous character;
		// boundary[ 1 ] -- current character;
		boundary[ 0 ] = boundary[ 1 ];
		boundary[ 1 ] = sNone;

		if ( IsKanji( *pszPtr ) )
			boundary[ 1 ] = (ScriptType)( boundary[ 1 ] | sKanji );
		if ( IsKatakana( *pszPtr ) )
			boundary[ 1 ] = (ScriptType)( boundary[ 1 ] | sKatakana );
		if ( IsHiragana( *pszPtr ) )
			boundary[ 1 ] = (ScriptType)( boundary[ 1 ] | sHiragana );
		if ( IsCharacter( *pszPtr ) )
			boundary[ 1 ] = (ScriptType)( boundary[ 1 ] | sRegular );
		// for now, disable Numeric Detection in order not to split string like "shareaza2" to "shareaza 2"
		//	boundary[ 1 ] = (ScriptType)( boundary[ 1 ] | sNumeric);

		if ( ( boundary[ 1 ] & ( sHiragana | sKatakana ) ) == ( sHiragana | sKatakana ) &&
			 ( boundary[ 0 ] & ( sHiragana | sKatakana ) ) )
		{
			boundary[ 1 ] = boundary[ 0 ];
		}

		bool bCharacter = ( boundary[ 1 ] & sRegular ) ||
			bExpression && ( *pszPtr == L'-' || *pszPtr == L'"' );

		if ( !( boundary[ 0 ] & sRegular ) && *pszPtr == L'-' )
			bNegative = TRUE;
		else if ( *pszPtr == L' ' )
			bNegative = FALSE;

		int32_t nDistance = !bCharacter ? 1 : 0;

		if ( ! bCharacter || boundary[ 0 ] != boundary[ 1 ] && nPos  )
		{
			if ( nPos > nPrevWord )
			{
				int32_t len = str.length();
				wchar_t last1 = str[  len - 1  ];
				wchar_t last2 = ( len > 1 ) ? str[  len - 2  ] : L'\0';
				wchar_t last3 = ( len > 2 ) ? str[  len - 3  ] : L'\0';
				if ( boundary[ 0 ] &&
					( last2 == L' ' || last2 == L'-' || last2 == L'"' ) &&
					! iswdigit( ( nPos < 3 ) ? last1 : last3 ) )
				{
					// Join two phrases if the previous was a single characters word.
					// idea of joining single characters breaks GDF compatibility completely,
					// but because Shareaza 2.2 and above are not really following GDF about
					// word length limit for ASIAN chars, merging is necessary to be done.
				}
				else if ( last1 != L' ' && bCharacter )
				{
					if ( ( last1 == L'-' || last1 == L'"' || *pszPtr == L'"' ) &&
						( ! bNegative || ! ( boundary[ 0 ] & ( sHiragana | sKatakana | sKanji ) ) ) )
						str += L' ';
				}
				if ( strPhrase[  nPos - 1  ] == L'-' && nPos > 1 )
				{
					if ( *pszPtr != L' ' && strPhrase[  nPos - 2  ] != L' ' )
					{
						nPrevWord += nDistance + 1;
						continue;
					}
					else
					{
						str += strPhrase.substr( std::min( size_t(  nPrevWord ), strPhrase.size() ),  nPos - nDistance - nPrevWord  );
					}
				}
				else
				{
					str += strPhrase.substr( std::min( size_t(  nPrevWord ), strPhrase.size() ),  nPos - nPrevWord  );
					if ( boundary[ 1 ] == sNone && !bCharacter || *pszPtr == ' ' || !bExpression ||
						( ( boundary[ 0 ] & ( sHiragana | sKatakana | sKanji ) ) && !bNegative ) )
						str += L' ';
					else if ( !bNegative && ( ( boundary[ 0 ] & ( sHiragana | sKatakana | sKanji ) ) ||
						( boundary[ 0 ] & ( sHiragana | sKatakana | sKanji ) ) !=
						( boundary[ 1 ] & ( sHiragana | sKatakana | sKanji ) ) ) )
						str += L' ';
				}
			}
			nPrevWord = nPos + nDistance;
		}
	}

	int32_t len = str.length();
	wchar_t last1 = str[  len - 1  ];
	wchar_t last2 = ( len > 1 ) ? str[  len - 2  ] : L'\0';
	if ( boundary[ 0 ] && boundary[ 1 ] &&
		( last2 == L' ' || last2 == L'-' || last2 == L'"' ) )
	{
		// Join two phrases if the previous was a single characters word.
		// idea of joining single characters breaks GDF compatibility completely,
		// but because Shareaza 2.2 and above are not really following GDF about
		// word length limit for ASIAN chars, merging is necessary to be done.
	}
	else if ( boundary[ 1 ] && last1 != L' ' )
	{
		if ( ( last1 == L'-' || last1 == L'"' ) && ! bNegative )
			str += L' ';
	}
	str += strPhrase.substr( std::min( size_t(  nPrevWord ), strPhrase.size() ),  nPos - nPrevWord  );

	str.erase( 0, str.find_first_not_of( L" \t\r\n" ) );
	return str.erase( str.find_last_not_of( L" -" ) + 1 );
}

void BuildWordTable(const wchar_t* pszWord, WordTable& oWords, WordTable& oNegWords)
{
	// clear word tables.
	oWords.clear();
	oNegWords.clear();

	const wchar_t* pszPtr	= pszWord;
	BOOL bQuote		= FALSE;
	BOOL bNegate	= FALSE;
	BOOL bSpace		= TRUE;

	for ( ; *pszPtr ; pszPtr++ )
	{
		if ( IsCharacter( *pszPtr ) )
		{
			bSpace = FALSE;
		}
		else
		{
			if ( pszWord < pszPtr )
			{
				if ( bNegate )
				{
					oNegWords.insert( std::make_pair( pszWord, pszPtr - pszWord ) );
				}
				else
				{
					bool bWord = false, bDigit = false, bMix = false;
					IsType( pszWord, 0, pszPtr - pszWord, bWord, bDigit, bMix );
					if ( ( bWord || bMix ) || ( bDigit && pszPtr - pszWord > 3 ) )
						oWords.insert( std::make_pair( pszWord, pszPtr - pszWord ) );
				}
			}

			pszWord = pszPtr + 1;

			if ( *pszPtr == '\"' )
			{
				bQuote = ! bQuote;
				bSpace = TRUE;
			}
			else if ( *pszPtr == '-' && pszPtr[1] != ' ' && bSpace && ! bQuote )
			{
				bNegate = TRUE;
				bSpace = FALSE;
			}
			else
			{
				bSpace = ( *pszPtr == ' ' );
			}

			if ( bNegate && ! bQuote && *pszPtr != '-' ) bNegate = FALSE;
		}
	}

	if ( pszWord < pszPtr )
	{
		if ( bNegate )
		{
			oNegWords.insert( std::make_pair( pszWord, pszPtr - pszWord ) );
		}
		else
		{
			bool bWord = false, bDigit = false, bMix = false;
			IsType( pszWord, 0, pszPtr - pszWord, bWord, bDigit, bMix );
			if ( ( bWord || bMix ) || ( bDigit && pszPtr - pszWord > 3 ) )
				oWords.insert( std::make_pair( pszWord, pszPtr - pszWord ) );
		}
	}
}

const wchar_t* SkipSlashes(const wchar_t* pszURL, int32_t nAdd)
{
	for ( ; nAdd && *pszURL; --nAdd, ++pszURL );
	while ( *pszURL == L'/' ) pszURL++;
	return pszURL;
}

void SafeString(std::wstring& strInput)
{
	strInput.erase( 0, strInput.find_first_not_of( L" \t\r\n" ) );
	strInput.erase( strInput.find_last_not_of( L" \t\r\n" ) + 1 );

	for ( int32_t nIndex = 0 ; nIndex < strInput.length() ; nIndex++ )
	{
		wchar_t nChar = strInput[  nIndex  ];
		if ( nChar < 32 )
			strInput[  nIndex ] =  '_' ;
	}
}

std::wstring Escape(const std::wstring& strValue)
{
	bool bChanged = false;

	std::wstring strXML;
	int32_t nXMLLength = strValue.length() * 8 + 1;
	wchar_t* pszXML = ( strXML.resize( std::max( size_t( nXMLLength ), strXML.size() ) ), &strXML[0] );

	for ( const wchar_t* pszValue = strValue.c_str() ; nXMLLength > 1 && *pszValue ; ++pszValue )
	{
		switch ( *pszValue )
		{
		case L'&':
			wcscpy_s( pszXML, nXMLLength, L"&amp;" );
			pszXML += 5;
			nXMLLength -= 5;
			bChanged = true;
			break;
		case L'<':
			wcscpy_s( pszXML, nXMLLength, L"&lt;" );
			pszXML += 4;
			nXMLLength -= 4;
			bChanged = true;
			break;
		case L'>':
			wcscpy_s( pszXML, nXMLLength, L"&gt;" );
			pszXML += 4;
			nXMLLength -= 4;
			bChanged = true;
			break;
		case L'\"':
			wcscpy_s( pszXML, nXMLLength, L"&quot;" );
			pszXML += 6;
			nXMLLength -= 6;
			bChanged = true;
			break;
		case L'\'':
			wcscpy_s( pszXML, nXMLLength, L"&apos;" );
			pszXML += 6;
			nXMLLength -= 6;
			bChanged = true;
			break;
		default:
			if ( *pszValue < 32 || *pszValue > 127 )
			{
				uint32_t nCode = *pszValue;

				if ( nCode >= 0xD800 && nCode <= 0xDFFF ) // Surrogate Pairs
				{
					if ( nCode <= 0xDBFF )
					{
						uint32_t nPair = *( pszValue + 1 );
						
						if ( nPair >= 0xDC00 && nPair <= 0xDFFF )
						{
							nCode = (nCode & 0x3FF) << 10;
							nCode |= nPair & 0x3FF;
							nCode += 0x10000;
							++pszValue;
						}
						else
							nCode = 0xFFFD; // Replacement character
					}
					else
						nCode = 0xFFFD;
				}

				int32_t n = swprintf_s( pszXML, nXMLLength, L"&#%u;", nCode );
				pszXML += n;
				nXMLLength -= n;
				bChanged = true;
			}
			else
			{
				*pszXML++ = *pszValue;
				nXMLLength--;
			}
		}
	}

	*pszXML = 0;

	if ( bChanged )
	{
		strXML.resize( wcslen( strXML.c_str() ) );
		return strXML;
	}
	else
	{
		strXML.clear();
		return strValue;
	}
}

std::wstring Unescape(const wchar_t* pszXML, int32_t nLength)
{
	std::wstring strValue;

	if ( ! nLength || ! *pszXML )
		return strValue;

	if ( nLength < 0 )
		nLength = (int32_t)wcslen( pszXML );

	wchar_t* pszValue = ( strValue.resize( std::max( size_t( nLength + 4 ), strValue.size() ) ), &strValue[0] );
	wchar_t* pszOut = pszValue;
	const wchar_t* pszNull = pszXML + nLength;

	while ( pszXML < pszNull && *pszXML )
	{
		if ( IsSpaceW( *pszXML ) && *pszXML != 0xa0 )	// Keep non-breaking space
		{
			if ( pszValue != pszOut ) *pszOut++ = ' ';
			pszXML++;
			while ( *pszXML && IsSpaceW( *pszXML ) && *pszXML != 0xa0 ) pszXML++;
			if ( pszXML >= pszNull || ! *pszXML ) break;
		}

		if ( *pszXML == '&' )
		{
			pszXML++;
			if ( pszXML >= pszNull || ! *pszXML ) break;

			if ( RazaStrNICmp( pszXML, L"amp;", 4 ) == 0 )
			{
				*pszOut++ = '&';
				pszXML += 4;
			}
			else if ( RazaStrNICmp( pszXML, L"lt;", 3 ) == 0 )
			{
				*pszOut++ = '<';
				pszXML += 3;
			}
			else if ( RazaStrNICmp( pszXML, L"gt;", 3 ) == 0 )
			{
				*pszOut++ = '>';
				pszXML += 3;
			}
			else if ( RazaStrNICmp( pszXML, L"quot;", 5 ) == 0 )
			{
				*pszOut++ = '\"';
				pszXML += 5;
			}
			else if ( RazaStrNICmp( pszXML, L"apos;", 5 ) == 0 )
			{
				*pszOut++ = '\'';
				pszXML += 5;
			}
			else if ( RazaStrNICmp( pszXML, L"nbsp;", 5 ) == 0 )
			{
				*pszOut++ = ' ';
				pszXML += 5;
			}
			else if ( *pszXML == '#' )
			{
				int32_t nChar;
				pszXML++;
				if ( pszXML >= pszNull || ! *pszXML || ! iswdigit( *pszXML ) ) break;

				if ( swscanf_s( pszXML, L"%d;", &nChar ) == 1 )
				{
					*pszOut++ = (wchar_t)nChar;
					while ( *pszXML && *pszXML != ';' ) pszXML++;
					if ( pszXML >= pszNull || ! *pszXML ) break;
					pszXML++;
				}
			}
			else
			{
				*pszOut++ = '&';
			}
		}
		else
		{
			*pszOut++ = *pszXML++;
		}
	}

	strValue.resize( (int32_t)( pszOut - pszValue ) );

	return strValue;
}
