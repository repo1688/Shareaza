#include "StdAfx.h"
#include "ED2K.h"

//////////////////////////////////////////////////////////////////////
// CED2K construction

CED2K::CED2K() :
	m_pRoot			{}
,	m_pList			( nullptr )
,	m_nList			( 0 )
,	m_pSegment		( RazaMd4Digest() )
,	m_nCurHash		( 0 )
,	m_nCurByte		( 0 )
,	m_bNullBlock	( false )
{
}

CED2K::~CED2K()
{
	delete [] m_pList;
}

//////////////////////////////////////////////////////////////////////
// CED2K clear

void CED2K::Clear()
{
	m_pRoot.fill( 0 );
	delete [] m_pList;
	m_pList = nullptr;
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
		std::memcpy( pBuf, m_pRoot.data(), sizeof( Ed2kDigest ) );
		pBuf += sizeof( Ed2kDigest );
		if ( m_nList > 1 )
			std::memcpy( pBuf, m_pList, sizeof( Ed2kDigest ) * m_nList );
	}
}

void CED2K::Load(const uint8_t* pBuf)
{
	if ( m_nList )
	{
		std::memcpy( m_pRoot.data(), pBuf, sizeof( Ed2kDigest ) );
		pBuf += sizeof( Ed2kDigest );
		m_pList = new (std::nothrow) Ed2kDigest[ m_nList ];
		if ( m_pList )
		{
			if ( m_nList > 1 )
				std::memcpy( m_pList, pBuf, sizeof( Ed2kDigest ) * m_nList );
			else if ( m_nList == 1 )
				m_pList[ 0 ] = m_pRoot;
		}
	}
}

uint32_t CED2K::GetSerialSize() const
{
	uint32_t nSize = 0;
	if ( m_nList > 0 ) nSize += sizeof( Ed2kDigest );
	if ( m_nList > 1 ) nSize += sizeof( Ed2kDigest ) * m_nList;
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
	m_pList = new (std::nothrow) Ed2kDigest[ m_nList ];
}

//////////////////////////////////////////////////////////////////////
// CED2K file hashing - add data

