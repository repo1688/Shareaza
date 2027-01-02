#include "StdAfx.h"
#include "shareaza.h"
#include "QueryKeys.h"

//////////////////////////////////////////////////////////////////////
// CQueryKeys construction

CQueryKeys::CQueryKeys()
:	m_nBits		( 0 )
,	m_pTable	( nullptr )
,	m_nTable	( 0 )
,	m_pMap		( nullptr )
{
}

void CQueryKeys::Alloc()
{
	m_nBits		= 12;
	m_nTable	= 1u << m_nBits;
	m_pTable	= new uint32_t[ m_nTable ];
	m_pMap		= new uint32_t[ m_nBits * 2 ];

	uint32_t* pMap = m_pMap;

	for ( uint32_t nCount = m_nBits ; nCount ; nCount-- )
	{
		*pMap++ = 1 << GetRandomNum( 0, 31 );
		*pMap++ = 1 << GetRandomNum( 0, 31 );
	}

	uint8_t* pFill = (uint8_t*)m_pTable;

	for ( uint32_t nCount = m_nTable ; nCount ; nCount-- )
	{
		*pFill++ = GetRandomNum( uint8_t(0), std::numeric_limits< uint8_t >::max() );
		*pFill++ = GetRandomNum( uint8_t(0), std::numeric_limits< uint8_t >::max() );
		*pFill++ = GetRandomNum( uint8_t(0), std::numeric_limits< uint8_t >::max() );
		*pFill++ = GetRandomNum( uint8_t(0), std::numeric_limits< uint8_t >::max() );
	}

	// TODO: Add check for invalid (for Shareaza) zero keys
}

CQueryKeys::~CQueryKeys()
{
	delete [] m_pMap;
	delete [] m_pTable;
}

//////////////////////////////////////////////////////////////////////
// CQueryKeys create or lookup

uint32_t CQueryKeys::Create(uint32_t nAddress)
{
	if ( ! m_pTable )
		Alloc();

	const uint32_t* pMap = m_pMap;
	uint32_t nHash = 0;

	for ( uint32_t nCount = m_nBits, nBit = 1 ; nCount ; nCount--, nBit <<= 1 )
	{
		bool bOne = ( nAddress & (*pMap++) ) != 0;
		bool bTwo = ( nAddress & (*pMap++) ) != 0;
		if ( bOne ^ bTwo ) nHash |= nBit;
	}

	return m_pTable[ nHash & ( m_nTable - 1 ) ];
}

uint32_t CQueryKeys::Create(in6_addr nAddress)
{
	uint32_t* n = (uint32_t*) &nAddress;
	return Create( n[0] ^ n[1] ^ n[2] ^ n[3] );
}

//////////////////////////////////////////////////////////////////////
// CQueryKeys check

bool CQueryKeys::Check(uint32_t nAddress, uint32_t nKey)
{
	return nKey == Create( nAddress );
}

bool CQueryKeys::Check(in6_addr nAddress, uint32_t nKey)
{
	return nKey == Create( nAddress );
}
