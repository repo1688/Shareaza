#include "StdAfx.h"
#include "Shareaza.h"
#include "Security.h"
#include "SecureRule.h"
#include "ShareazaFile.h"
#include "QuerySearch.h"
#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CSecureRule construction

CSecureRule::CSecureRule(bool bCreate)
{
	m_nType		= srAddress;
	m_nAction	= uint8_t( Security.m_bDenyPolicy ? srAccept : srDeny );
	m_nExpire	= srIndefinite;
	m_nToday	= 0;
	m_nEver		= 0;

	memset( &m_nIPv6, 0, sizeof( in6_addr ) );
	m_nIPv6PrefixLen = 128;
	m_nIP[0]	= m_nIP[1] = m_nIP[2] = m_nIP[3] = 0;
	m_nMask[0]	= m_nMask[1] = m_nMask[2] = m_nMask[3] = 255;
	m_pContent	= nullptr;
	m_nContentLength = 0;

	if ( bCreate ) ShareazaCreateGuid( &m_pGUID[ 0 ] );
}

CSecureRule::CSecureRule(const CSecureRule& pRule)
{
	m_pContent = nullptr;
	*this = pRule;
}

CSecureRule& CSecureRule::Assign(const CSecureRule& pRule)
{
	m_nType		= pRule.m_nType;
	m_nAction	= pRule.m_nAction;
	m_sComment	= pRule.m_sComment;
	m_pGUID		= pRule.m_pGUID;
	m_nExpire	= pRule.m_nExpire;
	m_nToday	= pRule.m_nToday;
	m_nEver		= pRule.m_nEver;
	m_nIP[0]	= pRule.m_nIP[0];
	m_nIP[1]	= pRule.m_nIP[1];
	m_nIP[2]	= pRule.m_nIP[2];
	m_nIP[3]	= pRule.m_nIP[3];
	m_nMask[0]	= pRule.m_nMask[0];
	m_nMask[1]	= pRule.m_nMask[1];
	m_nMask[2]	= pRule.m_nMask[2];
	m_nMask[3]	= pRule.m_nMask[3];
	m_nIPv6		= pRule.m_nIPv6;
	m_nIPv6PrefixLen = pRule.m_nIPv6PrefixLen;

	delete [] m_pContent;
	m_pContent	= pRule.m_nContentLength ? new wchar_t[ pRule.m_nContentLength ] : nullptr;
	m_nContentLength = pRule.m_nContentLength;
	std::memcpy( m_pContent, pRule.m_pContent, m_nContentLength * sizeof( wchar_t ) );

	return *this;
}

