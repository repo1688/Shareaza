#include "StdAfx.h"
#include "Shareaza.h"
#include "Datagram.h"
#include "Datagrams.h"
#include "Buffer.h"
#include "G2Packet.h"

//////////////////////////////////////////////////////////////////////
// CDatagramIn construction

CDatagramIn::CDatagramIn()
{
	m_pBuffer = nullptr;
	m_pLocked = nullptr;
	m_nBuffer = 0;
}

CDatagramIn::~CDatagramIn()
{
	if ( m_pLocked ) delete [] m_pLocked;
	if ( m_pBuffer ) delete [] m_pBuffer;
}

//////////////////////////////////////////////////////////////////////
// CDatagramIn prepare to handle a datagram

void CDatagramIn::Create(const sockaddr_in* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount)
{
	std::memcpy( &m_pHost, pHost, sizeof(sockaddr_in) );

	m_bCompressed	= ( nFlags & SGP_DEFLATE ) ? true : false;
	m_nSequence		= nSequence;
	m_nCount		= nCount;
	m_nLeft			= nCount;

	m_tStarted	= uv_hrtime();

	if ( m_nBuffer < m_nCount )
	{
		if ( m_pLocked ) delete [] m_pLocked;
		if ( m_pBuffer ) delete [] m_pBuffer;

		m_nBuffer	= m_nCount;
		m_pBuffer	= new CBuffer*[ m_nBuffer ];
		m_pLocked	= new bool[ m_nBuffer ];
	}

	std::memset( m_pBuffer, 0,  sizeof(CBuffer*) * m_nBuffer );
	std::memset( m_pLocked, 0,  sizeof(bool) * m_nBuffer );
}

void CDatagramIn::Create(const sockaddr_in6* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount)
{
	std::memcpy( &m_pHostIPv6, pHost, sizeof(sockaddr_in6) );

	m_bCompressed	= ( nFlags & SGP_DEFLATE ) ? true : false;
	m_nSequence		= nSequence;
	m_nCount		= nCount;
	m_nLeft			= nCount;

	m_tStarted	= uv_hrtime();

	if ( m_nBuffer < m_nCount )
	{
		if ( m_pLocked ) delete [] m_pLocked;
		if ( m_pBuffer ) delete [] m_pBuffer;

		m_nBuffer	= m_nCount;
		m_pBuffer	= new CBuffer*[ m_nBuffer ];
		m_pLocked	= new bool[ m_nBuffer ];
	}

	std::memset( m_pBuffer, 0,  sizeof(CBuffer*) * m_nBuffer );
	std::memset( m_pLocked, 0,  sizeof(bool) * m_nBuffer );
}

//////////////////////////////////////////////////////////////////////
// CDatagramIn add a datagram part

bool CDatagramIn::Add(uint8_t nPart, const void * pData, uint32_t nLength)
{
	if ( nPart < 1 || nPart > m_nCount ) return false;
	if ( m_nLeft == 0 ) return false;

	if ( m_pLocked[ nPart - 1 ] == false )
	{
		m_pLocked[ nPart - 1 ] = true;
		m_pBuffer[ nPart - 1 ]->Add( pData, nLength );

		if ( --m_nLeft == 0 ) return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDatagramIn convert to a packet

CG2Packet* CDatagramIn::ToG2Packet()
{
	if ( m_nCount != 1 )
	{
		for ( int32_t nPart = 1 ; nPart < m_nCount ; nPart++ )
		{
			m_pBuffer[0]->AddBuffer( m_pBuffer[ nPart ] );
		}
	}

	if ( m_bCompressed && ! RazaCompression::Inflate( *m_pBuffer[0] ) ) return nullptr;

	return CG2Packet::ReadBuffer( m_pBuffer[0] );
}

