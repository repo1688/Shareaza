#include "StdAfx.h"
#include "BENode.h"
#include "Buffer.h"

static bool Decode(uint32_t nCodePage, const char* szFrom, std::wstring& strTo)
{
	( void )nCodePage;
	strTo = RazaUtf8ToUtf16( szFrom, -1, true );
	return ! strTo.empty();
}

uint32_t CBENode::m_nDefaultCP = RazaEncodingAnsi;

//////////////////////////////////////////////////////////////////////
// CBENode construction/destruction

CBENode::CBENode()
{
	m_nType		= beNull;
	m_pValue	= nullptr;
	m_nValue	= 0;
	m_nPosition	= 0;
	m_nSize		= 0;
}

CBENode::~CBENode()
{
	if ( m_pValue != nullptr ) Clear();
}

//////////////////////////////////////////////////////////////////////
// CBENode clear

void CBENode::Clear()
{
	if ( m_pValue != nullptr )
	{
		if ( m_nType == beString )
		{
			delete [] (char*)m_pValue;
		}
		else if ( m_nType == beList )
		{
			CBENode** pNode = (CBENode**)m_pValue;
			for ( ; m_nValue-- ; pNode++ ) delete *pNode;
			delete [] (CBENode**)m_pValue;
		}
		else if ( m_nType == beDict )
		{
			CBENode** pNode = (CBENode**)m_pValue;
			for ( ; m_nValue-- ; pNode++ )
			{
				delete *pNode++;
				delete [] (uint8_t*)*pNode;
			}
			delete [] (CBENode**)m_pValue;
		}
	}

	m_nType		= beNull;
	m_pValue	= nullptr;
	m_nValue	= 0;
}

//////////////////////////////////////////////////////////////////////
// CBENode add a child node

CBENode* CBENode::Add(LPCBYTE pKey, size_t nKey)
{
	switch ( m_nType )
	{
	case beNull:
		m_nType		= ( pKey != nullptr && nKey > 0 ) ? beDict : beList;
		m_pValue	= nullptr;
		m_nValue	= 0;
		break;
	case beList:
		assert( pKey == nullptr && nKey == 0 );
		break;
	case beDict:
		assert( pKey != nullptr );
		break;
	default:
		assert( false );
		break;
	}

	CBENode* pNew = new CBENode;
	if ( ! pNew )
		// Out of memory
		return nullptr;

	CBENode* pNew_ = pNew;

	size_t nValue = static_cast< size_t >( m_nValue );

	if ( m_nType == beList )
	{
		// Overflow check
		assert( nValue + 1 <= std::numeric_limits< size_t >::max() );
		CBENode** pList = new CBENode*[ nValue + 1 ];
		if ( ! pList )
		{
			delete pNew;
			return nullptr;
		}

		if ( m_pValue )
		{
			// Overflow check
			assert( nValue * sizeof( CBENode* ) <= std::numeric_limits< size_t >::max() );
			memcpy( pList, m_pValue, nValue * sizeof( CBENode* ) );

			delete [] (CBENode**)m_pValue;
		}

		pList[ nValue ] = pNew;
		pNew = nullptr;

		m_pValue = pList;
		++m_nValue;
	}
	else
	{
		// Overflow check
		assert( nValue * 2 + 2 <= std::numeric_limits< size_t >::max() );
		CBENode** pList = new CBENode*[ nValue * 2 + 2 ];
		if ( ! pList )
		{
			delete pNew;
			return nullptr;
		}

		if ( m_pValue )
		{
			// Overflow check
			assert( 2 * nValue * sizeof( CBENode* ) <= std::numeric_limits< size_t >::max() );
			memcpy( pList, m_pValue, 2 * nValue * sizeof( CBENode* ) );

			delete [] (CBENode**)m_pValue;
		}

		uint8_t* pxKey = new uint8_t[ nKey + 1 ];
		if ( ! pxKey )
		{
			delete [] pList;
			delete pNew;
			return nullptr;
		}

		memcpy( pxKey, pKey, nKey );
		pxKey[ nKey ] = 0;

		pList[ nValue * 2 ]		= pNew;
		pNew = nullptr;
		pList[ nValue * 2 + 1 ]	= (CBENode*)pxKey;

		m_pValue = pList;
		++m_nValue;
	}

	return pNew_;
}

