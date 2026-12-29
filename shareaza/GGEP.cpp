#include "StdAfx.h"
#include "Shareaza.h"
#include "Buffer.h"
#include "Settings.h"
#include "GGEP.h"
#include "G1Packet.h"
#include "ZLibWarp.h"



//////////////////////////////////////////////////////////////////////
// CGGEPBlock construction

CGGEPBlock::CGGEPBlock() :
	m_pFirst	( NULL ),
	m_pLast		( NULL ),
	m_pInput	( NULL ),
	m_nInput	( 0 ),
	m_nItemCount( 0 )
{
}

CGGEPBlock::~CGGEPBlock()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock clear

void CGGEPBlock::Clear()
{
	while ( m_pFirst )
	{
		CGGEPItem* pNext = m_pFirst->m_pNext;
		m_nItemCount--;
		delete m_pFirst;
		m_pFirst = pNext;
	}

	m_pLast = NULL;
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock add

CGGEPItem* CGGEPBlock::Add(const wchar_t* pszID)
{
	if ( ! pszID || ! *pszID ) return NULL;

	CGGEPItem* pItem = new CGGEPItem( pszID );

	if ( pItem == NULL )
		return NULL;

	if ( ! m_pFirst ) m_pFirst = pItem;
	if ( m_pLast ) m_pLast->m_pNext = pItem;
	m_pLast = pItem;
	m_nItemCount++;
	return pItem;
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock find

CGGEPItem* CGGEPBlock::Find(const wchar_t* pszID, uint32_t nMinLength) const
{
	if ( ! pszID || ! *pszID ) return NULL;

	for ( CGGEPItem* pItem = m_pFirst ; pItem ; pItem = pItem->m_pNext )
	{
		if ( wcscmp( pItem->m_sID.c_str(), pszID ) == 0 && pItem->m_nLength >= nMinLength )
			return pItem;
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock read helpers

BOOL CGGEPBlock::ReadFromPacket(CPacket* pPacket)
{
	m_pInput = pPacket->GetCurrent();
	m_nInput = pPacket->GetRemaining();

	BOOL bSuccess = ReadInternal();

	pPacket->Seek( m_nInput, CPacket::seekEnd );

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock read internal

BOOL CGGEPBlock::ReadInternal()
{
	// Skip packet data up to GGEP Magic byte
	while ( m_nInput && ReadByte() != GGEP_MAGIC );
	if ( ! m_nInput )
		// Error: GGEP Magic byte was not found
		return FALSE;

	while ( m_nInput >= 3 )
	{
		uint8_t nFlags = ReadByte();
		if ( ! ( nFlags & GGEP_HDR_IDLEN ) || ( nFlags & GGEP_HDR_RESERVE ) )
			// Error: Invalid format of GGEP header
			return FALSE;

		CGGEPItem* pItem = ReadItem( nFlags );
		if ( ! pItem )
			return FALSE;

		if ( ! m_pFirst ) m_pFirst = pItem;
		if ( m_pLast ) m_pLast->m_pNext = pItem;
		m_pLast = pItem;
		m_nItemCount++;

		if ( nFlags & GGEP_HDR_LAST )
			// OK. It was last item
			return TRUE;
	}

	// Error: Too short packet
	return FALSE;
}

uint8_t CGGEPBlock::ReadByte()
{
	assert( m_nInput );
	m_nInput--;
	return *m_pInput ++;
}

CGGEPItem* CGGEPBlock::ReadItem(uint8_t nFlags)
{
	uint8_t nIDLen = ( nFlags & GGEP_HDR_IDLEN );
	if ( m_nInput < nIDLen )
		// Error: Too short packet
		return NULL;

	// Get GGEP ID
	wchar_t szID[ 16 ];
	for ( uint8_t i = 0 ; i < nIDLen && m_nInput ; i++ )
	{
		szID[ i ] = (wchar_t)ReadByte();
		if ( szID[ i ] == 0 )
			// Error: Embedded zero byte
			return NULL;
	}
	szID[ nIDLen ] = 0;

	CGGEPItem* pItem = new CGGEPItem( szID );
	if ( ! pItem )
		// Error: Out of memory
		return NULL;

	// Decode GGEP data length
	for ( uint8_t i = 0 ; ; i++ )
	{
		if ( ! m_nInput )
			// Error: Too short packet
			{ delete pItem; return NULL; }

		uint8_t nDataLen = ReadByte();
		if ( nDataLen == 0 )
			// Error: Embedded zero byte
			{ delete pItem; return NULL; }

		pItem->m_nLength = ( pItem->m_nLength << 6 ) | ( nDataLen & GGEP_LEN_MASK );

		if ( nDataLen & GGEP_LEN_LAST )
		{
			if ( nDataLen & GGEP_LEN_MORE )
				// Error: Invalid format
				{ delete pItem; return NULL; }
			// Last length byte
			break;
		}
		if ( ! ( nDataLen & GGEP_LEN_MORE ) )
			// Error: Invalid format
			{ delete pItem; return NULL; }
		if ( i == 2 )
			// Error: Too many data length bytes
			{ delete pItem; return NULL; }
	}

	if ( pItem->m_nLength == 0 )
		// OK. Its zero length item
		{ CGGEPItem* pResult = pItem; pItem = NULL; return pResult; }

	if ( m_nInput < pItem->m_nLength )
		// Error: Too short packet
		{ delete pItem; return NULL; }

	pItem->m_pBuffer = new uint8_t[ pItem->m_nLength + 1 ];
	if ( pItem->m_pBuffer == NULL )
		// Error: Out of memory
		{ delete pItem; return NULL; }

	CopyMemory( pItem->m_pBuffer, m_pInput, pItem->m_nLength );
	pItem->m_pBuffer[ pItem->m_nLength ] = 0;
	m_pInput += pItem->m_nLength;
	m_nInput -= pItem->m_nLength;

	if ( ( nFlags & GGEP_HDR_COBS ) && ! pItem->Decode() )
	{
		delete [] pItem->m_pBuffer;
		pItem->m_pBuffer = NULL;
		// Error: COBS decode error
		{ delete pItem; return NULL; }
	}

	if ( ( nFlags & GGEP_HDR_DEFLATE ) && ! pItem->Inflate() )
	{
		delete [] pItem->m_pBuffer;
		pItem->m_pBuffer = NULL;
		// Error: Decompress error
		{ delete pItem; return NULL; }
	}

	{ CGGEPItem* pResult = pItem; pItem = NULL; return pResult; }
}

//////////////////////////////////////////////////////////////////////
// CGGEPBlock write helpers

void CGGEPBlock::Write(CPacket* pPacket)
{
	if ( ! m_pFirst ) return;

	pPacket->WriteByte( GGEP_MAGIC );

	for ( CGGEPItem* pItem = m_pFirst ; pItem ; pItem = pItem->m_pNext )
	{
		pItem->WriteTo( pPacket );
	}

	Clear();
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem construction

CGGEPItem::CGGEPItem(const wchar_t* pszID) :
	m_pNext		( NULL ),
	m_sID		( pszID ? pszID : L"" ),
	m_pBuffer	( NULL ),
	m_nLength	( 0 ),
	m_nPosition	( 0 )
{
}

CGGEPItem::~CGGEPItem()
{
	delete [] m_pBuffer;
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem reading and writing

void CGGEPItem::Read(LPVOID pData, int32_t nLength)
{
	if ( m_nPosition + (uint32_t)nLength > m_nLength )
		nLength = m_nLength;
	CopyMemory( pData, m_pBuffer + m_nPosition, nLength );
	m_nPosition += nLength;
}

uint8_t CGGEPItem::ReadByte()
{
	uint8_t nByte;
	Read( &nByte, 1 );
	return nByte;
}

void CGGEPItem::Write(LPCVOID pData, int32_t nLength)
{
	uint8_t* pNew = new uint8_t[ m_nLength + (uint32_t)nLength ];

	if ( pNew == NULL )
		return;

	if ( m_pBuffer )
	{
		CopyMemory( pNew, m_pBuffer, m_nLength );
		delete [] m_pBuffer;
	}

	m_pBuffer = pNew;
	CopyMemory( m_pBuffer + m_nLength, pData, nLength );
	m_nLength += nLength;
}

void CGGEPItem::WriteByte(uint8_t nValue)
{
	Write( &nValue, 1 );
}

void CGGEPItem::WriteShort(uint16_t nValue)
{
	Write( &nValue, 2 );
}

void CGGEPItem::WriteLong(uint32_t nValue)
{
	Write( &nValue, 4 );
}

void CGGEPItem::WriteInt64(QWORD nValue)
{
	Write( &nValue, 8 );
}

void CGGEPItem::WriteUTF8(const std::wstring& strText)
{
	CBuffer pBuffer;
	pBuffer.Print( strText, CP_UTF8 );
	Write( pBuffer.m_pBuffer, pBuffer.m_nLength );
}

void CGGEPItem::WriteVary(QWORD nValue)
{
	int32_t nLength;
	if      ( nValue & 0xff00000000000000ULL )
		nLength = 8;
	else if ( nValue & 0x00ff000000000000ULL )
		nLength = 7;
	else if ( nValue & 0x0000ff0000000000ULL )
		nLength = 6;
	else if ( nValue & 0x000000ff00000000ULL )
		nLength = 5;
	else if ( nValue & 0x00000000ff000000ULL )
		nLength = 4;
	else if ( nValue & 0x0000000000ff0000ULL )
		nLength = 3;
	else if ( nValue & 0x000000000000ff00ULL )
		nLength = 2;
	else
		nLength = 1;
	Write( &nValue, nLength );
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem string conversion

std::wstring CGGEPItem::ToString() const
{
	std::wstring strValue;

	wchar_t* pszOut = ( strValue.resize( std::max( size_t( m_nLength ), strValue.size() ) ), &strValue[0] );
	const char* pszIn  = (const char*)m_pBuffer;

	for ( uint32_t nChar = 0 ; nChar < m_nLength ; nChar++ )
		*pszOut++ = (wchar_t)*pszIn++;

	strValue.resize( m_nLength );
	return strValue;
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem write to packet

void CGGEPItem::WriteTo(CPacket* pPacket)
{
	assert( ! ( m_sID.empty() || m_sID.length() > 15 ) );
	if ( m_sID.empty() || m_sID.length() > 15 )
		return;

	// Create GGEP Extension Header
	uint8_t nFlags = (uint8_t)m_sID.length();

	if ( Deflate() )
		nFlags |= GGEP_HDR_DEFLATE;

	if ( Encode() )
		nFlags |= GGEP_HDR_COBS;

	if ( m_pNext == NULL )
		nFlags |= GGEP_HDR_LAST; // last extension in the block

	// Flags -- 1 byte 
	pPacket->WriteByte( nFlags );

	// ID -- 1-15 byte
	for ( uint8_t i = 0 ; i < m_sID.length() ; i++ )
		pPacket->WriteByte( (uint8_t)m_sID[  i  ] );

	// Length of the raw extension data -- 1-3 bytes
	if ( m_nLength & 0x3F000 )
		pPacket->WriteByte( (uint8_t)( ( ( m_nLength >> 12 ) & GGEP_LEN_MASK ) | GGEP_LEN_MORE ) );

	if ( m_nLength & 0xFC0 )
		pPacket->WriteByte( (uint8_t)( ( ( m_nLength >> 6 ) & GGEP_LEN_MASK ) | GGEP_LEN_MORE ) );

	// shut off everything except the last 6 bits
	pPacket->WriteByte( (uint8_t)( ( m_nLength & GGEP_LEN_MASK ) | GGEP_LEN_LAST ) );

	if ( m_pBuffer && m_nLength )
		pPacket->Write( m_pBuffer, m_nLength );
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem COBS encoding

BOOL CGGEPItem::Encode()
{
	if ( ! m_pBuffer || ! m_nLength )
		return FALSE;

	uint32_t nLength = m_nLength;
	for ( uint8_t* pIn = m_pBuffer; nLength > 0 ; nLength--, pIn++ )
	{
		if ( *pIn == 0 )
			break;
	}
	if ( ! nLength )
		// No need
		return FALSE;

	uint8_t* pOutput = new uint8_t[ m_nLength * 2 ];
	uint8_t* pOut = pOutput;
	uint8_t* pRange = NULL;
	uint32_t nRange = 0;
	nLength = m_nLength;
	for ( uint8_t* pIn = m_pBuffer ; nLength > 0 ; nLength--, pIn++ )
	{
		if ( *pIn == 0 )
		{
			if ( pRange )
			{
				assert( nRange > 0 && nRange < 254 );
				*pOut++ = (uint8_t)( nRange + 1 );
				CopyMemory( pOut, pRange, nRange );
				pOut += nRange;
				pRange = NULL;
				nRange = 0;
			}
			else
			{
				*pOut++ = 1;
			}
		}
		else if ( pRange )
		{
			if ( ++nRange == 254 )
			{
				*pOut++ = 255;
				CopyMemory( pOut, pRange, 254 );
				pOut += 254;
				pRange = NULL;
				nRange = 0;
			}
		}
		else
		{
			pRange = pIn;
			nRange = 1;
		}
	}

	if ( pRange )
	{
		assert( nRange > 0 && nRange < 254 );
		*pOut++ = (uint8_t)( nRange + 1 );
		CopyMemory( pOut, pRange, nRange );
		pOut += nRange;
		pRange = NULL;
		nRange = 0;
	}

	delete [] m_pBuffer;
	m_nLength = static_cast< uint32_t >( pOut - pOutput );
	m_pBuffer = pOutput;
	pOutput = NULL;	// Ownership transferred to m_pBuffer

	return TRUE;
}

BOOL CGGEPItem::Decode()
{
	assert( m_nLength );

	// Calculate decoded data size
	const uint8_t* pIn = m_pBuffer;
	uint32_t nDecodedLength = 0;
	for ( uint32_t nLength = m_nLength ; nLength ; )
	{
		uint8_t nCode = *pIn++;
		if ( nCode == 0 )
			// Invalid code
			return FALSE;
		nLength--;

		uint8_t nLen = nCode - 1;
		if ( nLength < nLen )
			// Too short packet
			return FALSE;

		pIn += nLen;
		nDecodedLength += nLen;
		nLength -= nLen;

		if ( nCode != 0xff )
			nDecodedLength++; // + zero byte
	}

	uint8_t* pOutput = new uint8_t[ nDecodedLength ];

	// Decode
	pIn = m_pBuffer;
	uint8_t* pOut = pOutput;
	for ( uint32_t nLength = m_nLength ; nLength ; )
	{
		uint8_t nCode = *pIn++;
		nLength--;

		uint8_t nLen = nCode - 1;

		nLength -= nLen;
		while ( nLen-- )
			*pOut++ = *pIn++;

		if ( nCode != 0xff )
			*pOut++ = 0;
	}

	delete [] m_pBuffer;
	m_pBuffer = pOutput;
	pOutput = NULL;	// Ownership transferred to m_pBuffer
	m_nLength = nDecodedLength;

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CGGEPItem compression

BOOL CGGEPItem::Deflate()
{
	if ( ! m_pBuffer || m_nLength < 45 )
		return FALSE;

	uint32_t nCompressed = 0;
	uint8_t* pCompressed = CZLib::Compress( m_pBuffer, m_nLength, &nCompressed );

	if ( ! pCompressed )
		return FALSE;

	if ( nCompressed >= m_nLength )
	{
		delete [] pCompressed;
		return FALSE;
	}

	delete [] m_pBuffer;
	m_pBuffer = pCompressed;
	m_nLength = nCompressed;

	return TRUE;
}

BOOL CGGEPItem::Inflate()
{
	assert( m_pBuffer );
	assert( m_nLength );

	uint32_t nCompressed = 0;
	uint8_t* pCompressed = CZLib::Decompress( m_pBuffer, m_nLength, &nCompressed );

	if ( ! pCompressed )
		return FALSE;

	delete [] m_pBuffer;
	m_pBuffer = pCompressed;
	m_nLength = nCompressed;

	return TRUE;
}