CSecureRule::~CSecureRule()
{
	if ( m_pContent ) delete [] m_pContent;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule remove and reset

void CSecureRule::Remove()
{
	Security.Remove( this );
}

void CSecureRule::Reset()
{
	m_nToday = m_nEver = 0;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule expiry check

bool CSecureRule::IsExpired(uint32_t nNow, bool bSession) const
{
	if ( m_nExpire == srIndefinite ) return false;
	if ( m_nExpire == srSession ) return bSession;
	return m_nExpire < nNow;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule match

bool CSecureRule::Match(const in6_addr* pAddress) const
{
	if ( ( m_nType == srAddressIPv6 ) && pAddress )
	{
		uint8_t nIndex = 16;
		uint8_t nMask = 0;
		if ( m_nIPv6PrefixLen < 128 )
		{
			nIndex = m_nIPv6PrefixLen / 8;
			nMask = 255 << ( 8 - ( m_nIPv6PrefixLen % 8 ) );
		}

		if ( !nIndex || memcmp( pAddress, &m_nIPv6, nIndex) == 0 )
		{
			if ( nMask )
				return ( pAddress->s6_addr[ nIndex ] & nMask ) == m_nIPv6.s6_addr[ nIndex ];

			return true;
		}
	}
	return false;
}

bool CSecureRule::Match(const in_addr* pAddress) const
{
	return ( m_nType == srAddress ) && pAddress &&
		( pAddress->s_addr & *(uint32_t*)m_nMask ) == *(uint32_t*)m_nIP;
}

bool CSecureRule::Match(const wchar_t* pszContent) const
{
	if ( ( m_nType == srContentAny || m_nType == srContentAll ) && pszContent && m_pContent )
	{
		for ( const wchar_t* pszFilter = m_pContent ; *pszFilter ; )
		{
			bool bFound = StrIStr( pszContent, pszFilter ) != nullptr;

			if ( bFound && m_nType == srContentAny )
			{
				return true;
			}
			else if ( ! bFound && m_nType == srContentAll )
			{
				return false;
			}

			pszFilter += wcslen( pszFilter ) + 1;
		}

		if ( m_nType == srContentAll )
			return true;
	}

	return false;
}

bool CSecureRule::Match(const CShareazaFile* pFile) const
{
	if ( ( m_nType == srContentAny || m_nType == srContentAll ) && pFile && m_pContent )
	{
		if ( pFile->m_nSize != 0 && pFile->m_nSize != SIZE_UNKNOWN )
		{
			const wchar_t* pszExt = RazaPathFindExtension( pFile->m_sName.c_str() );
			if ( *pszExt == L'.' )
			{
				std::wstring strExtension;
				pszExt++;
				strExtension = std::format( L"size:{}:{}",  pszExt,  pFile->m_nSize  );
				if ( Match( strExtension.c_str() ) )
					return true;
			}
		}

		if ( Match( pFile->m_sName.c_str() ) )
			return true;

		return
			( pFile->m_oSHA1  && Match( pFile->m_oSHA1.toUrn().c_str() ) ) ||
			( pFile->m_oED2K  && Match( pFile->m_oED2K.toUrn().c_str() ) ) ||
			( pFile->m_oTiger && Match( pFile->m_oTiger.toUrn().c_str() ) ) ||
			( pFile->m_oMD5   && Match( pFile->m_oMD5.toUrn().c_str() ) ) ||
			( pFile->m_oBTH   && Match( pFile->m_oBTH.toUrn().c_str() ) );
	}

	return false;
}

bool CSecureRule::Match(const CQuerySearch* pQuery, const std::wstring& strContent) const
{
	if ( m_nType != srContentRegExp || ! m_pContent )
		return false;

	std::wstring strFilter = pQuery->BuildRegExp( m_pContent );

	if ( strFilter.empty() )
		return false;

	try
	{
		return std::regex_search( strContent,
			std::wregex( strFilter, std::regex_constants::ECMAScript | std::regex_constants::icase ) );
	}
	catch ( ... )
	{
		return false;
	}
}

void CSecureRule::SetIPv6(const std::wstring& strIPv6)
{
	int32_t nSl = strIPv6.find(  L"/"  );
	if ( nSl > 0 )
	{
		std::swscanf( strIPv6.substr( std::min( size_t(  nSl + 1  ), strIPv6.size() ) ).c_str(), L"%d", &m_nIPv6PrefixLen );
		IPv6FromString( strIPv6.substr( 0,  nSl  ).c_str(), &m_nIPv6 );
	}
	else
		IPv6FromString( strIPv6.c_str() , &m_nIPv6 );
}

//////////////////////////////////////////////////////////////////////
// CSecureRule content list helpers

void CSecureRule::SetContentWords(const std::wstring& strContent)
{
	if ( m_nType == srContentRegExp )
	{
		delete [] m_pContent;
		m_nContentLength = strContent.length() + 2;
		wchar_t* pszContent = new wchar_t[ m_nContentLength ];
		wcscpy( pszContent, strContent.c_str() );
		m_pContent = pszContent;
		pszContent += strContent.length();
		*pszContent++ = 0;
		*pszContent++ = 0;
		return;
	}

	wchar_t* pszContent	= (wchar_t*)strContent.c_str();
	int32_t nTotalLength	= 3;
	std::list< std::wstring > pWords;

	int32_t nStart = 0, nPos = 0;
	for ( ; *pszContent ; nPos++, pszContent++ )
	{
		if ( *pszContent == ' ' || *pszContent == '\t' )
		{
			if ( nStart < nPos )
			{
				pWords.push_back( strContent.substr( std::min( size_t(  nStart ), strContent.size() ),  nPos - nStart  ) );
				nTotalLength += nPos - nStart + 1;
			}
			nStart = nPos + 1;
		}
	}

	if ( nStart < nPos )
	{
		pWords.push_back( strContent.substr( std::min( size_t(  nStart ), strContent.size() ),  nPos - nStart  ) );
		nTotalLength += nPos - nStart + 1;
	}

	if ( m_pContent )
	{
		delete [] m_pContent;
		m_pContent = nullptr;
		m_nContentLength = 0;
	}

	if ( pWords.empty() ) return;

	m_pContent	= new wchar_t[ m_nContentLength = nTotalLength ];
	pszContent	= m_pContent;

	for ( const std::wstring& strWord : pWords )
	{
		std::memcpy( pszContent, strWord.c_str(), ( strWord.length() + 1 ) * sizeof(wchar_t) );
		pszContent += strWord.length() + 1;
	}

	*pszContent++ = 0;
	*pszContent++ = 0;
}

std::wstring CSecureRule::GetContentWords() const
{
	if ( m_pContent == nullptr )
		return std::wstring();

	if ( m_nType == srContentRegExp )
		return std::wstring( m_pContent );

	assert( m_nType != srAddress );

	std::wstring strWords;
	for ( const wchar_t* pszFilter = m_pContent ; *pszFilter ; )
	{
		if ( strWords.length() ) strWords += ' ';
		strWords += pszFilter;

		pszFilter += wcslen( pszFilter ) + 1;
	}

	return strWords;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule serialize

//////////////////////////////////////////////////////////////////////
// CSecureRule XML

CXMLElement* CSecureRule::ToXML()
{
	CXMLElement* pXML = new CXMLElement( nullptr, L"rule" );
	std::wstring strValue;

	if ( m_sComment.length() )
	{
		pXML->AddAttribute( L"comment", m_sComment.c_str() );
	}

	switch ( m_nType )
	{
	case srAddress:
		pXML->AddAttribute( L"type", L"address" );
		strValue = std::format( L"{}.{}.{}.{}", 
			m_nIP[0],  m_nIP[1],  m_nIP[2],  m_nIP[3]  );
		pXML->AddAttribute( L"address", strValue.c_str() );
		if ( *(uint32_t*)m_nMask != 0xFFFFFFFF )
		{
			strValue = std::format( L"{}.{}.{}.{}", 
				m_nMask[0],  m_nMask[1],  m_nMask[2],  m_nMask[3]  );
			pXML->AddAttribute( L"mask", strValue.c_str() );
		}
		break;
	case srAddressIPv6:
		pXML->AddAttribute( L"type", L"ipv6address" );
		if ( m_nIPv6PrefixLen >= 128 )
			strValue = IPv6ToString( &m_nIPv6 );
		else
			strValue = std::format( L"{}/{}",  IPv6ToString( &m_nIPv6 ).c_str(),  m_nIPv6PrefixLen  );
		pXML->AddAttribute( L"address", strValue.c_str() );
		break;
	case srContentAny:
	case srContentAll:
	case srContentRegExp:
		pXML->AddAttribute( L"type", L"content" );
		std::wstring str;
		switch ( m_nType )
		{
			case srAddress:
			case srAddressIPv6:
				break;
			case srContentAny:
				str = L"any";
				break;
			case srContentAll:
				str = L"all";
				break;
			case srContentRegExp:
				str = L"regexp";
				break;
		}
		pXML->AddAttribute( L"content", GetContentWords().c_str() );
		pXML->AddAttribute( L"match", str.c_str() );
		break;
	}

	switch ( m_nAction )
	{
	case srNull:
		pXML->AddAttribute( L"action", L"null" );
		break;
	case srAccept:
		pXML->AddAttribute( L"action", L"accept" );
		break;
	case srDeny:
		pXML->AddAttribute( L"action", L"deny" );
		break;
	}

	if ( m_nExpire == srSession )
	{
		pXML->AddAttribute( L"expire", L"session" );
	}
	else if ( m_nExpire > srSession )
	{
		strValue = std::to_wstring( m_nExpire );
		pXML->AddAttribute( L"expire", strValue.c_str() );
	}

	pXML->AddAttribute( L"guid", Hashes::toGuid( &m_pGUID[ 0 ] ).c_str() );

	return pXML;
}

bool CSecureRule::FromXML(CXMLElement* pXML)
{
	m_sComment = pXML->GetAttributeValue( L"comment" );

	std::wstring strType = pXML->GetAttributeValue( L"type" );

	if ( RazaStrICmp( strType.c_str(), L"address" ) == 0 )
	{
		int32_t x[4];

		m_nType = srAddress;

		std::wstring strAddress = pXML->GetAttributeValue( L"address" );
		if ( std::swscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			m_nIP[0] = (uint8_t)x[0]; m_nIP[1] = (uint8_t)x[1];
			m_nIP[2] = (uint8_t)x[2]; m_nIP[3] = (uint8_t)x[3];
		}

		std::wstring strMask = pXML->GetAttributeValue( L"mask" );
		if ( std::swscanf( strMask.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			m_nMask[0] = (uint8_t)x[0]; m_nMask[1] = (uint8_t)x[1];
			m_nMask[2] = (uint8_t)x[2]; m_nMask[3] = (uint8_t)x[3];
		}
	}
	else if ( RazaStrICmp( strType.c_str(), L"ipv6address" ) == 0 )
	{
		m_nType = srAddressIPv6;
		SetIPv6( pXML->GetAttributeValue( L"address" ) );
	}
	else if ( RazaStrICmp( strType.c_str(), L"content" ) == 0 )
	{
		m_nType = srContentAny;
		std::wstring strMatch = pXML->GetAttributeValue( L"match" );
		if ( RazaStrICmp( strMatch.c_str(), L"all" ) == 0 )
			m_nType = srContentAll;
		else if ( RazaStrICmp( strMatch.c_str(), L"regexp" ) == 0 )
			m_nType = srContentRegExp;
		SetContentWords( pXML->GetAttributeValue( L"content" ) );
		if ( m_pContent == nullptr ) return false;
	}
	else
	{
		return false;
	}

	std::wstring strAction = pXML->GetAttributeValue( L"action" );

	if ( RazaStrICmp( strAction.c_str(), L"null" ) == 0 )
	{
		m_nAction = srNull;
	}
	else if ( RazaStrICmp( strAction.c_str(), L"accept" ) == 0 )
	{
		m_nAction = srAccept;
	}
	else if ( RazaStrICmp( strAction.c_str(), L"deny" ) == 0 || strAction.empty() )
	{
		m_nAction = srDeny;
	}
	else
	{
		return false;
	}

	std::wstring strExpire = pXML->GetAttributeValue( L"expire" );
	m_nExpire = srIndefinite;

	if ( RazaStrICmp( strExpire.c_str(), L"session" ) == 0 )
	{
		m_nExpire = srSession;
	}
	else if ( RazaStrICmp( strExpire.c_str(), L"indefinite" ) != 0 )
	{
		std::swscanf( strExpire.c_str(), L"%lu", &m_nExpire );
	}

	MaskFix();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule Gnucelus strings

bool CSecureRule::FromGnucleusString(std::wstring& str)
{
	int32_t nPos, x[4];

	nPos = str.find(  ':'  );
	if ( nPos < 1 ) return false;

	std::wstring strAddress = str.substr( 0,  nPos  );
	str = str.substr( std::min( size_t(  nPos + 1  ), str.size() ) );

	if ( std::swscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) != 4 )
		return false;

	m_nIP[0] = (uint8_t)x[0]; m_nIP[1] = (uint8_t)x[1];
	m_nIP[2] = (uint8_t)x[2]; m_nIP[3] = (uint8_t)x[3];

	nPos = strAddress.find(  '-'  );

	if ( nPos >= 0 )
	{
		strAddress = strAddress.substr( std::min( size_t(  nPos + 1  ), strAddress.size() ) );

		if ( std::swscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) != 4 )
			return false;

		for ( int32_t nByte = 0 ; nByte < 4 ; nByte++ )
		{
			uint8_t nTop = (uint8_t)x[ nByte ], nBase = (uint8_t)x[ nByte ];

			for ( uint8_t nValue = m_nIP[ nByte ] ; nValue < nTop ; nValue++ )
			{
				m_nMask[ nByte ] &= ~( nValue ^ nBase );
			}
		}
	}

	m_nType		= srAddress;
	m_nAction	= srDeny;
	m_nExpire	= srIndefinite;
	m_sComment	= str.substr( 0, str.find_first_of( L":" ) );

	MaskFix();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule Netmask Fix
void  CSecureRule::MaskFix()
{
	if ( m_nType == srAddress )
	{ //IPv4
		uint32_t nNetwork = 0 , nOldMask  = 0 , nNewMask = 0;

		for ( int32_t nByte = 0 ; nByte < 4 ; nByte++ )		// convert the byte arrays to dwords
		{
			uint8_t nMaskByte = 0;
			uint8_t nNetByte = 0;
			nNetByte = m_nIP[ nByte ];
			nMaskByte = m_nMask[ nByte ];
			for ( int32_t nBits = 0 ; nBits < 8 ; nBits++ )
			{
				nNetwork <<= 1;
				if ( nNetByte & 0x80 )
				{
					nNetwork |= 1;
				}
				nNetByte <<= 1;

				nOldMask <<= 1;
				if ( nMaskByte & 0x80 )
				{
					nOldMask |= 1;
				}
				nMaskByte <<= 1;
			}
		}

		uint32_t nTempMask = nOldMask;

		for ( int32_t nBits = 0 ; nBits < 32 ; nBits++ )	// get upper contiguous bits from subnet mask
		{
			if ( nTempMask & 0x80000000 )					// check the high bit
			{
				nNewMask >>= 1;							// shift mask down
				nNewMask |= 0x80000000;					// put the bit on
			}
			else
			{
				break;									// found a 0 so ignore the rest
			}
			nTempMask <<= 1;
		}

		if ( nNewMask != nOldMask )						// set rule to expire if mask is invalid
		{
			m_nExpire = srSession;
			return;
		}

		nNetwork &= nNewMask;		// do the & now so we don't have to each time there's a match

		for ( int32_t nByte = 0 ; nByte < 4 ; nByte++ )		// convert the dwords back to byte arrays
		{
			uint8_t nNetByte = 0;
			for ( int32_t nBits = 0 ; nBits < 8 ; nBits++ )
			{
				nNetByte <<= 1;
				if ( nNetwork & 0x80000000 )
				{
					nNetByte |= 1;
				}
				nNetwork <<= 1;
			}
			m_nIP[ nByte ] = nNetByte;
		}
	}
	else if ( m_nType == srAddressIPv6 )
	{ // IPv6
		
		uint8_t nIndex = 16;
		uint8_t nMask = 0;
		if ( m_nIPv6PrefixLen < 128 )
		{
			nIndex = m_nIPv6PrefixLen / 8;
			nMask = 255 << ( 8 - ( m_nIPv6PrefixLen % 8 ) );
		}
		else
			m_nIPv6PrefixLen = 128;
		
		if ( nIndex < 16 )
		{
			if ( nMask )
			{
				m_nIPv6.s6_addr[nIndex] = m_nIPv6.s6_addr[nIndex] & nMask;
				nIndex++;
			}

			for (int32_t i = nIndex; i < 16; i++)
				m_nIPv6.s6_addr[i] = 0;
		}
	}
}