//////////////////////////////////////////////////////////////////////
// CBENode find a child node

CBENode* CBENode::GetNode(const char* pszKey) const
{
	if ( m_nType != beDict ) return nullptr;

	CBENode** pNode = (CBENode**)m_pValue;

	for ( uint32_t nNode = (uint32_t)m_nValue ; nNode ; nNode--, pNode += 2 )
	{
		if ( strcmp( pszKey, (const char*)pNode[1] ) == 0 ) return *pNode;
	}

	return nullptr;
}

CBENode* CBENode::GetNode(const uint8_t* pKey, int32_t nKey) const
{
	if ( m_nType != beDict ) return nullptr;

	CBENode** pNode = (CBENode**)m_pValue;

	for ( uint32_t nNode = (uint32_t)m_nValue ; nNode ; nNode--, pNode += 2 )
	{
		if ( memcmp( pKey, (uint8_t*)pNode[1], nKey ) == 0 ) return *pNode;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CBENode Extract a string from a node under this one. (Checks both normal and .utf-8)

std::wstring CBENode::GetStringFromSubNode(const char* pszKey, uint32_t nEncoding) const
{
	std::wstring strValue;

	// Open the supplied node + .utf-8
	const CBENode* pSubNodeUTF8 = GetNode( ( std::string( pszKey ) + ".utf-8" ).c_str() );
	if ( pSubNodeUTF8 && pSubNodeUTF8->m_nType == CBENode::beString )
	{
		strValue = pSubNodeUTF8->GetString();
	}
	else
	{
		// Open the supplied sub-node
		const CBENode* pSubNode = GetNode( pszKey );
		if ( pSubNode && pSubNode->m_nType == CBENode::beString )
		{
			strValue = pSubNode->GetString();
			if ( strValue.empty() )
			{
				strValue = pSubNode->DecodeString( nEncoding );
			}
		}
	}

	return strValue;
}

// CBENode Extract a string from a list/dictionary

std::wstring CBENode::GetStringFromSubNode(int32_t nItem, uint32_t nEncoding) const
{
	std::wstring strValue;

	// Check we are a list / dictionary type
	if ( m_nType == beList || m_nType == beDict )
	{
		// Open the supplied list/dictionary item
		const CBENode* pSubNode = GetNode( nItem );
		if ( pSubNode && pSubNode->m_nType == CBENode::beString )
		{
			strValue = pSubNode->GetString();
			if ( strValue.empty() )
			{
				strValue = pSubNode->DecodeString( nEncoding );
			}
		}
	}

	return strValue;
}

//////////////////////////////////////////////////////////////////////
// CBENode SHA1 computation

std::array< uint8_t, 20 > CBENode::GetSHA1() const
{
	assert( this != nullptr );

	CBuffer pBuffer;
	Encode( &pBuffer );

	std::array< uint8_t, 20 > aHash;
	RazaDigestBytes( pBuffer.m_pBuffer, pBuffer.m_nLength, RazaSha1Digest(), aHash.data() );
	return aHash;
}

//////////////////////////////////////////////////////////////////////
// CBENode encoding

void CBENode::Encode(CBuffer* pBuffer) const
{
	char szBuffer[64];

	if ( m_nType == beString )
	{
		pBuffer->Print( szBuffer, std::snprintf( szBuffer, std::size( szBuffer ), "%" PRId64 ":", m_nValue ) );
		pBuffer->Add( m_pValue, (uint32_t)m_nValue );
	}
	else if ( m_nType == beInt )
	{
		pBuffer->Print( szBuffer, std::snprintf( szBuffer, std::size( szBuffer ), "i%" PRId64 "e", m_nValue ) );
	}
	else if ( m_nType == beList )
	{
		CBENode** pNode = (CBENode**)m_pValue;

		pBuffer->Print( "l" );

		for ( uint32_t nItem = 0 ; nItem < (uint32_t)m_nValue ; nItem++, pNode++ )
		{
			(*pNode)->Encode( pBuffer );
		}

		pBuffer->Print( "e" );
	}
	else if ( m_nType == beDict )
	{
		CBENode** pNode = (CBENode**)m_pValue;

		pBuffer->Print( "d" );

		for ( uint32_t nItem = 0 ; nItem < (uint32_t)m_nValue ; nItem++, pNode += 2 )
		{
			const char* pszKey = (const char*)pNode[1];
			size_t nKeyLength = strlen( pszKey );
			pBuffer->Print( szBuffer, std::snprintf( szBuffer, std::size( szBuffer ), "%lu:", (unsigned long)nKeyLength ) );
			pBuffer->Print( pszKey, nKeyLength );
			(*pNode)->Encode( pBuffer );
		}

		pBuffer->Print( "e" );
	}
	else
	{
		assert( false );
	}
}

const std::wstring CBENode::Encode() const
{
	std::wstring sOutput;
	switch ( m_nType )
	{
	case beNull:
		sOutput += L"(null)";
		break;

	case beString:
		{
			sOutput += L'\"';
			uint32_t nLen = (uint32_t)std::min< int64_t >( m_nValue, 100 );
			for ( uint32_t n = 0; n < nLen; n++ )
				sOutput += ( ( ( (char*)m_pValue )[ n ] < ' ' ) ? '.' : ( (char*)m_pValue )[ n ] );
			sOutput += L'\"';
			sOutput += std::format( L"[{}]", m_nValue );
		}
		break;

	case beInt:
		sOutput += std::to_wstring( m_nValue );
		break;

	case beList:
		sOutput += L"{";
		{
			CBENode** pNode = (CBENode**)m_pValue;
			for (uint32_t n = 0 ; n < (uint32_t)m_nValue ; n++, pNode++ )
			{
				if ( n )
					sOutput += L", ";
				sOutput += (*pNode)->Encode();
			}
		}
		sOutput += L"}";
		break;

	case beDict:
		sOutput += L"{";
		{
			CBENode** pNode = (CBENode**)m_pValue;
			for (uint32_t n = 0 ; n < (uint32_t)m_nValue ; n++, pNode += 2 )
			{
				if ( n )
					sOutput += L", ";
				const char* pszKey = (const char*)pNode[ 1 ];
				sOutput += std::wstring( pszKey, pszKey + strlen( pszKey ) );
				sOutput += L'=';
				sOutput += (*pNode)->Encode();
			}
		}
		sOutput += L"}";
		break;
	}
	return sOutput;
}

inline void AdvanceInput(LPCBYTE& pInput, uint32_t& nInput, uint32_t nStep)
{
	pInput += nStep;
	nInput -= nStep;
}

//////////////////////////////////////////////////////////////////////
// CBENode decoding

CBENode* CBENode::Decode(const CBuffer* pBuffer, uint32_t *pnReaden)
{
	return Decode( pBuffer->m_pBuffer, pBuffer->m_nLength, pnReaden );
}

CBENode* CBENode::Decode(LPCBYTE pBuffer, uint32_t nLength, uint32_t *pnReaden)
{
	if ( pnReaden )
		*pnReaden = 0;

	CBENode* pNode = nullptr;
	try
	{
		pNode = new CBENode();
		if ( ! pNode )
			// Out of memory
			return nullptr;

		LPCBYTE pInput	= pBuffer;
		uint32_t nInput	= nLength;

		if ( nInput > 1 && pInput[0] == '\r' && pInput[1] == '\n' )
		{
			// IIS based trackers may insert unneeded EOL at the beginning
			// of the torrent files or scrape responses, due to IIS bug.
			// We will skip it.
			AdvanceInput( pInput, nInput, 2 );
		}

		pNode->Decode( pInput, nInput, nInput );

		if ( pnReaden )
			*pnReaden = nLength - nInput;

		return pNode;
	}
	catch ( const CRazaException& )
	{
		delete pNode;
		return nullptr;
	}
}

void CBENode::Decode(LPCBYTE& pInput, uint32_t& nInput, uint32_t nSize)
{
	assert( m_nType == beNull );

	if ( nInput < 1 )
		RazaThrowUserException();

	m_nPosition = nSize - nInput;

	if ( *pInput == 'i' )
	{
		AdvanceInput( pInput, nInput, 1 );

		uint32_t nSeek = 1;
		for ( ; nSeek < 40 ; nSeek++ )
		{
			if ( nSeek >= nInput )
				RazaThrowUserException();
			if ( pInput[nSeek] == 'e' )
				break;
		}

		if ( nSeek >= 40 ) RazaThrowUserException();

		if ( ! atoin( (const char*)pInput, nSeek, m_nValue ) )
			RazaThrowUserException();

		AdvanceInput( pInput, nInput, nSeek + 1 );
		m_nType = beInt;
	}
	else if ( *pInput == 'l' )
	{
		m_nType = beList;
		AdvanceInput( pInput, nInput, 1 );

		for (;;)
		{
			if ( nInput < 1 )
				RazaThrowUserException();
			if ( *pInput == 'e' )
				break;
			Add()->Decode( pInput, nInput, nSize );
		}

		AdvanceInput( pInput, nInput, 1 );
	}
	else if ( *pInput == 'd' )
	{
		m_nType = beDict;
		AdvanceInput( pInput, nInput, 1 );

		for (;;)
		{
			if ( nInput < 1 )
				RazaThrowUserException();
			if ( *pInput == 'e' )
				break;

			int32_t nLen = DecodeLen( pInput, nInput );
			LPCBYTE pKey = pInput;
			AdvanceInput( pInput, nInput, nLen );
			Add( pKey, nLen )->Decode( pInput, nInput, nSize );
		}

		AdvanceInput( pInput, nInput, 1 );
	}
	else if ( *pInput >= '0' && *pInput <= '9' )
	{
		m_nType		= beString;
		m_nValue	= DecodeLen( pInput, nInput );
		m_pValue	= new char[ (uint32_t)m_nValue + 1 ];
		std::memcpy( m_pValue, pInput, (uint32_t)m_nValue );
		((uint8_t*)m_pValue)[ (uint32_t)m_nValue ] = 0;

		AdvanceInput( pInput, nInput, (uint32_t)m_nValue );
	}
	else
	{
		RazaThrowUserException();
	}

	m_nSize = nSize - nInput - m_nPosition;
}

int32_t CBENode::DecodeLen(LPCBYTE& pInput, uint32_t& nInput)
{
	uint32_t nSeek = 1;
	for ( ; nSeek < 32 ; nSeek++ )
	{
		if ( nSeek >= nInput )
			RazaThrowUserException();
		if ( pInput[ nSeek ] == ':' )
			break;
	}

	if ( nSeek >= 32 )
		RazaThrowUserException();
	int64_t nLen;
	if ( ! atoin( (const char*)pInput, nSeek, nLen ) || nLen < 0 )
		RazaThrowUserException();
	AdvanceInput( pInput, nInput, nSeek + 1 );

	if ( nInput < (uint32_t)nLen )
		RazaThrowUserException();

	return (int32_t)nLen;
}

std::wstring CBENode::GetString() const
{
	if ( m_nType != beString )
		return std::wstring();

	std::wstring str;
	const char* szValue = (const char*)m_pValue;

	// Decode from UTF-8
	if ( ::Decode( RazaEncodingUtf8, szValue, str ) )
		return str;

	// Use as is
	return std::wstring( szValue, szValue + strlen( szValue ) );
}

#ifdef HASHES_HPP_INCLUDED

bool CBENode::GetString(Hashes::BtGuid& oGUID) const
{
	if ( m_nType != beString ||
		 m_nValue != oGUID.byteCount )
		 return false;

	std::memcpy( &oGUID[0], m_pValue, oGUID.byteCount );
	oGUID.validate();

	return true;
}

#endif // HASHES_HPP_INCLUDED

std::wstring CBENode::DecodeString(uint32_t nCodePage) const
{
	if ( m_nType != beString )
		return std::wstring();

	std::wstring str;
	const char* szValue = (const char*)m_pValue;

	// Use the torrent code page (if present)
	if ( nCodePage != RazaEncodingAnsi )
	{
		if ( ::Decode( nCodePage, szValue, str ) )
			return str;
	}

	// Try the user-specified code page if it's set
	if ( m_nDefaultCP != RazaEncodingAnsi && m_nDefaultCP != nCodePage )
	{
		if ( ::Decode( m_nDefaultCP, szValue, str ) )
			return str;
	}

	// Try OEM
	uint32_t nOEMCodePage = RazaEncodingAnsi;
	if ( nOEMCodePage != nCodePage && nOEMCodePage != m_nDefaultCP )
	{
		if ( ::Decode( nOEMCodePage, szValue, str ) )
			return str;
	}

	// Try ACP. (Should convert anything, but badly)
	if ( ::Decode( RazaEncodingAnsi, szValue, str ) )
		return str;

	// Use as is
	return std::wstring( szValue, szValue + strlen( szValue ) );
}
