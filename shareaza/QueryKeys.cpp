#include "StdAfx.h"
#include "shareaza.h"
#include "QueryKeys.h"


//////////////////////////////////////////////////////////////////////
// CQueryKeys construction

CQueryKeys::CQueryKeys()
:	m_nBits		( 0 )
,	m_pTable	( NULL )
,	m_nTable	( 0 )
,	m_pMap		( NULL )
{
}

void CQueryKeys::Alloc()
{
	m_nBits		= 12;
	m_nTable	= 1u << m_nBits;
	m_pTable	= new DWORD[ m_nTable ];
	m_pMap		= new DWORD[ m_nBits * 2 ];

	DWORD* pMap = m_pMap;

	for ( DWORD nCount = m_nBits ; nCount ; nCount-- )
	{
		*pMap++ = 1 << GetRandomNum( 0, 31 );
		*pMap++ = 1 << GetRandomNum( 0, 31 );
	}

	BYTE* pFill = (BYTE*)m_pTable;

	for ( DWORD nCount = m_nTable ; nCount ; nCount-- )
	{
		*pFill++ = GetRandomNum( 0ui8, _UI8_MAX );
		*pFill++ = GetRandomNum( 0ui8, _UI8_MAX );
		*pFill++ = GetRandomNum( 0ui8, _UI8_MAX );
		*pFill++ = GetRandomNum( 0ui8, _UI8_MAX );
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

DWORD CQueryKeys::Create(DWORD nAddress)
{
	if ( ! m_pTable )
		Alloc();

	const DWORD* pMap = m_pMap;
	DWORD nHash = 0;

	for ( DWORD nCount = m_nBits, nBit = 1 ; nCount ; nCount--, nBit <<= 1 )
	{
		BOOL bOne = ( nAddress & (*pMap++) ) != 0;
		BOOL bTwo = ( nAddress & (*pMap++) ) != 0;
		if ( bOne ^ bTwo ) nHash |= nBit;
	}

	return m_pTable[ nHash & ( m_nTable - 1 ) ];
}

DWORD CQueryKeys::Create(IN6_ADDR nAddress)
{
	DWORD* n = (DWORD*) &nAddress;
	return Create( n[0] ^ n[1] ^ n[2] ^ n[3] );
}


//////////////////////////////////////////////////////////////////////
// CQueryKeys check

BOOL CQueryKeys::Check(DWORD nAddress, DWORD nKey)
{
	return nKey == Create( nAddress );
}

BOOL CQueryKeys::Check(IN6_ADDR nAddress, DWORD nKey)
{
	return nKey == Create( nAddress );
}