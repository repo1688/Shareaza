#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Datagrams.h"
#include "DCPacket.h"
#include "DCClient.h"
#include "Network.h"
#include "QueryHit.h"
#include "Security.h"

CDCPacket::CDCPacketPool CDCPacket::POOL;

CDCPacket::CDCPacket()
	: CPacket( PROTOCOL_DC )
{
}

CDCPacket::~CDCPacket()
{
}

std::wstring CDCPacket::GetType() const
{
	if ( m_nLength )
	{
		if ( *m_pBuffer == '<' )
			return L"Chat";
		else if ( *m_pBuffer == '|' )
			return L"Ping";
		else if ( *m_pBuffer == '$' )
		{
			const uint8_t* p = m_pBuffer;
			for ( uint32_t n = m_nLength; n && *p != ' ' && *p != '|' ; ++p, --n );
			return std::wstring( (const char*)&m_pBuffer[ 1 ], (const char*)&m_pBuffer[ 1 ] + ( p - m_pBuffer - 1 ) );
		}
	}
	return std::wstring();
}

std::wstring CDCPacket::ToHex() const
{
	const uint8_t* p = m_pBuffer;
	uint32_t n = m_nLength;
	if ( n )
	{
		if ( *p == '$' )
		{
			for ( ; n && *p != ' ' && *p != '|' ; ++p, --n );
			if ( n && *p == ' ' )
			{
				++p;
				--n;
			}
		}
	}
	if ( ! n )
		return std::wstring();

	const wchar_t* pszHex = L"0123456789ABCDEF";

	// Make a string and open it to write the characters in it directly, for speed
	std::wstring strDump;
	wchar_t* pszDump = ( strDump.resize( (std::max)( size_t( n * 3 ), strDump.size() ) ), &strDump[0] ); // Each byte will become 3 characters

	// Loop i down each byte in the packet
	for ( uint32_t i = 0 ; i < n ; i++ )
	{
		// Copy the byte at i into an integer called nChar
		int32_t nChar = p[i];

		// If this isn't the very start, write a space into the text
		if ( i ) *pszDump++ = ' '; // Write a space at pszDump, then move the pszDump pointer forward to the next character

		// Express the byte as two characters in the text, "00" through "FF"
		*pszDump++ = pszHex[ nChar >> 4 ];
		*pszDump++ = pszHex[ nChar & 0x0F ];
	}

	// Write a null terminator beyond the characters we wrote, close direct memory access to the string, and return it
	*pszDump = 0;
	strDump.resize( wcslen( strDump.c_str() ) );
	return strDump;
}

std::wstring CDCPacket::ToASCII() const
{
	const uint8_t* p = m_pBuffer;
	uint32_t n = m_nLength;
	if ( n )
	{
		if ( *p == '$' )
		{
			for ( ; n && *p != ' ' && *p != '|' ; ++p, --n );
			if ( n && *p == ' ' )
			{
				++p;
				--n;
			}
		}
	}
	if ( ! n )
		return std::wstring();

	// Make a string and get direct access to its memory buffer
	std::string strDump;
	char* pszDump = ( strDump.resize( (std::max)( size_t( n + 1 ), strDump.size() ) ), &strDump[0] ); // We'll write a character for each byte, and 1 more for the null terminator

	// Loop i down each byte in the packet
	for ( uint32_t i = 0 ; i < n ; i++ )
	{
		// Copy the byte at i into an integer called nChar
		int32_t nChar = p[i];

		// If the byte is 32 or greater, read it as an ASCII character and copy that character into the string
		*pszDump++ = CHAR( nChar >= 32 ? nChar : '.' ); // If it's 0-31, copy in a period instead
	}

	// Write a null terminator beyond the characters we wrote, close direct memory access to the string, and return it
	*pszDump = 0;
	strDump.resize( strlen( strDump.c_str() ) );
	return WideFromAscii( strDump.c_str() ).c_str();
}

void CDCPacket::Reset()
{
	CPacket::Reset();
}

void CDCPacket::ToBuffer(CBuffer* pBuffer, bool /*bTCP*/)
{
	assert( m_pBuffer && m_nLength );

	pBuffer->Add( m_pBuffer, m_nLength );
}

CDCPacket* CDCPacket::ReadBuffer(CBuffer* pBuffer)
{
	CDCPacket* pPacket = NULL;

	if ( pBuffer->m_nLength &&
		( pBuffer->m_pBuffer[ 0 ] == '$' ||
		  pBuffer->m_pBuffer[ 0 ] == '<' ||
		  pBuffer->m_pBuffer[ 0 ] == '|' ) )
	{
		for ( uint32_t i = 0; i < pBuffer->m_nLength ; ++i )
		{
			if ( pBuffer->m_pBuffer[ i ] == '|' )
			{
				pPacket = CDCPacket::New( pBuffer->m_pBuffer, i + 1 );
				pBuffer->Remove( i + 1 );
				break;
			}
		}
	}

	return pPacket;
}

#ifdef _DEBUG

void CDCPacket::Debug(const wchar_t* pszReason) const
{
	std::wstring strOutput;
	strOutput = std::format( L"[DC++] {} ",  pszReason  );
	CPacket::Debug( strOutput.c_str() );
}

#endif // _DEBUG

BOOL CDCPacket::OnPacket(const SOCKADDR_IN* pHost)
{
	SmartDump( pHost, TRUE, FALSE );

	if ( m_nLength > 4 && memcmp( m_pBuffer, "$SR ", 4 ) == 0 )
	{
		if ( ! OnCommonHit( pHost ) )
		{
			wprintf( L"Received a malformatted query hit packet from %s, ignoring.\n", WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str() );
		}
		return TRUE;
	}
	else
	{
#ifdef _DEBUG
		std::wstring tmp;
		tmp = std::format( L"Unknown packet from {}:{}.", 
			WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(), 
			htons( pHost->sin_port )  );
		Debug( tmp.c_str() );
#endif // _DEBUG
	}

	return FALSE;
}

BOOL CDCPacket::OnCommonHit(const SOCKADDR_IN* /* pHost */)
{
	if ( CQueryHit* pHit = CQueryHit::FromDCPacket( this ) )
	{
		// Assume UDP is stable
		Datagrams.SetStable();

		Network.OnQueryHits( pHit );
	}

	return TRUE;
}