void CED2K::AddToFile(const void* pInput, uint32_t nLength)
{
	if ( nLength == 0 ) return;

	const uint8_t* pBytes = (const uint8_t*)pInput;

	while ( nLength > 0 )
	{
		uint32_t nInThisHash = ( ED2K_PART_SIZE - m_nCurByte );
		uint32_t nToProcess = std::min( nInThisHash, nLength );

		m_pSegment.Add( pBytes, nToProcess );

		m_nCurByte += nToProcess;
		nLength -= nToProcess;
		pBytes += nToProcess;

		if ( m_nCurByte >= ED2K_PART_SIZE )
		{
			m_pSegment.Finish( reinterpret_cast< uint8_t* >( &m_pList[ m_nCurHash ][ 0 ] ) );
			m_nCurHash++;
			m_nCurByte = 0;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CED2K file hashing - finish

bool CED2K::FinishFile()
{
	if ( ! m_bNullBlock && m_nCurHash < m_nList )
	{
		m_pSegment.Finish( reinterpret_cast< uint8_t* >( &m_pList[ m_nCurHash++ ][ 0 ] ) );
	}

	if ( m_bNullBlock && m_nCurHash <= m_nList )
	{
		m_pSegment.Finish( reinterpret_cast< uint8_t* >( &m_pList[ m_nCurHash ][ 0 ] ) );
	}

	if ( m_nList == 1 )
	{
		m_pRoot = m_pList[ 0 ];
	}
	else if ( m_nList == 0 )
	{
		m_pSegment.Finish( reinterpret_cast< uint8_t* >( &m_pRoot[ 0 ] ) );
	}
	else
	{
		RazaDigestBytes( m_pList, sizeof( Ed2kDigest ) * m_nList,
			RazaMd4Digest(), reinterpret_cast< uint8_t* >( &m_pRoot[ 0 ] ) );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CED2K block testing - begin

void CED2K::BeginBlockTest()
{
	m_pSegment.Reset();
	m_nCurByte = 0;
}

void CED2K::AddToTest(const void* pInput, uint32_t nLength)
{
	if ( nLength == 0 ) return;
	m_pSegment.Add( pInput, nLength );
	m_nCurByte += nLength;
}

bool CED2K::FinishBlockTest(uint32_t nBlock)
{
	if ( nBlock >= m_nList ) return false;

	Ed2kDigest pMD4;
	m_pSegment.Finish( reinterpret_cast< uint8_t* >( &pMD4[ 0 ] ) );

	return pMD4 == m_pList[ nBlock ];
}

//////////////////////////////////////////////////////////////////////
// CED2K encode to bytes

bool CED2K::ToBytes(uint8_t** ppOutput, uint32_t* pnOutput) const
{
	if ( m_nList == 0 )
		return false;

	*pnOutput = sizeof( Ed2kDigest ) * m_nList;
	*ppOutput = (uint8_t*)std::malloc( *pnOutput );
	if ( ! *ppOutput )
		return false;

	std::memcpy( *ppOutput, m_pList, *pnOutput );
	return true;
}

const void * CED2K::GetRawPtr() const
{
	return (const void *)m_pList;
}

void CED2K::GetRoot(uint8_t* pHash) const
{
	std::memcpy( pHash, m_pRoot.data(), sizeof( Ed2kDigest ) );
}

void CED2K::FromRoot(const uint8_t* pHash)
{
	Clear();
	m_nList = 1;
	m_pList = new (std::nothrow) Ed2kDigest[ m_nList ];
	if ( m_pList )
	{
		std::memcpy( m_pRoot.data(), pHash, sizeof( Ed2kDigest ) );
		m_pList[ 0 ] = m_pRoot;
	}
}

//////////////////////////////////////////////////////////////////////
// CED2K decode from bytes

bool CED2K::FromBytes(uint8_t* pOutput, uint32_t nOutput, uint64_t nSize)
{
	Clear();

	if ( pOutput == nullptr || nOutput == 0 || ( nOutput % sizeof( Ed2kDigest ) ) != 0 ) return false;

	if ( nSize > 0 )
	{
		if ( nSize % ED2K_PART_SIZE == 0 && nSize )
			m_bNullBlock = true;

		uint64_t nValidBlocks = ( nSize + ED2K_PART_SIZE - 1 ) / ED2K_PART_SIZE;
		if ( m_bNullBlock )
			nValidBlocks++;

		if ( nOutput / sizeof( Ed2kDigest ) != nValidBlocks )
			return false;
	}

	m_nList = nOutput / sizeof( Ed2kDigest );
	m_pList = new (std::nothrow) Ed2kDigest[ m_nList ];
	if ( ! m_pList )
		return false;

	std::memcpy( m_pList, pOutput, nOutput );

	if ( m_nList == 1 )
	{
		m_pRoot = m_pList[ 0 ];
	}
	else
	{
		RazaDigestBytes( m_pList, sizeof( Ed2kDigest ) * m_nList,
			RazaMd4Digest(), reinterpret_cast< uint8_t* >( &m_pRoot[ 0 ] ) );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CED2K integrity checking

bool CED2K::CheckIntegrity() const
{
	if ( m_nList == 1 )
	{
		return m_pRoot == m_pList[ 0 ];
	}
	else
	{
		Ed2kDigest pRoot;
		RazaDigestBytes( m_pList, sizeof( Ed2kDigest ) * m_nList,
			RazaMd4Digest(), reinterpret_cast< uint8_t* >( &pRoot[ 0 ] ) );
		return m_pRoot == pRoot;
	}
}

bool CED2K::IsAvailable() const
{
	return m_pList != nullptr;
}

bool CED2K::IsZeroBlock(uint32_t nBlock) const
{
	// Hash: D7DEF262A127CD79096A108E7A9FC138      Size: 9728000
	static const uint32_t ZeroHash[ 4 ] = { 0x62F2DED7, 0x79CD27A1, 0x8E106A09, 0x38C19F7A };
	return std::memcmp( &ZeroHash, m_pList[ nBlock ].data(), sizeof( ZeroHash ) ) == 0;
}

uint32_t CED2K::GetBlockCount() const
{
	return m_nList;
}
