#pragma once

#include <set>
#include <vector>
#include <functional>


// Produces two arguments divided by comma, where first argument is a string itself
// and second argument is a string length without null terminator

inline bool IsSpaceW(wchar_t ch)
{
	return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n';
}

bool IsCharacter(wchar_t nChar);
bool IsHiragana(wchar_t nChar);
bool IsKatakana(wchar_t nChar);
bool IsKanji(wchar_t nChar);
bool IsWord(const wchar_t* pszString, size_t nStart, size_t nLength);
void IsType(const wchar_t* pszString, size_t nStart, size_t nLength, bool& bWord, bool& bDigit, bool& bMix);

typedef enum
{
	sNone		= 0,
	sNumeric	= 1,
	sRegular	= 2,
	sKanji		= 4,
	sHiragana	= 8,
	sKatakana	= 16
} ScriptType;

class CLowerCaseTable
{
public:
	explicit CLowerCaseTable();
	wchar_t operator()(wchar_t cLookup) const;
	std::wstring& operator()(std::wstring& strSource) const;

	// Convert string to lower case and do character substitutes:
	// ".", "_" and "+" to " "; "[" and "{" to "("; "]" and "}" to ")".
	std::wstring& Clean(std::wstring& strSource) const;

private:
	wchar_t cTable[ 65536 ];

	CLowerCaseTable(const CLowerCaseTable&);
};

extern const CLowerCaseTable ToLower;

// Encode Unicode text to UTF-8 text
std::string UTF8Encode(const std::wstring& strInput);
std::string UTF8Encode(const wchar_t* psInput, int32_t nInput);

// Decode UTF-8 text to Unicode text
std::wstring UTF8Decode(const std::string& strInput);
std::wstring UTF8Decode(const char* psInput, int32_t nInput);

// Encode Unicode text to the system ANSI code page (RazaEncodingAnsi)
std::string AnsiEncode(const wchar_t* psInput, int32_t nInput = -1);
std::string AnsiEncode(const std::wstring& strInput);

// Decode the system ANSI code page (RazaEncodingAnsi) to Unicode text
std::wstring AnsiDecode(const char* psInput, int32_t nInput = -1);
std::wstring AnsiDecode(const std::string& strInput);

// Encode "hello world" into "hello%20world"
std::wstring URLEncode(const wchar_t* pszInput);

// Decode "hello%20world" back to "hello world"
std::wstring URLDecode(const wchar_t* pszInput);
std::wstring URLDecode(const char* psInput, int32_t nInput);
std::wstring URLDecode(const std::string& strInput);

// Decodes properly encoded URLs
std::wstring URLDecodeANSI(const wchar_t* pszInput);

// Decodes URLs with extended characters
std::wstring URLDecodeUnicode(const wchar_t* pszInput);

// Case independent string search
const wchar_t* StrIStr(const wchar_t* pszString, const wchar_t* pszSubString);
const wchar_t* StrNIStr(const wchar_t* pszString, const wchar_t* pszSubString, size_t nlen);

// Convert string to integer (64-bit, decimal only, with sign, no spaces allowed). Returns false on error.
bool atoin(const char* pszString, size_t nLen, int64_t& nNum);

// Split string using delimiter to string vector
void Split(const std::wstring& strSource, wchar_t cDelimiter, std::vector<std::wstring>& pAddIt, BOOL bAddFirstEmpty = FALSE);

// StartsWith("hello world", "hello") is true
BOOL StartsWith(const std::wstring& sInput, const wchar_t* pszText, size_t nLen);
inline BOOL StartsWith(const std::wstring& sInput, const wchar_t* pszText) { return StartsWith( sInput, pszText, wcslen( pszText ) ); }

// Load all text from file (Unicode-compatible)
std::wstring LoadFile(const wchar_t* pszPath);

// Replaces a substring with another (case-insensitive)
BOOL ReplaceNoCase(std::wstring& sInStr, const wchar_t* pszOldStr, const wchar_t* pszNewStr);

BOOL IPv6FromString(std::wstring sIPv6, sockaddr_in6* pAddress);
BOOL IPv6FromString(std::wstring sIPv6, in6_addr* pAddress);

std::wstring IPv4Or6ToString(in_addr* pIPv4, in6_addr* pIPv6);

std::wstring IPv6ToString(const in6_addr* pAddress, bool bForUrl = true);

std::wstring HostToString(const sockaddr* pHost);

// Returns "a.a.a.a:port"
std::wstring HostToString(const sockaddr_in* pHost);

// Returns "[FFFF:FFFF:FFFF:FFFF:FFFF:FFFF:FFFF:FFFF]:port"
std::wstring HostToString(const sockaddr_in6* pHost);

// Function is used to split a phrase in Asian languages to separate keywords
// to ease keyword matching, allowing user to type as in the natural language.
// Spacebar key is not a convenient way to separate keywords with IME, and user
// may not know how application is keywording their files.
//
// The function splits katakana, Hiragana and CJK phrases out of the input string.
// ToDo: "minus" words and quoted phrases for Asian languages may not work correctly in all cases.
std::wstring MakeKeywords(const std::wstring& strPhrase, bool bExpression = true);

typedef std::pair< const wchar_t*, size_t > WordEntry;

struct CompareWordEntries
{
	bool operator()(const WordEntry& lhs, const WordEntry& rhs) const
	{
		int32_t cmp = RazaStrNICmp( lhs.first, rhs.first, std::min( lhs.second, rhs.second ) );
		return ( cmp < 0 || cmp == 0 && lhs.second < rhs.second );
	}
};

typedef std::set< WordEntry, CompareWordEntries > WordTable;

void BuildWordTable(const wchar_t* pszWord, WordTable& oWords, WordTable& oNegWords);

// Skip slashes starting from nAdd position
const wchar_t* SkipSlashes(const wchar_t* pszURL, int32_t nAdd = 0);

// Replace all symbols with code less than space by underscore symbols
void SafeString(std::wstring& strInput);

// Escape unsafe symbols
std::wstring Escape(const std::wstring& strValue);

// Unescape unsafe symbols
std::wstring Unescape(const wchar_t* pszXML, int32_t nLength = -1);

// Split text into non-empty tokens separated by any character in pszDelims
std::vector< std::wstring > SplitTokens(const std::wstring& sText, const wchar_t* pszDelims);
