

#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "CrawlSession.h"
#include "Datagrams.h"
#include "DiscoveryServices.h"
#include "RouteCache.h"
#include "G1Neighbour.h"
#include "G2Neighbour.h"
#include "G2Packet.h"
#include "G1Packet.h"
#include "GProfile.h"
#include "Handshakes.h"
#include "HostCache.h"
#include "LocalSearch.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHit.h"
#include "QueryKeys.h"
#include "QuerySearch.h"
#include "SearchManager.h"
#include "Security.h"
#include "Statistics.h"
#include "VendorCache.h"



CG2Packet::CG2PacketPool CG2Packet::POOL;


//////////////////////////////////////////////////////////////////////
// CG2Packet construction

CG2Packet::CG2Packet()
	: CPacket		( PROTOCOL_G2 )
	, m_nType		( G2_PACKET_NULL )
	, m_bCompound	( FALSE )
{
	m_bBigEndian = FALSE;
}

CG2Packet::~CG2Packet()
{
}

//////////////////////////////////////////////////////////////////////
// CG2Packet reset

void CG2Packet::Reset()
{
	CPacket::Reset();

	m_nType			= G2_PACKET_NULL;
	m_bCompound		= FALSE;
	m_bBigEndian	= FALSE;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet construct from byte source

CG2Packet* CG2Packet::New(uint8_t* pSource)
{
	CG2Packet* pPacket = New();

	uint8_t nInput		= *pSource++;

	uint8_t nLenLen	= ( nInput & 0xC0 ) >> 6;
	uint8_t nTypeLen	= ( nInput & 0x38 ) >> 3;
	uint8_t nFlags		= ( nInput & 0x07 );

	pPacket->m_bCompound	= ( nFlags & G2_FLAG_COMPOUND ) ? TRUE : FALSE;
	pPacket->m_bBigEndian	= ( nFlags & G2_FLAG_BIG_ENDIAN ) ? TRUE : FALSE;

	uint32_t nLength = 0;

	if ( pPacket->m_bBigEndian )
	{
		for ( nLength = 0 ; nLenLen-- ; )
		{
			nLength <<= 8;
			nLength |= *pSource++;
		}
	}
	else
	{
		uint8_t* pLenOut = (uint8_t*)&nLength;
		while ( nLenLen-- ) *pLenOut++ = *pSource++;
	}

	nTypeLen++;
	CopyMemory( &pPacket->m_nType, pSource, nTypeLen );
	pSource += nTypeLen;

	pPacket->Write( pSource, nLength );

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet construct wrapping G1 packet

CG2Packet* CG2Packet::New(G2_PACKET nType, CG1Packet* pWrap, int32_t nMinTTL)
{
	CG2Packet* pPacket = New( nType, FALSE );

	GNUTELLAPACKET pHeader;

	pHeader.m_oGUID		= pWrap->m_oGUID.storage();
	pHeader.m_nType		= pWrap->m_nType;
	pHeader.m_nTTL		= min( pWrap->m_nTTL, uint8_t(nMinTTL) );
	pHeader.m_nHops		= pWrap->m_nHops;
	pHeader.m_nLength	= (LONG)pWrap->m_nLength;

	pPacket->Write( &pHeader, sizeof(pHeader) );
	pPacket->Write( pWrap->m_pBuffer, pWrap->m_nLength );

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet clone

CG2Packet* CG2Packet::Clone() const
{
	CG2Packet* pPacket = CG2Packet::New( m_nType, m_bCompound );
	pPacket->Write( m_pBuffer, m_nLength );
	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet sub-packet write

void CG2Packet::WritePacket(CG2Packet* pPacket)
{
	if ( pPacket == NULL ) return;
	WritePacket( pPacket->m_nType, pPacket->m_nLength, pPacket->m_bCompound );
	Write( pPacket->m_pBuffer, pPacket->m_nLength );
}

//////////////////////////////////////////////////////////////////////
// CG2Packet sub-packet write

void CG2Packet::WritePacket(G2_PACKET nType, uint32_t nLength, BOOL bCompound)
{
	assert( G2_TYPE_LEN( nType ) > 0 && G2_TYPE_LEN( nType ) < 9 );
	assert( nLength <= 0xFFFFFF );

	uint8_t nTypeLen	= (uint8_t)( G2_TYPE_LEN( nType ) - 1 ) & 0x07;	// 0..7
	uint8_t nLenLen	= 1;	// 1, 2, 3

	if ( nLength > 0xFF )
	{
		nLenLen++;
		if ( nLength > 0xFFFF ) nLenLen++;
	}

	uint8_t nFlags = ( nLenLen << 6 ) + ( nTypeLen << 3 );

	if ( bCompound ) nFlags |= G2_FLAG_COMPOUND;
	if ( m_bBigEndian ) nFlags |= G2_FLAG_BIG_ENDIAN;

	WriteByte( nFlags );

	if ( m_bBigEndian )
	{
		switch ( nLenLen )
		{
		case 3:
			WriteByte( (uint8_t)( ( nLength >> 16 ) & 0xFF ) );
		case 2:
			WriteByte( (uint8_t)( ( nLength >> 8 ) & 0xFF ) );
		case 1:
			WriteByte( (uint8_t)( nLength & 0xFF ) );
		}
	}
	else
	{
		Write( &nLength, nLenLen );
	}

	Write( &nType, nTypeLen + 1 );

	m_bCompound = TRUE;	// This must be compound now
}

//////////////////////////////////////////////////////////////////////
// CG2Packet sub-packet read

BOOL CG2Packet::ReadPacket(G2_PACKET& nType, uint32_t& nLength, BOOL* pbCompound)
{
	if ( GetRemaining() == 0 ) return FALSE;

	uint8_t nInput = ReadByte();
	if ( nInput == 0 ) return FALSE;

	uint8_t nLenLen	= ( nInput & 0xC0 ) >> 6;
	uint8_t nTypeLen	= ( nInput & 0x38 ) >> 3;
	uint8_t nFlags		= ( nInput & 0x07 );

	if ( GetRemaining() < nTypeLen + nLenLen + 1u ) RazaThrowUserException();

	if ( m_bBigEndian )
	{
		for ( nLength = 0 ; nLenLen-- ; )
		{
			nLength <<= 8;
			nLength |= ReadByte();
		}
	}
	else
	{
		nLength = 0;
		Read( &nLength, nLenLen );
	}

	if ( GetRemaining() < nLength + nTypeLen + 1u ) RazaThrowUserException();

	nType = G2_PACKET_NULL;
	Read( &nType, nTypeLen + 1 );

	if ( pbCompound )
	{
		*pbCompound = ( nFlags & G2_FLAG_COMPOUND ) == G2_FLAG_COMPOUND;
	}
	else
	{
		if ( nFlags & G2_FLAG_COMPOUND ) SkipCompound( nLength );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet skip compound sub-packets

BOOL CG2Packet::SkipCompound()
{
	if ( m_bCompound )
	{
		uint32_t nLength = m_nLength;
		if ( ! SkipCompound( nLength ) ) return FALSE;
	}

	return TRUE;
}

BOOL CG2Packet::SkipCompound(uint32_t& nLength, uint32_t nRemaining)
{
	uint32_t nStart	= m_nPosition;
	uint32_t nEnd		= m_nPosition + nLength;

	while ( m_nPosition < nEnd )
	{
		uint8_t nInput = ReadByte();
		if ( nInput == 0 ) break;

		uint8_t nLenLen	= ( nInput & 0xC0 ) >> 6;
		uint8_t nTypeLen	= ( nInput & 0x38 ) >> 3;
//		BYTE nFlags		= ( nInput & 0x07 );

		if ( m_nPosition + nTypeLen + nLenLen + 1 > nEnd ) RazaThrowUserException();

		uint32_t nPacket = 0;

		if ( m_bBigEndian )
		{
			for ( nPacket = 0 ; nLenLen-- ; )
			{
				nPacket <<= 8;
				nPacket |= ReadByte();
			}
		}
		else
		{
			Read( &nPacket, nLenLen );
		}

		if ( m_nPosition + nTypeLen + 1 + nPacket > nEnd ) RazaThrowUserException();

		m_nPosition += nPacket + nTypeLen + 1;
	}

	nEnd = m_nPosition - nStart;
	if ( nEnd > nLength ) RazaThrowUserException();
	nLength -= nEnd;

	return nRemaining ? nLength >= nRemaining : TRUE;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet read a TO block

BOOL CG2Packet::GetTo(Hashes::Guid& oGUID)
{
	if ( m_bCompound == FALSE ) return FALSE;
	if ( GetRemaining() < 4 + 16 ) return FALSE;

	uint8_t* pTest = m_pBuffer + m_nPosition;

	if ( pTest[0] != 0x48 ) return FALSE;
	if ( pTest[1] != 0x10 ) return FALSE;
	if ( pTest[2] != 'T' ) return FALSE;
	if ( pTest[3] != 'O' ) return FALSE;

	CopyMemory( &oGUID[ 0 ], pTest + 4, oGUID.byteCount );

	return BOOL( oGUID.validate() );
}

//////////////////////////////////////////////////////////////////////
// CG2Packet seek to a wrapped packet (past compound)

BOOL CG2Packet::SeekToWrapped()
{
	m_nPosition = 0;

	if ( ! SkipCompound() ) return FALSE;
	if ( GetRemaining() < sizeof(GNUTELLAPACKET) ) return FALSE;

	GNUTELLAPACKET* pHead = (GNUTELLAPACKET*)( m_pBuffer + m_nPosition );
	return (uint32_t)GetRemaining() >= sizeof(GNUTELLAPACKET) + pHead->m_nLength;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet strings with UTF-8 encoding

std::wstring CG2Packet::ReadString(uint32_t nMaximum)
{
	std::wstring strString;

	nMaximum = min( nMaximum, m_nLength - m_nPosition );
	if ( ! nMaximum ) return strString;

	const char* pszInput	= (const char*)m_pBuffer + m_nPosition;
	const char* pszScan	= pszInput;
//	BOOL bEncoded	= FALSE;

    uint32_t nLength = 0;
	for ( ; nLength < nMaximum ; nLength++ )
	{
		m_nPosition++;
		if ( ! *pszScan ) break;
		pszScan ++;
	}

	return UTF8Decode( pszInput, nLength );
}

void CG2Packet::WriteString(const wchar_t* pszString, BOOL bNull)
{
	if ( *pszString == NULL )
	{
		if ( bNull ) WriteByte( 0 );
		return;
	}

	std::string strUTF8 = UTF8Encode( pszString, (int32_t)_tcslen( pszString ) );

	if ( bNull )
	{
		Write( strUTF8.c_str(), strUTF8.length() + 1 );
	}
	else
		Write( strUTF8.c_str(), strUTF8.length() );
}

void CG2Packet::WriteString(const char* pszString, BOOL bNull)
{
	if ( *pszString == NULL )
	{
		if ( bNull ) WriteByte( 0 );
		return;
	}

	Write( pszString, static_cast< int32_t >( strlen(pszString) + ( bNull ? 1 : 0 ) ) );
}

int32_t CG2Packet::GetStringLen(const wchar_t* pszString) const
{
	if ( *pszString == 0 )
		return 0;

	int32_t nLength = WideCharToMultiByte( CP_UTF8, 0, pszString, -1, NULL, 0, NULL, NULL );

	return ( nLength > 0 ) ? ( nLength - 1 ) : 0;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet to buffer

void CG2Packet::ToBuffer(CBuffer* pBuffer, bool /*bTCP*/)
{
	assert( G2_TYPE_LEN( m_nType ) > 0 );

	uint8_t nLenLen	= 1;
	uint8_t nTypeLen	= (uint8_t)( G2_TYPE_LEN( m_nType ) - 1 ) & 0x07;

	if ( m_nLength > 0xFF )
	{
		nLenLen++;
		if ( m_nLength > 0xFFFF ) nLenLen++;
	}

	uint8_t nFlags = ( nLenLen << 6 ) + ( nTypeLen << 3 );

	if ( m_bCompound ) nFlags |= G2_FLAG_COMPOUND;
	if ( m_bBigEndian ) nFlags |= G2_FLAG_BIG_ENDIAN;

	// Abort if the buffer isn't big enough for the packet
	if ( !pBuffer->EnsureBuffer( 1 + nLenLen + nTypeLen + 1 + m_nLength ) )
		return;

	pBuffer->Add( &nFlags, 1 );

	if ( m_bBigEndian )
	{
		uint8_t* pOut = pBuffer->m_pBuffer + pBuffer->m_nLength;
		pBuffer->m_nLength += nLenLen;

		if ( nLenLen >= 3 ) *pOut++ = (uint8_t)( ( m_nLength >> 16 ) & 0xFF );
		if ( nLenLen >= 2 ) *pOut++ = (uint8_t)( ( m_nLength >> 8 ) & 0xFF );
		*pOut++ = (uint8_t)( m_nLength & 0xFF );
	}
	else
	{
		pBuffer->Add( &m_nLength, nLenLen );
	}

	pBuffer->Add( &m_nType, nTypeLen + 1 );

	pBuffer->Add( m_pBuffer, m_nLength );
}

//////////////////////////////////////////////////////////////////////
// CG2Packet buffer stream read

CG2Packet* CG2Packet::ReadBuffer(CBuffer* pBuffer)
{
	if ( pBuffer == NULL ) return NULL;

	if ( pBuffer->m_nLength == 0 ) return NULL;
	uint8_t nInput = *(pBuffer->m_pBuffer);

	if ( nInput == 0 )
	{
		pBuffer->Remove( 1 );
		return NULL;
	}

	uint8_t nLenLen	= ( nInput & 0xC0 ) >> 6;
	uint8_t nTypeLen	= ( nInput & 0x38 ) >> 3;
	uint8_t nFlags		= ( nInput & 0x07 );

	if ( (uint32_t)pBuffer->m_nLength < (uint32_t)nLenLen + nTypeLen + 2 ) return NULL;

	uint32_t nLength = 0;

	if ( nFlags & G2_FLAG_BIG_ENDIAN )
	{
		uint8_t* pLenIn = pBuffer->m_pBuffer + 1;

		for ( uint8_t nIt = nLenLen ; nIt ; nIt-- )
		{
			nLength <<= 8;
			nLength |= *pLenIn++;
		}
	}
	else
	{
		uint8_t* pLenIn	= pBuffer->m_pBuffer + 1;
		uint8_t* pLenOut	= (uint8_t*)&nLength;
		for ( uint8_t nLenCnt = nLenLen ; nLenCnt-- ; ) *pLenOut++ = *pLenIn++;
	}

	if ( (uint32_t)pBuffer->m_nLength < (uint32_t)nLength + nLenLen + nTypeLen + 2 )
		return NULL;

	CG2Packet* pPacket = CG2Packet::New( pBuffer->m_pBuffer );
	pBuffer->Remove( nLength + nLenLen + nTypeLen + 2 );

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG2Packet debug

std::wstring CG2Packet::GetType() const
{
	std::string sType;
	sType.append( (const char*)&m_nType, G2_TYPE_LEN( m_nType ) );

	return WideFromAscii( sType.c_str() );
}

#ifdef DEBUG_G2

std::wstring CG2Packet::ToASCII() const
{
	if ( ! m_bCompound )
		return CPacket::ToASCII();

	std::wstring sASCII;

	uint32_t nOrigPosition = m_nPosition;
	const_cast< CG2Packet* >( this )->m_nPosition = 0;
	try
	{
		sASCII = const_cast< CG2Packet* >( this )->Dump( m_nLength );
	}
	catch ( const CRazaException& )
	{
			// Ignore parse errors (malformed data)
		}
	const_cast< CG2Packet* >( this )->m_nPosition = nOrigPosition;

	return sASCII;
}

std::wstring CG2Packet::Dump(uint32_t nTotal)
{
	std::wstring sASCII;

	G2_PACKET nType;
	uint32_t nLength;
	BOOL bCompound;
	while ( m_nPosition < nTotal && ReadPacket( nType, nLength, &bCompound ) )
	{
		uint32_t nOffset = m_nPosition + nLength;

		if ( ! sASCII.empty() ) sASCII += L", ";

		std::string sType;
		sType.append( (const char*)&nType, G2_TYPE_LEN( nType ) );
		sASCII += WideFromAscii( sType.c_str() );

		if ( nLength )
		{
			std::wstring sTmp;
			sTmp = std::format( L"[{}]=",  nLength  );
			sASCII += sTmp;

			if ( bCompound )
				sASCII += L"{ " + Dump( m_nPosition + nLength ) + L" }";
			else if ( nType == G2_PACKET_HUB_STATUS )
			{
				uint16_t nLeafCount = ReadShortBE();
				uint16_t nLeafLimit = ReadShortBE();
				sTmp = std::format( L"{}/{}",  nLeafCount,  nLeafLimit  );
				sASCII += sTmp;
			}
			else if ( nType == G2_PACKET_TIMESTAMP )
			{
				uint32_t tSeen = ReadLongBE();
				sTmp = std::format( L"{}",  tSeen  );
				sASCII += sTmp;
			}
			else if ( nType == G2_PACKET_QUERY_DONE )
			{
				uint32_t nAddress = ReadLongLE();
				uint16_t nPort = 0;
				if ( nLength >= 6 )
					nPort = ReadShortBE();
				uint16_t nLeaves = 0;
				if ( nLength >= 8 )
					nLeaves = ReadShortBE();
				sTmp = std::format( L"{}:{}/{}",  inet_ntoa( *(IN_ADDR*)&nAddress ),  nPort,  nLeaves  );
				sASCII += sTmp;
			}
			else if ( nType == G2_PACKET_QUERY_SEARCH )
			{
				uint32_t nAddress = ReadLongLE();
				uint16_t nPort = ReadShortBE();
				uint32_t tSeen = 0;
				if ( nLength >= 10 )
					tSeen = ReadLongBE();
				sTmp = std::format( L"{}:{}+{}",  inet_ntoa( *(IN_ADDR*)&nAddress ),  nPort,  tSeen  );
				sASCII += sTmp;
			}
			else if ( nType == G2_PACKET_LIBRARY_STATUS )
			{
				uint32_t nFileCount = ReadLongBE();
				uint32_t nFileVolume = ReadLongBE();
				sTmp = std::format( L"{}/{}",  nFileCount,  nFileVolume  );
				sASCII += sTmp;
			}
			else if ( nType == G2_PACKET_NODE_ADDRESS ||
				nType == G2_PACKET_UDP )
			{
				uint32_t nAddress = ReadLongLE();
				uint16_t nPort = ReadShortBE();
				sTmp = std::format( L"{}:{}",  inet_ntoa( *(IN_ADDR*)&nAddress ),  nPort  );
				sASCII += sTmp;
			}
			else
			{
				std::string sDump;
				char* c = ( sDump.resize( (std::max)( size_t( nLength ), sDump.size() ) ), &sDump[0] );
				for ( uint32_t i = 0; i < nLength; ++i )
				{
					c[ i ] = ( m_pBuffer[ m_nPosition + i ] < ' ' ) ? '.' : m_pBuffer[ m_nPosition + i ];
				}
				sDump.resize( nLength );
				sASCII += L"\"" + UTF8Decode( (const char*)sDump, nLength ) + L"\"";
			}
		}

		m_nPosition = nOffset;
	}

	return sASCII;
}

#endif // DEBUG_G2

#ifdef _DEBUG

void CG2Packet::Debug(const wchar_t* pszReason) const
{
	std::wstring strOutput;
	strOutput = std::format( L"[G2] {} Type: {}",  pszReason,  GetType().c_str()  );
	CPacket::Debug( strOutput.c_str() );
}

#endif // _DEBUG

//////////////////////////////////////////////////////////////////////
// CDatagrams G2UDP packet handler

BOOL CG2Packet::OnPacket(const SOCKADDR_IN* pHost)
{
	Statistics.Current.Gnutella2.Incoming++;

	SmartDump( pHost, TRUE, FALSE );

	if ( ! Settings.Gnutella2.EnableToday ) return TRUE;

	// Is it neigbour's packet or stranger's packet?
	CNeighbour* pNeighbour = Neighbours.Get( pHost->sin_addr );
//	CG1Neighbour* pNeighbour1 = static_cast< CG1Neighbour* >
//		( ( pNeighbour && pNeighbour->m_nProtocol == PROTOCOL_G1 ) ? pNeighbour : NULL );
	CG2Neighbour* pNeighbour2 = static_cast< CG2Neighbour* >
		( ( pNeighbour && pNeighbour->m_nProtocol == PROTOCOL_G2 ) ? pNeighbour : NULL );

	if ( Network.RoutePacket( this ) ) return TRUE;

	switch( m_nType )
	{
	case G2_PACKET_QUERY:
		return OnQuery( ( SOCKADDR* ) pHost );
	case G2_PACKET_QUERY_KEY_REQ:
		return OnQueryKeyRequest( pHost );
	case G2_PACKET_HIT:
		return OnCommonHit( pHost );
	case G2_PACKET_HIT_WRAP:
		return OnCommonHit( pHost );
	case G2_PACKET_QUERY_WRAP:
		// G2_PACKET_QUERY_WRAP deprecated and ignored
		break;
	case G2_PACKET_QUERY_ACK:
		return OnQueryAck( pHost );
	case G2_PACKET_QUERY_KEY_ANS:
		return OnQueryKeyAnswer( pHost );
	case G2_PACKET_PING:
		// Pass packet handling to neighbour if any
		return pNeighbour2 ? pNeighbour2->OnPing( this, FALSE ) : OnPing( pHost );
	case G2_PACKET_PONG:
		// Pass packet handling to neighbour if any
		return pNeighbour2 ? pNeighbour2->OnPong( this, FALSE ) : OnPong( pHost );
	case G2_PACKET_PUSH:
		return OnPush( ( SOCKADDR* ) pHost );
	case G2_PACKET_CRAWL_REQ:
		return OnCrawlRequest( pHost );
	case G2_PACKET_CRAWL_ANS:
		return OnCrawlAnswer( pHost );
	case G2_PACKET_KHL_ANS:
		return OnKHLA( pHost );
	case G2_PACKET_KHL_REQ:
		return OnKHLR( pHost );
	case G2_PACKET_DISCOVERY:
		return OnDiscovery( pHost );
	case G2_PACKET_KHL:
		return OnKHL( pHost );

#ifdef _DEBUG
	default:
		std::wstring tmp;
		tmp = std::format( L"Unknown packet from {}:{}.", 
			WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(), 
			htons( pHost->sin_port )  );
		Debug( tmp.c_str() );
#endif // _DEBUG
	}

	return TRUE;
}

BOOL CG2Packet::OnPacket(const SOCKADDR_IN6* pHost)
{
	Statistics.Current.Gnutella2.Incoming++;

	SmartDump( pHost, TRUE, FALSE );

	if ( ! Settings.Gnutella2.EnableToday ) return TRUE;

	// Is it neigbour's packet or stranger's packet?
	CNeighbour* pNeighbour = Neighbours.Get( pHost->sin6_addr );
//	CG1Neighbour* pNeighbour1 = static_cast< CG1Neighbour* >
//		( ( pNeighbour && pNeighbour->m_nProtocol == PROTOCOL_G1 ) ? pNeighbour : NULL );
	CG2Neighbour* pNeighbour2 = static_cast< CG2Neighbour* >
		( ( pNeighbour && pNeighbour->m_nProtocol == PROTOCOL_G2 ) ? pNeighbour : NULL );

	if ( Network.RoutePacket( this ) ) return TRUE;

	switch( m_nType )
	{
	case G2_PACKET_QUERY:
//		return OnQuery( pHost );
	case G2_PACKET_QUERY_KEY_REQ:
//		return OnQueryKeyRequest( pHost );
	case G2_PACKET_HIT:
//		return OnCommonHit( pHost );
	case G2_PACKET_HIT_WRAP:
//		return OnCommonHit( pHost );
	case G2_PACKET_QUERY_WRAP:
		// G2_PACKET_QUERY_WRAP deprecated and ignored
		break;
	case G2_PACKET_QUERY_ACK:
//		return OnQueryAck( pHost );
	case G2_PACKET_QUERY_KEY_ANS:
//		return OnQueryKeyAnswer( pHost );
	case G2_PACKET_PING:
		// Pass packet handling to neighbour if any
		return pNeighbour2 ? pNeighbour2->OnPing( this, FALSE ) : OnPing( pHost );
	case G2_PACKET_PONG:
		// Pass packet handling to neighbour if any
		return pNeighbour2 ? pNeighbour2->OnPong( this, FALSE ) : OnPong( pHost );
	case G2_PACKET_PUSH:
		return OnPush( (SOCKADDR*) pHost );
	case G2_PACKET_CRAWL_REQ:
//		return OnCrawlRequest( pHost );
	case G2_PACKET_CRAWL_ANS:
//		return OnCrawlAnswer( pHost );
	case G2_PACKET_KHL_ANS:
//		return OnKHLA( pHost );
	case G2_PACKET_KHL_REQ:
//		return OnKHLR( pHost );
	case G2_PACKET_DISCOVERY:
//		return OnDiscovery( pHost );
	case G2_PACKET_KHL:
//		return OnKHL( pHost );

	default:
		std::wstring tmp;
		tmp = std::format( L"Unknown packet from {}:{}.", 
			IPv6ToString( &pHost->sin6_addr ).c_str() , 
			htons( pHost->sin6_port )  );
		#ifdef _DEBUG
			Debug( tmp.c_str() );
		#endif
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams PING packet handler

BOOL CG2Packet::OnPing(const SOCKADDR_IN* pHost)
{
	Datagrams.Send( pHost, CG2Packet::New( G2_PACKET_PONG ) );
	return TRUE;
}

BOOL CG2Packet::OnPing(const SOCKADDR_IN6* pHost)
{
	Datagrams.Send( pHost, CG2Packet::New( G2_PACKET_PONG ) );
	return TRUE;
}

BOOL CG2Packet::OnPong(const SOCKADDR_IN* pHost)
{
	if ( ! m_bCompound ) return TRUE;

	BOOL bRelayed = FALSE;
	G2_PACKET nType;
	uint32_t nLength;

	while ( ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = m_nPosition + nLength;
		if ( nType == G2_PACKET_RELAY ) bRelayed = TRUE;
		m_nPosition = nOffset;
	}

	

	if ( bRelayed && ! Datagrams.IsStable() && ! Network.IsConnectedTo( &pHost->sin_addr ) ){
		CHostCacheHostPtr pCache = HostCache.Gnutella2.Find( &pHost->sin_addr  );
		uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
		//If we firewaled than we can't get udp packed from host that we don't send it
		if ( ! pCache )
			Datagrams.SetStable();
	}
			
	

	return TRUE;
}

BOOL CG2Packet::OnPong(const SOCKADDR_IN6* pHost)
{
	if ( ! m_bCompound ) return TRUE;

	BOOL bRelayed = FALSE;
	G2_PACKET nType;
	uint32_t nLength;

	while ( ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = m_nPosition + nLength;
		if ( nType == G2_PACKET_RELAY ) bRelayed = TRUE;
		m_nPosition = nOffset;
	}

	

	if ( bRelayed && ! Datagrams.IsStable( true ) && ! Network.IsConnectedTo( &pHost->sin6_addr ) ){
		CHostCacheHostPtr pCache = HostCache.Gnutella2.Find( &pHost->sin6_addr  );
		uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
		//If we firewaled than we can't get udp packed from host that we don't send it
		if ( ! pCache )
			Datagrams.SetStableIPv6();
	}
			
	

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams QUERY packet handler

BOOL CG2Packet::OnQuery(const SOCKADDR* pHost)
{
	Statistics.Current.Gnutella2.Queries++;

	CQuerySearchPtr pSearch = CQuerySearch::FromPacket( this, pHost );
	if ( ! pSearch || pSearch->m_bDropMe ||	// Malformed query
		 ! pSearch->m_bUDP )	// Forbid query with firewalled return address
	{
		if ( ! pSearch || ! pSearch->m_bUDP )
		{
			DEBUG_ONLY( Debug( L"Malformed Query." ) );
			wprintf( L"Received a malformatted query packet from %s, ignoring.\n", HostToString( pHost ).c_str() );
		}
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	if ( pSearch->IsIPv6Endpoint() ? Security.IsDenied( &pSearch->m_pEndpointIPv6.sin6_addr ) : Security.IsDenied( &pSearch->m_pEndpoint.sin_addr ) )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	if ( pSearch->IsIPv6Endpoint() ?
		! Network.QueryKeys->Check( pSearch->m_pEndpointIPv6.sin6_addr, pSearch->m_nKey )
		: ! Network.QueryKeys->Check( pSearch->m_pEndpoint.sin_addr.S_un.S_addr, pSearch->m_nKey ) )
	{
		uint32_t nKey = pSearch->IsIPv6Endpoint() ? 
			Network.QueryKeys->Create( pSearch->m_pEndpointIPv6.sin6_addr )
			: Network.QueryKeys->Create( pSearch->m_pEndpoint.sin_addr.S_un.S_addr );

		std::wstring strNode = WideFromAscii( inet_ntoa( pSearch->m_pEndpoint.sin_addr ) );
		wprintf( L"Issuing correction for node %s's query key for %s\n", HostToString( pHost ).c_str(), strNode.c_str() );

		CG2Packet* pAnswer = CG2Packet::New( G2_PACKET_QUERY_KEY_ANS, TRUE );
		pAnswer->WritePacket( G2_PACKET_QUERY_KEY, 4 );
		pAnswer->WriteLongBE( nKey );

		if ( pHost->sa_family == AF_INET )
		{
			SOCKADDR_IN* pHostIPv4 = (SOCKADDR_IN*) pHost;
			if ( pSearch->IsIPv6Endpoint() || pHostIPv4->sin_addr.s_addr != pSearch->m_pEndpoint.sin_addr.s_addr )
			{
				pAnswer->WritePacket( G2_PACKET_SEND_ADDRESS, 4 );
				pAnswer->WriteLongLE( pHostIPv4->sin_addr.S_un.S_addr );
			}
		}
		else if ( pHost->sa_family == AF_INET6 )
		{
			SOCKADDR_IN6* pHostIPv6 = (SOCKADDR_IN6*) pHost;
			if ( !pSearch->IsIPv6Endpoint() || !IN6_ADDR_EQUAL( &pHostIPv6->sin6_addr, &pSearch->m_pEndpointIPv6.sin6_addr ) )
			{
				pAnswer->WritePacket( G2_PACKET_SEND_ADDRESS, sizeof( IN6_ADDR ) + 4 );
				pAnswer->WriteLongLE( 0 );
				pAnswer->Write( &pHostIPv6->sin6_addr, sizeof( IN6_ADDR ) );
			}
		}

		if ( pSearch->IsIPv6Endpoint() )
			Datagrams.Send( &pSearch->m_pEndpointIPv6, pAnswer, TRUE );
		else
			Datagrams.Send( &pSearch->m_pEndpoint, pAnswer, TRUE );

		return TRUE;
	}

	if ( ! Network.QueryRoute->Add( pSearch->m_oGUID, pSearch->IsIPv6Endpoint() ? (SOCKADDR*) &pSearch->m_pEndpointIPv6: (SOCKADDR*) &pSearch->m_pEndpoint ) )
	{
		// Ack without hub list
		if ( pSearch->IsIPv6Endpoint() )
			Datagrams.Send( &pSearch->m_pEndpointIPv6, Neighbours.CreateQueryWeb( pSearch->m_oGUID, false ) );
		else
			Datagrams.Send( &pSearch->m_pEndpoint, Neighbours.CreateQueryWeb( pSearch->m_oGUID, false ) );

		Statistics.Current.Gnutella2.Dropped++;
		return TRUE;
	}

	if ( ! Neighbours.CheckQuery( pSearch ) )
	{
		// Ack without hub list with retry time
		if( pSearch->IsIPv6Endpoint() )
			Datagrams.Send( &pSearch->m_pEndpointIPv6, Neighbours.CreateQueryWeb( pSearch->m_oGUID, false, NULL, false ) );
		else	
			Datagrams.Send( &pSearch->m_pEndpoint, Neighbours.CreateQueryWeb( pSearch->m_oGUID, false, NULL, false ) );

		wprintf( L"Received a packet from %s for %s which excess query limits, ignoring.\n", (  HostToString( pHost ) + L" [UDP]"  ).c_str(), WideFromAscii( inet_ntoa( pSearch->m_pEndpoint.sin_addr  ) ).c_str() );
		Statistics.Current.Gnutella2.Dropped++;
		return TRUE;
	}

	Neighbours.RouteQuery( pSearch, this, NULL, TRUE );

	Network.OnQuerySearch( new CLocalSearch( pSearch, PROTOCOL_G2 ) );

	// Ack with hub list
	if( pSearch->IsIPv6Endpoint() )
		Datagrams.Send( &pSearch->m_pEndpointIPv6, Neighbours.CreateQueryWeb( pSearch->m_oGUID, true ) );
	else
		Datagrams.Send( &pSearch->m_pEndpoint, Neighbours.CreateQueryWeb( pSearch->m_oGUID, true ) );

	Statistics.Current.Gnutella2.QueriesProcessed++;

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams QUERY ACK packet handler

BOOL CG2Packet::OnQueryAck(const SOCKADDR_IN* pHost)
{
	{
		CQuickLock oLock( HostCache.Gnutella2.m_pSection );

		CHostCacheHostPtr pCache = HostCache.Gnutella2.Add( &pHost->sin_addr, htons( pHost->sin_port ) );
		if ( pCache ) pCache->m_tAck = pCache->m_nFailures = 0;
	}

	Hashes::Guid oGUID;

	if ( SearchManager.OnQueryAck( this, (SOCKADDR*) pHost, oGUID ) )
	{
		CNeighbour* pNeighbour = NULL;
		SOCKADDR_IN pEndpoint;

		if ( Network.QueryRoute->Lookup( oGUID, &pNeighbour, &pEndpoint ) )
		{
			// TODO: Add a "FR" from tag

			if ( pNeighbour != NULL && pNeighbour->m_nNodeType == ntLeaf )
			{
				pNeighbour->Send( this, FALSE, FALSE );
			}
			else
			{
				// Don't route it on via UDP
			}
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams HIT packet handler

BOOL CG2Packet::OnCommonHit(const SOCKADDR_IN* pHost)
{
	int32_t nHops = 0;
	CQueryHit* pHits = CQueryHit::FromG2Packet( this, &nHops );

	if ( pHits == NULL )
	{
		wprintf( L"Received a malformatted query hit packet from %s, ignoring.\n", HostToString( pHost ).c_str() );
		DEBUG_ONLY( Debug( L"Malformed Hit" ) );
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	// The sender IP of this hit should match the Node Address contained in the packet
	// If it doesn't we'll drop it.
	if ( pHits->m_pAddress.S_un.S_addr != pHost->sin_addr.S_un.S_addr )
	{
		if ( !HostCache.Gnutella2.Find( &pHost->sin_addr  ) )
		{
			wprintf( L"Received a malformatted query hit packet from %s, ignoring.\n", HostToString( pHost ).c_str() );
			wprintf( L"%s != %s\n", WideFromAscii( inet_ntoa( pHits->m_pAddress  ) ).c_str(), WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str() );

			DEBUG_ONLY( Debug( L"Hit sender IP does not match \"Node Address\"" ) );


			Statistics.Current.Gnutella2.Dropped++;
			pHits->Delete();
			return TRUE;
		}
	}

	if ( Security.IsDenied( &pHits->m_pAddress ) )
	{
		Statistics.Current.Gnutella2.Dropped++;
		pHits->Delete();
		return TRUE;
	}

	if ( ! pHits->m_bBogus )
	{
		Network.NodeRoute->Add( pHits->m_oClientID,(SOCKADDR*) pHost );

		// Don't route exceeded hits
		if ( nHops <= (int32_t)Settings.Gnutella1.MaximumTTL &&
			SearchManager.OnQueryHits( pHits ) )
		{
			Network.RouteHits( pHits, this );
		}
	}

	Network.OnQueryHits( pHits );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams QUERY KEY REQUEST packet handler

BOOL CG2Packet::OnQueryKeyRequest(const SOCKADDR_IN* pHost)
{
	if ( ! Neighbours.IsG2Hub() )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	uint32_t nRequestedAddress = pHost->sin_addr.S_un.S_addr;
	uint16_t nRequestedPort = ntohs( pHost->sin_port );
	uint32_t nSendingAddress = pHost->sin_addr.S_un.S_addr;

	if ( m_bCompound )
	{
		G2_PACKET nType;
		uint32_t nLength;

		while ( ReadPacket( nType, nLength ) )
		{
			uint32_t nOffset = m_nPosition + nLength;

			if ( nType == G2_PACKET_REQUEST_ADDRESS && nLength >= 6 )
			{
				nRequestedAddress	= ReadLongLE();
				nRequestedPort		= ReadShortBE();
			}
			else if ( nType == G2_PACKET_SEND_ADDRESS && nLength >= 4 )
			{
				nSendingAddress		= ReadLongLE();
			}

			m_nPosition = nOffset;
		}
	}

	if ( Network.IsFirewalledAddress( (IN_ADDR*)&nRequestedAddress, TRUE ) ||
		! nRequestedPort )
		return TRUE;

	uint32_t nKey = Network.QueryKeys->Create( nRequestedAddress );

	CG2Packet* pAnswer = CG2Packet::New( G2_PACKET_QUERY_KEY_ANS, TRUE );

	pAnswer->WritePacket( G2_PACKET_QUERY_KEY, 4 );
	pAnswer->WriteLongBE( nKey );

	if ( nRequestedAddress != nSendingAddress )
	{
		pAnswer->WritePacket( G2_PACKET_SEND_ADDRESS, 4 );
		pAnswer->WriteLongLE( nSendingAddress );
	}

	Datagrams.Send( (IN_ADDR*)&nRequestedAddress, nRequestedPort, pAnswer, TRUE );

	wprintf( L"Node %s asked for a query key (0x%08x) for node %s:%i\n", WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(), nKey, WideFromAscii( inet_ntoa( *(IN_ADDR*)&nRequestedAddress ) ).c_str(), nRequestedPort );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams QUERY KEY ANSWER packet handler

BOOL CG2Packet::OnQueryKeyAnswer(const SOCKADDR_IN* pHost)
{
	if ( ! m_bCompound )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	uint32_t nKey = 0;
	IN_ADDR nAddress = {};
	IN6_ADDR nAddressIPv6 = {};

	G2_PACKET nType;
	uint32_t nLength;

	while ( ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = m_nPosition + nLength;

		if ( nType == G2_PACKET_QUERY_KEY && nLength >= 4 )
		{
			nKey = ReadLongBE();
		}
		else if ( nType == G2_PACKET_SEND_ADDRESS )
		{
			if ( nLength == 4 )
				nAddress.s_addr = ReadLongLE();
			else if ( nLength == 16 )
				Read( &nAddressIPv6, sizeof( IN6_ADDR ) );
			else if ( nLength == 20 )
			{
				nAddress.s_addr = ReadLongLE();
				Read( &nAddressIPv6, sizeof( IN6_ADDR ) );
			}
		}

		m_nPosition = nOffset;
	}

	wprintf( L"Got a query key for %s:%lu: 0x%x\n", WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str(), htons( pHost->sin_port ), nKey );

	{
		CQuickLock oLock( HostCache.Gnutella2.m_pSection );

		CHostCacheHostPtr pCache = HostCache.Gnutella2.Add(
			&pHost->sin_addr, htons( pHost->sin_port ) );
		if ( pCache != NULL ) pCache->SetKey( nKey );
	}

	if ( nAddress.s_addr != 0 && ! Network.IsSelfIP( nAddress ) )
	{
		if ( CNeighbour* pNeighbour = Neighbours.Get( nAddress ) )
		{
			uint8_t* pOut = WriteGetPointer( 11, 0 );

			if ( pOut == NULL )
			{
				return TRUE;
			}

			*pOut++ = 0x50;
			*pOut++ = 6;
			*pOut++ = 'Q';
			*pOut++ = 'N';
			*pOut++ = 'A';
			*pOut++ = pHost->sin_addr.S_un.S_un_b.s_b1;
			*pOut++ = pHost->sin_addr.S_un.S_un_b.s_b2;
			*pOut++ = pHost->sin_addr.S_un.S_un_b.s_b3;
			*pOut++ = pHost->sin_addr.S_un.S_un_b.s_b4;

			if ( m_bBigEndian )
			{
				*pOut++ = (uint8_t)( pHost->sin_port & 0xFF );
				*pOut++ = (uint8_t)( pHost->sin_port >> 8 );
			}
			else
			{
				*pOut++ = (uint8_t)( pHost->sin_port >> 8 );
				*pOut++ = (uint8_t)( pHost->sin_port & 0xFF );
			}

			pNeighbour->Send( this, FALSE, FALSE );
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams PUSH packet handler

BOOL CG2Packet::OnPush(const SOCKADDR* pHost)
{
	uint32_t nLength = GetRemaining();

	if ( ! SkipCompound( nLength, 6 ) )
	{
		wprintf( L"[G2] Invalid PUSH packet received from %s\n", HostToString( pHost ).c_str() );
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	BOOL bConnected = FALSE;

	if ( nLength == 6 || nLength == 6 + 18 )
	{
		uint32_t nAddress	= ReadLongLE();
		uint16_t nPort		= ReadShortBE();

		if ( !nPort || Network.IsReserved( (IN_ADDR*) &nAddress ) ||
			 Security.IsDenied( (IN_ADDR*)&nAddress ) ||
			 Network.IsFirewalledAddress( (IN_ADDR*)&nAddress ) )
		{
			Statistics.Current.Gnutella2.Dropped++;
			return TRUE;
		}

		bConnected = Handshakes.PushTo( (IN_ADDR*)&nAddress, nPort );
	}
	
	if ( nLength == 18 || nLength == 6 + 18 )
	{
		IN6_ADDR nAddress	= IN6ADDR_ANY_INIT;
		Read( &nAddress, sizeof( IN6_ADDR ) );
		uint16_t nPort		= ReadShortBE();

		if ( !nPort || Network.IsReserved( &nAddress ) || 
			 Security.IsDenied( &nAddress ) ||
			 Network.IsFirewalledAddress( &nAddress ) )
		{
			Statistics.Current.Gnutella2.Dropped++;
			return TRUE;
		}

		if ( !bConnected )
			Handshakes.PushTo( &nAddress, nPort );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagrams CRAWL packet handler

BOOL CG2Packet::OnCrawlRequest(const SOCKADDR_IN* pHost)
{
	if ( ! m_bCompound )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	BOOL bWantLeaves	= FALSE;
	BOOL bWantNames		= FALSE;
	BOOL bWantGPS		= FALSE;
	BOOL bWantREXT		= FALSE;
	BOOL bIsHub			= ( ! Neighbours.IsG2Leaf() ) && ( Neighbours.IsG2Hub() || Neighbours.IsG2HubCapable() );

	G2_PACKET nType;
	uint32_t nLength;

	while ( ReadPacket( nType, nLength ) )
	{
		uint32_t nNext = m_nPosition + nLength;

		if ( nType == G2_PACKET_CRAWL_RLEAF )
		{
			bWantLeaves = TRUE;
		}
		else if ( nType == G2_PACKET_CRAWL_RNAME )
		{
			bWantNames = TRUE;
		}
		else if ( nType == G2_PACKET_CRAWL_RGPS )
		{
			bWantGPS = TRUE;
		}
		else if ( nType == G2_PACKET_CRAWL_REXT )
		{
			bWantREXT = TRUE;
		}

		m_nPosition = nNext;
	}

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_CRAWL_ANS, TRUE );

	std::wstring strNick;
	uint32_t nGPS = 0;
	std::wstring vendorCode;
	std::wstring currentVersion;

	if ( bWantNames ) strNick = MyProfile.GetNick().substr( 0,  255  ); //trim if over 255 characters

	if ( bWantGPS ) nGPS = MyProfile.GetPackedGPS();

	if ( bWantREXT )
	{
		vendorCode = WideFromAscii( VENDOR_CODE );
		currentVersion = Settings.SmartAgent();
	}

	pPacket->WritePacket(
		G2_PACKET_SELF,
		16 + ( strNick.length() ? pPacket->GetStringLen( strNick.c_str() ) + 6 : 0 ) +
			( nGPS ? 5 + 4 : 0 ) + (vendorCode.length() ? pPacket->GetStringLen( vendorCode.c_str() ) + 3 : 0 ) +
		(currentVersion.length() ? pPacket->GetStringLen( currentVersion.c_str() ) + 4 : 0 ) +
		(bIsHub ? 5 : 6),
		TRUE );

	pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 6 );
	pPacket->WriteLongLE( Network.m_pHost.sin_addr.S_un.S_addr );
	pPacket->WriteShortBE( htons( Network.m_pHost.sin_port ) );

	pPacket->WritePacket( G2_PACKET_HUB_STATUS, 2 );
	pPacket->WriteShortBE( uint16_t( Neighbours.GetCount( PROTOCOL_G2, -1, ntLeaf ) ) );

	if ( strNick.length() )
	{
		pPacket->WritePacket( G2_PACKET_NAME, pPacket->GetStringLen( strNick.c_str() ) );
		pPacket->WriteString( strNick.c_str(), FALSE );
	}
	if ( vendorCode.length() )
	{
		pPacket->WritePacket( G2_PACKET_VENDOR, pPacket->GetStringLen( vendorCode.c_str() ) );
		pPacket->WriteString( vendorCode.c_str(), FALSE );
	}
	if ( currentVersion.length() )
	{
		pPacket->WritePacket( G2_PACKET_VERSION, pPacket->GetStringLen( currentVersion.c_str() ) );
		pPacket->WriteString( currentVersion.c_str(), FALSE );
	}

	if ( bIsHub )
	{
		pPacket->WritePacket( G2_PACKET_HUB, 0 );
	}
	else
	{
		pPacket->WritePacket( G2_PACKET_LEAF, 0 );
	}

	if ( nGPS )
	{
		pPacket->WritePacket( G2_PACKET_GPS, 4 );
		pPacket->WriteLongBE( nGPS );
	}

	for ( POSITION pos = Neighbours.GetIterator() ; pos ; )
	{
		CNeighbour* pNeighbour = Neighbours.GetNext( pos );
		if ( pNeighbour->m_nState < nrsConnected ) continue;

		int32_t nExtraLen = 0;
		strNick.clear();
		nGPS = 0;

		if ( pNeighbour->m_nProtocol == PROTOCOL_G2 )
		{
			if ( CGProfile* pProfile = ((CG2Neighbour*)pNeighbour)->m_pProfile )
			{
				if ( bWantNames ) strNick = pProfile->GetNick().substr( 0,  255  ); //Trim if over 255 characters

				if ( bWantGPS ) nGPS = pProfile->GetPackedGPS();

				if ( strNick.length() ) nExtraLen += 6 + pPacket->GetStringLen( strNick.c_str() );
				if ( nGPS ) nExtraLen += 9;
			}
		}

		if ( pNeighbour->m_nProtocol == PROTOCOL_G2 &&
			 pNeighbour->m_nNodeType != ntLeaf )
		{
			pPacket->WritePacket( G2_PACKET_NEIGHBOUR_HUB, 16 + nExtraLen, TRUE );

			pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 6 );
			pPacket->WriteLongLE( pNeighbour->m_pHost.sin_addr.S_un.S_addr );
			pPacket->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );

			pPacket->WritePacket( G2_PACKET_HUB_STATUS, 2 );
			pPacket->WriteShortBE( (uint16_t)((CG2Neighbour*)pNeighbour)->m_nLeafCount );
		}
		else if ( pNeighbour->m_nNodeType == ntLeaf && bWantLeaves )
		{
			pPacket->WritePacket( G2_PACKET_NEIGHBOUR_LEAF, 10 + nExtraLen, TRUE );

			pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 6 );
			pPacket->WriteLongLE( pNeighbour->m_pHost.sin_addr.S_un.S_addr );
			pPacket->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );
		}
		else
		{
			nExtraLen = 0;
		}

		if ( nExtraLen > 0 )
		{
			if ( strNick.length() )
			{
				pPacket->WritePacket( G2_PACKET_NAME, pPacket->GetStringLen( strNick.c_str() ) );
				pPacket->WriteString( strNick.c_str(), FALSE );
			}

			if ( nGPS )
			{
				pPacket->WritePacket( G2_PACKET_GPS, 4 );
				pPacket->WriteLongBE( nGPS );
			}
		}
	}

	Datagrams.Send( pHost, pPacket );

	return TRUE;
}

BOOL CG2Packet::OnCrawlAnswer(const SOCKADDR_IN* pHost)
{
	CrawlSession.OnCrawl( pHost, this );
	return TRUE;
}

BOOL CG2Packet::OnDiscovery(const SOCKADDR_IN* pHost)
{
	if ( CG2Packet* pKHL = CG2Neighbour::CreateKHLPacket() )
	{
		// Add myself
		if ( ! Neighbours.IsG2Leaf() &&
			 ( Neighbours.IsG2Hub() ||
			   Neighbours.IsG2HubCapable( HostCache.Gnutella2.IsEmpty() ) ) &&
			   Network.IsListening() )
		{
			pKHL->WritePacket( G2_PACKET_CACHED_HUB, 18, TRUE );		// 4
			pKHL->WritePacket( G2_PACKET_VENDOR, 4 );					// 3
			pKHL->WriteString( VENDOR_CODE, FALSE );					// 4
			pKHL->WriteByte( 0 );										// 1
			pKHL->WriteLongLE( Network.m_pHost.sin_addr.S_un.S_addr );	// 4
			pKHL->WriteShortBE( htons( Network.m_pHost.sin_port ) );	// 2
			pKHL->WriteLongBE( static_cast< uint32_t >( time( NULL ) ) );	// 4
		}

		pKHL->WritePacket( G2_PACKET_YOURIP, 4 );
		pKHL->WriteLongLE( pHost->sin_addr.S_un.S_addr );				// 4

		Datagrams.Send( pHost, pKHL, TRUE, 0, FALSE );
	}

	return TRUE;
}

BOOL CG2Packet::OnKHL(const SOCKADDR_IN* pHost)
{
	return CG2Neighbour::ParseKHLPacket( this, (SOCKADDR*) pHost );
}

// KHLA - KHL(Known Hub List) Answer, go over G2 UDP packet more like Gnutella2 version of UDPHC
// Better put cache as security to prevent attack, such as flooding cache with invalid host addresses.
BOOL CG2Packet::OnKHLA(const SOCKADDR_IN* pHost)
{
	if ( ! m_bCompound )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE; // if it is not Compound packet, it is basically malformed packet
	}

	CDiscoveryService * pService = DiscoveryServices.GetByAddress(
		&(pHost->sin_addr) , ntohs(pHost->sin_port), CDiscoveryService::dsGnutella2UDPKHL );

	if (	pService == NULL &&
		(	Network.IsFirewalledAddress( &pHost->sin_addr, TRUE ) ||
			Network.IsReserved( &pHost->sin_addr ) ||
			Security.IsDenied( &pHost->sin_addr ) )
		)
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	G2_PACKET nType, nInner;
	uint32_t nLength, nInnerLength;
	LONG tAdjust = 0;
	BOOL bCompound;
	int32_t nCount = 0;

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	while ( ReadPacket( nType, nLength, &bCompound ) )
	{
		uint32_t nNext = m_nPosition + nLength;

		if ( nType == G2_PACKET_NEIGHBOUR_HUB ||
			nType == G2_PACKET_CACHED_HUB )
		{
			uint32_t nAddress = 0, tSeen = tNow;
			uint16_t nPort = 0;
			IN6_ADDR nAddressIPv6 = {};
			uint16_t nPortIPv6 = 0;
			std::wstring strVendor;

			if ( bCompound || G2_PACKET_NEIGHBOUR_HUB == nType )
			{
				while ( m_nPosition < nNext && ReadPacket( nInner, nInnerLength ) )
				{
					uint32_t nNextX = m_nPosition + nInnerLength;

					if ( nInner == G2_PACKET_NODE_ADDRESS )
					{
						if ( nInnerLength == 6 || nInnerLength == 24 )
						{
							nAddress = ReadLongLE();
							nPort = ReadShortBE();
						}
						if ( nInnerLength == 18 || nInnerLength == 24 )
						{
							Read( &nAddressIPv6, sizeof( nAddressIPv6 ) );
							nPortIPv6	= ReadShortBE();
						}
					}
					else if ( nInner == G2_PACKET_VENDOR && nInnerLength >= 4 )
					{
						strVendor = ReadString( 4 );
					}
					else if ( nInner == G2_PACKET_TIMESTAMP && nInnerLength >= 4 )
					{
						tSeen = ReadLongBE() + tAdjust;
					}

					m_nPosition = nNextX;
				}

				nLength = nNext - m_nPosition;
			}

			if ( nLength == 6 || nLength == 10 || nLength == 28 || nLength == 32 )
			{
				nAddress = ReadLongLE();
				nPort = ReadShortBE();
				if ( nLength == 10 || nLength == 28 )
					tSeen = ReadLongBE() + tAdjust;
			}

			if ( nLength == 18 || nLength == 22 || nLength == 28 || nLength == 32 )
			{
				Read( &nAddressIPv6, sizeof( nAddressIPv6 ) );
				nPortIPv6	= ReadShortBE();
				if ( nLength == 22 || nLength == 32 )
					tSeen = ReadLongBE() + tAdjust;
			}

			CHostCacheHostPtr pCached = HostCache.Gnutella2.Add(
				(IN_ADDR*)&nAddress, nPort, &pHost->sin_addr, tSeen, strVendor.c_str() );

			if ( pCached != NULL )
			{
				nCount++;
			}

		}
		else if ( nType == G2_PACKET_TIMESTAMP && nLength >= 4 )
		{
			tAdjust = (LONG)tNow - (LONG)ReadLongBE();
		}
		else if ( nType == G2_PACKET_YOURIP && nLength >= 4 )
		{
			IN_ADDR pMyAddress;
			pMyAddress.s_addr = ReadLongLE();
			Network.AcquireLocalAddress( pMyAddress, 0, &pHost->sin_addr );
		}

		m_nPosition = nNext;
	}

	if ( pService != NULL )
	{
		pService->OnSuccess();
		pService->m_nHosts = nCount;
	}

	return TRUE;
}

// KHLR - KHL(Known Hub List) request, go over UDP packet more like UDPHC for G1.
BOOL CG2Packet::OnKHLR(const SOCKADDR_IN* pHost)
{
	if ( Security.IsDenied( &pHost->sin_addr ) ||
		Network.IsFirewalledAddress( &pHost->sin_addr, TRUE ) ||
		Network.IsReserved( &pHost->sin_addr ) )
	{
		Statistics.Current.Gnutella2.Dropped++;
		return FALSE;
	}

	CG2Packet* pKHLA = CG2Packet::New( G2_PACKET_KHL_ANS, TRUE );

	//	DWORD nBase = m_nPosition;

	for ( POSITION pos = Neighbours.GetIterator() ; pos ; )
	{
		CG2Neighbour* pNeighbour = (CG2Neighbour*)Neighbours.GetNext( pos );

		if (pNeighbour->m_nProtocol == PROTOCOL_G2 &&
			pNeighbour->m_nState == nrsConnected &&
			pNeighbour->m_nNodeType != ntLeaf &&
			! Network.IsSelfIP( pNeighbour->m_pHost.sin_addr ) )
		{
			if ( pNeighbour->m_pVendor && pNeighbour->m_pVendor->m_sCode.length() == 4 )
			{
				pKHLA->WritePacket( G2_PACKET_NEIGHBOUR_HUB, 16 + 6, TRUE );// 4
				pKHLA->WritePacket( G2_PACKET_HUB_STATUS, 4 );				// 4
				pKHLA->WriteShortBE( (uint16_t)pNeighbour->m_nLeafCount );		// 2
				pKHLA->WriteShortBE( (uint16_t)pNeighbour->m_nLeafLimit );		// 2
				pKHLA->WritePacket( G2_PACKET_VENDOR, 4 );					// 3
				pKHLA->WriteString( pNeighbour->m_pVendor->m_sCode.c_str() );		// 5
			}
			else
			{
				pKHLA->WritePacket( G2_PACKET_NEIGHBOUR_HUB, 9 + 6, TRUE );	// 4
				pKHLA->WritePacket( G2_PACKET_HUB_STATUS, 4 );				// 4
				pKHLA->WriteShortBE( (uint16_t)pNeighbour->m_nLeafCount );		// 2
				pKHLA->WriteShortBE( (uint16_t)pNeighbour->m_nLeafLimit );		// 2
				pKHLA->WriteByte( 0 );										// 1
			}

			pKHLA->WriteLongLE( pNeighbour->m_pHost.sin_addr.S_un.S_addr );	// 4
			pKHLA->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );	// 2
		}
	}

	int32_t nCount = Settings.Gnutella2.KHLHubCount;
	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	pKHLA->WritePacket( G2_PACKET_TIMESTAMP, 4 );
	pKHLA->WriteLongBE( tNow );

	{
		CQuickLock oLock( HostCache.Gnutella2.m_pSection );

		for ( CHostCacheIterator i = HostCache.Gnutella2.Begin() ;
			i != HostCache.Gnutella2.End() && nCount > 0; ++i )
		{
			CHostCacheHostPtr pCachedHost = (*i);

			if ( pCachedHost->CanQuote( tNow ) &&
				Neighbours.Get( pCachedHost->m_pAddress ) == NULL &&
				! Network.IsSelfIP( pCachedHost->m_pAddress ) &&
				Network.IsValidAddressFor( &pHost->sin_addr , &pCachedHost->m_pAddress ) )
			{

				BOOL bCompound = ( pCachedHost->m_pVendor && pCachedHost->m_pVendor->m_sCode.length() > 0 );
				CG2Packet* pCHPacket = CG2Packet::New( G2_PACKET_CACHED_HUB, bCompound );

				if ( bCompound )
				{
					pCHPacket->WritePacket( G2_PACKET_VENDOR, pCachedHost->m_pVendor->m_sCode.length() );
					pCHPacket->WriteString( pCachedHost->m_pVendor->m_sCode.c_str() );
				}

				pCHPacket->WriteLongLE( pCachedHost->m_pAddress.S_un.S_addr );					// 4
				pCHPacket->WriteShortBE( pCachedHost->m_nPort );								// 2
				pCHPacket->WriteLongBE( pCachedHost->Seen() );									// 4
				pKHLA->WritePacket( pCHPacket );
				pCHPacket->Release();


				nCount--;
			}
		}
	}

	pKHLA->WritePacket( G2_PACKET_YOURIP, 4 );
	pKHLA->WriteLongLE( pHost->sin_addr.S_un.S_addr );	// 4

	Datagrams.Send( pHost, pKHLA );

	return TRUE;
}
