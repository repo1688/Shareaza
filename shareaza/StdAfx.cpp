#pragma warning ( disable : 4201 )	// nonstandard extension used : nameless struct / union
#pragma warning ( disable : 4574 )	// '...' is defined to be '0': did you mean to use '#if ...'?
#pragma warning ( disable : 4986 )	// exception specification does not match previous declaration

#include "StdAfx.h"

const wchar_t* protocolNames[] =
{
	L"",
	L"Gnutella1",
	L"Gnutella2",
	L"eDonkey2000",
	L"HTTP",
	L"FTP",
	L"BitTorrent",
	L"Kademlia",
	L"DC++",
	L"",
	L"HTTPS",
	L"FTPS"
};

const wchar_t* protocolAbbr[] =
{
	L"",
	L"G1",
	L"G2",
	L"ED2K",
	L"HTTP",
	L"FTP",
	L"BT",
	L"KAD",
	L"DC++",
	L"",
	L"HTTPS",
	L"FTPS"
};

// Protocol resource IDs (for icons)
const UINT protocolIDs[] =
{
	ID_NETWORK_NULL,
	ID_NETWORK_G1,
	ID_NETWORK_G2,
	ID_NETWORK_ED2K,
	ID_NETWORK_HTTP,
	ID_NETWORK_FTP,
	ID_NETWORK_BT,
	ID_NETWORK_KAD,
	ID_NETWORK_DC,
	NULL,
	ID_NETWORK_HTTP,
	ID_NETWORK_FTP
};

// Protocol default ports
const uint16_t protocolPorts[] =
{
	6346,	// Unknown
	6346,	// Gnutella
	6346,	// Gnutella2
	4661,	// eDonkey2000
	80,		// HTTP
	21,		// FTP
	6881,	// BitTorrent
	4662,	// Kademlia
	411,	// DC++
	0,		// (unused)
	443,	// HTTPS
	990		// FTPS (implicit TLS; explicit AUTH TLS also uses 21)
};

static int64_t GetQPCFrequency()
{
	LARGE_INTEGER freq;
	if ( ! QueryPerformanceFrequency( &freq ) || freq.QuadPart <= 0 )
		return 0;
	return freq.QuadPart;
}

int64_t GetMicroCount()
{
	static const int64_t Freq = GetQPCFrequency();
	if ( Freq == 0 )
		return (int64_t)GetTickCount() * 1000;

	LARGE_INTEGER count;
	QueryPerformanceCounter( &count );
	// Original code computed ( 1000000 * ( Count - FirstCount ) ) / Freq,
	// which overflows signed 64-bit after ~10 days at a 10 MHz QPC frequency.
	const int64_t sec = count.QuadPart / Freq;
	const int64_t rem = count.QuadPart % Freq;
	return sec * 1000000 + ( rem * 1000000 ) / Freq;
}

static const UINT primes[] =
{
	11,			13,			17,			19,			23,			29,
	31,			61,			127,		251,		347,		509,
	631,		761,		887,		1021,		1531,		2039,
	3067,		4093,		5119,		6143,		7159,		8191,
	9209,		10223,		11261,		12227,		13309,		14327,
	16381,		20479,		24571,		28669,		32749,		49139,
	65521,		98299,		131071,		196597,		262139,		327673
};

UINT GetBestHashTableSize(UINT nCount)
{
	const UINT* last  = primes + ( sizeof( primes ) / sizeof( primes[ 0 ] ) - 1 );
	const UINT value  = ( nCount + nCount / 5 );
	return * std::lower_bound( primes, last, value, std::less< UINT >() );	// + 20%
}

// Disable exceptions if the memory allocation fails

class NoThrowNew
{
public:
	NoThrowNew() throw()
	{
		std::set_new_handler( &NoThrowNew::OutOfMemoryHandlerStd );
		_set_new_handler( &NoThrowNew::OutOfMemoryHandler );
	}

private:
	static void __cdecl OutOfMemoryHandlerStd() throw()
	{
	}

	static int32_t __cdecl OutOfMemoryHandler(size_t /* nSize */) throw()
	{
		return 0;
	}
};

NoThrowNew initNoThrowNew;
