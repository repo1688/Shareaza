#include "StdAfx.h"
#include "HashLib.h"

//////////////////////////////////////////////////////////////////////
// CED2K construction

CED2K::CED2K() :
	m_pList			( NULL )
,	m_nList			( 0 )
,	m_nCurHash		( 0 )
,	m_nCurByte		( 0 )
,	m_bNullBlock	( FALSE )
{
    std::fill_n( &m_pRoot[ 0 ], 4, 0 );
}

CED2K::~CED2K()
{
	delete [] m_pList;
}

//////////////////////////////////////////////////////////////////////
// CED2K clear

void CED2K::Clear()
{
    std::fill_n( &m_pRoot[ 0 ], 4, 0 );
	delete [] m_pList;
	m_pList = NULL;
	m_nList = 0;
	m_pSegment.Reset();
	m_nCurHash = 0;
	m_nCurByte = 0;
}

void CED2K::SetSize(uint32_t nSize)
{
	Clear();

	m_nList = nSize;
}

uint32_t CED2K::GetSize() const
{
	return m_nList;
}

void CED2K::Save(uint8_t* pBuf) const
{
	if ( m_nList )
	{
		CopyMemory( pBuf, &m_pRoot[ 0 ], sizeof( CMD4::Digest ) );
		pBuf += sizeof( CMD4::Digest );
		if ( m_nList > 1 )
			CopyMemory( pBuf, m_pList, sizeof( CMD4::Digest ) * m_nList );
	}
}

void CED2K::Load(const uint8_t* pBuf)
{
	if ( m_nList )
	{
		CopyMemory( &m_pRoot[ 0 ], pBuf, sizeof( CMD4::Digest ) );
		pBuf += sizeof( CMD4::Digest );
		m_pList = new (std::nothrow) CMD4::Digest[ m_nList ];
		if ( m_pList )
		{
			if ( m_nList > 1 )
				CopyMemory( m_pList, pBuf, sizeof( CMD4::Digest ) * m_nList );
			else if ( m_nList == 1 )
				std::copy( &m_pRoot[ 0 ], &m_pRoot[ 4 ], &m_pList[ 0 ][ 0 ] );
		}
	}
}

uint32_t CED2K::GetSerialSize() const
{
	uint32_t nSize = 0;
    if ( m_nList > 0 ) nSize += sizeof( CMD4::Digest );
    if ( m_nList > 1 ) nSize += sizeof( CMD4::Digest ) * m_nList;
	return nSize;
}

//////////////////////////////////////////////////////////////////////
// CED2K file hashing - begin

void CED2K::BeginFile(uint64_t nLength)
{
	Clear();

	m_nList = nLength ? (uint32_t)( ( nLength + ED2K_PART_SIZE ) / ED2K_PART_SIZE ) : 0;
	if ( nLength % ED2K_PART_SIZE == 0 && nLength ) 
		m_bNullBlock = true;
    m_pList	= new (std::nothrow) CMD4::Digest[ m_nList ];
}

//////////////////////////////////////////////////////////////////////
// CED2K file hashing - add data

