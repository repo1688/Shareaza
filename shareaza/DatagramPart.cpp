#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Datagrams.h"
#include "DatagramPart.h"
#include "G2Packet.h"
#include "Buffer.h"


//////////////////////////////////////////////////////////////////////
// CDatagramOut construction

CDatagramOut::CDatagramOut()
	: m_pNextHash	( NULL )
	, m_pPrevHash	( NULL )
	, m_pNextTime	( NULL )
	, m_pPrevTime	( NULL )
	, m_pHost		()
	, m_pHostIPv6	()
	, m_nSequence	( 0 )
	, m_pBuffer		( NULL )
	, m_pToken		( NULL )
	, m_bCompressed ( FALSE )
	, m_nPacket		( 0 )
	, m_nCount		( 0 )
	, m_nAcked		( 0 )
	, m_pLocked		( NULL )
	, m_nLocked		( 0 )
	, m_tSent		( 0 )
	, m_bAck		( FALSE )
{
}

CDatagramOut::~CDatagramOut()
{
	if ( m_pLocked ) delete [] m_pLocked;
}

//////////////////////////////////////////////////////////////////////
// CDatagramOut create

void CDatagramOut::Create(const SOCKADDR_IN* pHost, CG2Packet* pPacket, uint16_t nSequence, CBuffer* pBuffer, BOOL bAck)
{
	assert( m_pBuffer == NULL );

	m_pHost		= *pHost;
	m_nSequence	= nSequence;
	m_pBuffer	= pBuffer;

	pPacket->ToBuffer( m_pBuffer, false );

	m_bCompressed = RazaCompression::Deflate( *m_pBuffer, TRUE );

	m_nPacket	= Settings.Gnutella2.UdpMTU;
	m_nCount	= (uint8_t)( ( m_pBuffer->m_nLength + m_nPacket - 1 ) / m_nPacket );
	m_nAcked	= m_nCount;

	SGP_HEADER pHeader;

	memcpy( pHeader.szTag, SGP_TAG_2, 3 );
	pHeader.nFlags = m_bCompressed ? SGP_DEFLATE : 0;
	m_bAck = bAck;
	if ( bAck ) pHeader.nFlags |= SGP_ACKNOWLEDGE;

	pHeader.nSequence	= m_nSequence;
	pHeader.nCount		= m_nCount;

	uint32_t nOffset = 0;
	uint32_t nPacket = m_nPacket + sizeof(SGP_HEADER);

	for ( uint8_t nPart = 0 ; nPart < m_nCount && m_pBuffer ; nPart++, nOffset += nPacket )
	{
		pHeader.nPart = nPart + 1;
		m_pBuffer->Insert( nOffset, &pHeader, sizeof(pHeader) );
	}

	if ( ! m_pLocked || m_nLocked < m_nCount )
	{
		if ( m_pLocked ) delete [] m_pLocked;

		m_nLocked	= m_nCount;
		m_pLocked	= new uint32_t[ m_nLocked ];
	}

	ZeroMemory( m_pLocked, sizeof(uint32_t) * m_nCount );

	m_tSent = uv_hrtime();
}

void CDatagramOut::Create(const SOCKADDR_IN6* pHost, CG2Packet* pPacket, uint16_t nSequence, CBuffer* pBuffer, BOOL bAck)
{
	assert( m_pBuffer == NULL );

	m_pHostIPv6	= *pHost;
	m_nSequence	= nSequence;
	m_pBuffer	= pBuffer;

	pPacket->ToBuffer( m_pBuffer, false );

	m_bCompressed = RazaCompression::Deflate( *m_pBuffer, TRUE );

	m_nPacket	= Settings.Gnutella2.UdpMTU;
	m_nCount	= (uint8_t)( ( m_pBuffer->m_nLength + m_nPacket - 1 ) / m_nPacket );
	m_nAcked	= m_nCount;

	SGP_HEADER pHeader;

	memcpy( pHeader.szTag, SGP_TAG_2, 3 );
	pHeader.nFlags = m_bCompressed ? SGP_DEFLATE : 0;
	m_bAck = bAck;
	if ( bAck ) pHeader.nFlags |= SGP_ACKNOWLEDGE;

	pHeader.nSequence	= m_nSequence;
	pHeader.nCount		= m_nCount;

	uint32_t nOffset = 0;
	uint32_t nPacket = m_nPacket + sizeof(SGP_HEADER);

	for ( uint8_t nPart = 0 ; nPart < m_nCount && m_pBuffer ; nPart++, nOffset += nPacket )
	{
		pHeader.nPart = nPart + 1;
		m_pBuffer->Insert( nOffset, &pHeader, sizeof(pHeader) );
	}

	if ( ! m_pLocked || m_nLocked < m_nCount )
	{
		if ( m_pLocked ) delete [] m_pLocked;

		m_nLocked	= m_nCount;
		m_pLocked	= new uint32_t[ m_nLocked ];
	}

	ZeroMemory( m_pLocked, sizeof(uint32_t) * m_nCount );

	m_tSent = uv_hrtime();
}

//////////////////////////////////////////////////////////////////////
// CDatagramOut fragment packet selection

BOOL CDatagramOut::GetPacket(uint64_t tNow, uint8_t** ppPacket, uint32_t* pnPacket, BOOL bResend)
{
	if ( ! m_pLocked )
		return FALSE;

    int32_t nPart = 0;
	for ( ; nPart < m_nCount ; nPart++ )
	{
		if ( m_pLocked[ nPart ] < 0xFFFFFFFF )
		{
			if ( bResend )
			{
				if ( tNow - m_pLocked[ nPart ] >= (uint64_t)Settings.Gnutella2.UdpOutResend * 1000000ull )
					break;
			}
			else
			{
				if ( m_pLocked[ nPart ] == 0 )
					break;
			}
		}
	}

	if ( nPart >= m_nCount )
		return FALSE;

	m_pLocked[ nPart ] = bResend ? tNow : 0xFFFFFFFF;

	uint32_t nPacket = m_nPacket + sizeof(SGP_HEADER);

	*ppPacket = m_pBuffer->m_pBuffer + ( nPart * nPacket );
	*pnPacket = std::min( nPacket, m_pBuffer->m_nLength - ( nPart * nPacket ) );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDatagramOut fragment acknowledgement

BOOL CDatagramOut::Acknowledge(uint8_t nPart)
{
	if ( nPart > 0 && nPart <= m_nCount && m_nAcked > 0 )
	{
		if ( m_pLocked && m_pLocked[ nPart - 1 ] < 0xFFFFFFFF )
		{
			m_pLocked[ nPart - 1 ] = 0xFFFFFFFF;

			if ( --m_nAcked == 0 ) return TRUE;
		}
	}

	return FALSE;
}