void CED2K::AddToFile(LPCVOID pInput, uint32_t nLength)
{
	if ( nLength == 0 ) return;

	const uint8_t* pBytes = (const uint8_t*)pInput;

	while ( nLength > 0 )
	{
		uint32_t nInThisHash	= ( ED2K_PART_SIZE - m_nCurByte );
		uint32_t nToProcess	= std::min( nInThisHash, nLength );

		m_pSegment.Add( pBytes, nToProcess );

		m_nCurByte += nToProcess;
		nLength -= nToProcess;
		pBytes += nToProcess;

		if ( m_nCurByte >= ED2K_PART_SIZE )
		{
			m_pSegment.Finish();
			m_pSegment.GetHash( (uint8_t*)&m_pList[ m_nCurHash ][ 0 ] );
			m_pSegment.Reset();
			m_nCurHash++;
			m_nCurByte = 0;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CED2K file hashing - finish

BOOL CED2K::FinishFile()
{
	if ( !m_bNullBlock && m_nCurHash < m_nList )
	{
		m_pSegment.Finish();
		m_pSegment.GetHash( (uint8_t*)&m_pList[ m_nCurHash++ ][ 0 ] );
	}

	if ( m_bNullBlock && m_nCurHash <= m_nList )
	{
		m_pSegment.Finish();
		m_pSegment.GetHash( (uint8_t*)&m_pList[ m_nCurHash ][ 0 ] );
	}

	if ( m_nList == 1 )
	{
        std::copy( &m_pList[ 0 ][ 0 ], &m_pList[ 0 ][ 4 ], &m_pRoot[ 0 ] );
	}
	else if ( m_nList == 0 )
	{
		m_pSegment.Finish();
		m_pSegment.GetHash( (uint8_t*)&m_pRoot[ 0 ] );
	}
	else
	{
		CMD4 pOverall;
        pOverall.Add( m_pList, sizeof( CMD4::Digest ) * m_nList );
		pOverall.Finish();
		pOverall.GetHash( (uint8_t*)&m_pRoot[ 0 ] );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CED2K block testing - begin

void CED2K::BeginBlockTest()
{
	m_pSegment.Reset();
	m_nCurByte = 0;
}

//////////////////////////////////////////////////////////////////////
// CED2K block testing - add data

void CED2K::AddToTest(LPCVOID pInput, uint32_t nLength)
{
	if ( nLength == 0 ) return;

	m_pSegment.Add( pInput, nLength );
	m_nCurByte += nLength;
}

//////////////////////////////////////////////////////////////////////
// CED2K block testing - finish

BOOL CED2K::FinishBlockTest(uint32_t nBlock)
{
	if ( nBlock >= m_nList ) return FALSE;
	
    CMD4::Digest pMD4;

	m_pSegment.Finish();
	m_pSegment.GetHash( (uint8_t*)&pMD4[ 0 ] );
	
    return std::equal( &pMD4[ 0 ], &pMD4[ 4 ], &m_pList[ nBlock ][ 0 ] );
}

//////////////////////////////////////////////////////////////////////
// CED2K encode to bytes

BOOL CED2K::ToBytes(uint8_t** ppOutput, uint32_t* pnOutput) const
{
	if ( m_nList == 0 )
		return FALSE;

    *pnOutput = sizeof( CMD4::Digest ) * m_nList;

	*ppOutput = (uint8_t*)GlobalAlloc( GPTR, *pnOutput );
	if ( ! *ppOutput )
		return FALSE;

	CopyMemory( *ppOutput, m_pList, *pnOutput );

	return TRUE;
}

LPCVOID CED2K::GetRawPtr() const
{
	return (LPCVOID)m_pList;
}

void CED2K::GetRoot(__in_bcount(16) uint8_t* pHash) const
{
	std::copy( &m_pRoot[ 0 ], &m_pRoot[ 4 ], (uint32_t*)pHash );
}

void CED2K::FromRoot(__in_bcount(16) const uint8_t* pHash)
{
	Clear();

	m_nList = 1;
	m_pList = new (std::nothrow) CMD4::Digest[ m_nList ];
	if ( m_pList )
	{
		std::copy( (uint32_t*)pHash, ( (uint32_t*)pHash ) + 4, &m_pRoot[ 0 ] );
		std::copy( (uint32_t*)pHash, ( (uint32_t*)pHash ) + 4, &m_pList[ 0 ][ 0 ] );
	}
}

//////////////////////////////////////////////////////////////////////
// CED2K decode from bytes

BOOL CED2K::FromBytes(uint8_t* pOutput, uint32_t nOutput, uint64_t nSize)
{
	Clear();
	
    if ( pOutput == NULL || nOutput == 0 || ( nOutput % sizeof( CMD4::Digest ) ) != 0 ) return FALSE;
	
	if ( nSize > 0 )
	{
        if ( nSize % ED2K_PART_SIZE == 0 && nSize ) 
			m_bNullBlock = true;

		uint64_t nValidBlocks = ( nSize + ED2K_PART_SIZE - 1 ) / ED2K_PART_SIZE;
		if ( m_bNullBlock )
			nValidBlocks++;

		if ( nOutput / sizeof( CMD4::Digest ) != nValidBlocks )
			return FALSE;
	}
	
    m_nList	= nOutput / sizeof( CMD4::Digest );
    m_pList = new (std::nothrow) CMD4::Digest[ m_nList ];
	if ( ! m_pList )
		return FALSE;
	
	CopyMemory( m_pList, pOutput, nOutput );

	if ( m_nList == 1 )
	{
		m_pRoot = *m_pList;
	}
	else
	{
		CMD4 pOverall;
        pOverall.Add( m_pList, sizeof( CMD4::Digest ) * m_nList );
		pOverall.Finish();
		pOverall.GetHash( (uint8_t*)&m_pRoot[ 0 ] );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CED2K integrity checking

BOOL CED2K::CheckIntegrity() const
{
	if ( m_nList == 1 )
	{
        return std::equal( &m_pRoot[ 0 ], &m_pRoot[ 4 ], &m_pList[ 0 ][ 0 ] );
	}
	else
	{
		CMD4 pOverall;
        CMD4::Digest pRoot;
		
        pOverall.Add( m_pList, sizeof( CMD4::Digest ) * m_nList );
		pOverall.Finish();
		pOverall.GetHash( (uint8_t*)&pRoot[ 0 ] );
		
		return std::equal( &m_pRoot[ 0 ], &m_pRoot[ 4 ], &pRoot[ 0 ] );
	}
}

BOOL CED2K::IsAvailable() const
{
	return m_pList != NULL;
}

BOOL CED2K::IsZeroBlock(uint32_t nBlock) const
{
	// Hash: D7DEF262A127CD79096A108E7A9FC138      Size: 9728000
	static const uint32_t ZeroHash[ 4 ] = { 0x62F2DED7, 0x79CD27A1, 0x8E106A09, 0x38C19F7A };
	return memcmp( &ZeroHash, m_pList[ nBlock ].data, sizeof( ZeroHash ) ) == 0;
}

uint32_t CED2K::GetBlockCount() const
{
	return m_nList;
}
