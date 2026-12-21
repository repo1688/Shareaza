#include "StdAfx.h"
#include "Shareaza.h"
#include "LiveList.h"
#include "Security.h"
#include "SecureRule.h"
#include "ShareazaFile.h"
#include "QuerySearch.h"
#include "XML.h"


//////////////////////////////////////////////////////////////////////
// CSecureRule construction

CSecureRule::CSecureRule(BOOL bCreate)
{
	m_nType		= srAddress;
	m_nAction	= uint8_t( Security.m_bDenyPolicy ? srAccept : srDeny );
	m_nExpire	= srIndefinite;
	m_nToday	= 0;
	m_nEver		= 0;

	memset( &m_nIPv6, 0, sizeof( IN6_ADDR ) );
	m_nIPv6PrefixLen = 128;
	m_nIP[0]	= m_nIP[1] = m_nIP[2] = m_nIP[3] = 0;
	m_nMask[0]	= m_nMask[1] = m_nMask[2] = m_nMask[3] = 255;
	m_pContent	= NULL;
	m_nContentLength = 0;

	if ( bCreate ) ShareazaCreateGuid( &m_pGUID );
}

CSecureRule::CSecureRule(const CSecureRule& pRule)
{
	m_pContent = NULL;
	*this = pRule;
}

CSecureRule& CSecureRule::operator=(const CSecureRule& pRule)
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
	m_pContent	= pRule.m_nContentLength ? new wchar_t[ pRule.m_nContentLength ] : NULL;
	m_nContentLength = pRule.m_nContentLength;
	CopyMemory( m_pContent, pRule.m_pContent, m_nContentLength * sizeof( wchar_t ) );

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

BOOL CSecureRule::IsExpired(uint32_t nNow, BOOL bSession) const
{
	if ( m_nExpire == srIndefinite ) return FALSE;
	if ( m_nExpire == srSession ) return bSession;
	return m_nExpire < nNow;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule match

BOOL CSecureRule::Match(const IN6_ADDR* pAddress) const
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
				return ( pAddress->u.Byte[ nIndex ] & nMask ) == m_nIPv6.u.Byte[ nIndex ];

			return TRUE;
		}
	}
	return FALSE;
}

BOOL CSecureRule::Match(const IN_ADDR* pAddress) const
{
	return ( m_nType == srAddress ) && pAddress &&
		( pAddress->s_addr & *(uint32_t*)m_nMask ) == *(uint32_t*)m_nIP;
}

BOOL CSecureRule::Match(const wchar_t* pszContent) const
{
	if ( ( m_nType == srContentAny || m_nType == srContentAll ) && pszContent && m_pContent )
	{
		for ( const wchar_t* pszFilter = m_pContent ; *pszFilter ; )
		{
			BOOL bFound = _tcsistr( pszContent, pszFilter ) != NULL;

			if ( bFound && m_nType == srContentAny )
			{
				return TRUE;
			}
			else if ( ! bFound && m_nType == srContentAll )
			{
				return FALSE;
			}

			pszFilter += _tcslen( pszFilter ) + 1;
		}

		if ( m_nType == srContentAll )
			return TRUE;
	}

	return FALSE;
}

BOOL CSecureRule::Match(const CShareazaFile* pFile) const
{
	if ( ( m_nType == srContentAny || m_nType == srContentAll ) && pFile && m_pContent )
	{
		if ( pFile->m_nSize != 0 && pFile->m_nSize != SIZE_UNKNOWN )
		{
			const wchar_t* pszExt = PathFindExtension( pFile->m_sName.c_str() );
			if ( *pszExt == L'.' )
			{
				std::wstring strExtension;
				pszExt++;
				strExtension = std::format( L"size:{}:{}",  pszExt,  pFile->m_nSize  );
				if ( Match( strExtension.c_str() ) )
					return TRUE;
			}
		}

		if ( Match( pFile->m_sName.c_str() ) )
			return TRUE;

		return
			( pFile->m_oSHA1  && Match( pFile->m_oSHA1.toUrn().c_str() ) ) ||
			( pFile->m_oED2K  && Match( pFile->m_oED2K.toUrn().c_str() ) ) ||
			( pFile->m_oTiger && Match( pFile->m_oTiger.toUrn().c_str() ) ) ||
			( pFile->m_oMD5   && Match( pFile->m_oMD5.toUrn().c_str() ) ) ||
			( pFile->m_oBTH   && Match( pFile->m_oBTH.toUrn().c_str() ) );
	}

	return FALSE;
}

BOOL CSecureRule::Match(const CQuerySearch* pQuery, const std::wstring& strContent) const
{
	if ( m_nType != srContentRegExp || ! m_pContent )
		return FALSE;

	std::wstring strFilter = pQuery->BuildRegExp( m_pContent );

	if ( strFilter.empty() )
		return FALSE;

	return RegExp::Match( strFilter.c_str(), strContent.c_str() );
}

void CSecureRule::SetIPv6(const std::wstring& strIPv6)
{
	int32_t nSl = strIPv6.find(  L"/"  );
	if ( nSl > 0 )
	{
		_stscanf( strIPv6.substr( (std::min)( size_t(  nSl + 1  ), strIPv6.size() ) ).c_str(), L"%d", &m_nIPv6PrefixLen );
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
		wcscpy_s( pszContent, m_nContentLength, strContent.c_str() );
		m_pContent = pszContent;
		pszContent += strContent.length();
		*pszContent++ = 0;
		*pszContent++ = 0;
		return;
	}

	wchar_t* pszContent	= (wchar_t*)strContent.c_str();
	int32_t nTotalLength	= 3;
	CListCompat< std::wstring > pWords;

	int32_t nStart = 0, nPos = 0;
	for ( ; *pszContent ; nPos++, pszContent++ )
	{
		if ( *pszContent == ' ' || *pszContent == '\t' )
		{
			if ( nStart < nPos )
			{
				pWords.push_back( strContent.substr( (std::min)( size_t(  nStart ), strContent.size() ),  nPos - nStart  ) );
				nTotalLength += nPos - nStart + 1;
			}
			nStart = nPos + 1;
		}
	}

	if ( nStart < nPos )
	{
		pWords.push_back( strContent.substr( (std::min)( size_t(  nStart ), strContent.size() ),  nPos - nStart  ) );
		nTotalLength += nPos - nStart + 1;
	}

	if ( m_pContent )
	{
		delete [] m_pContent;
		m_pContent = NULL;
		m_nContentLength = 0;
	}

	if ( pWords.empty() ) return;

	m_pContent	= new wchar_t[ m_nContentLength = nTotalLength ];
	pszContent	= m_pContent;

	for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
	{
		std::wstring strWord = pWords.GetNext( pos );
		CopyMemory( pszContent, strWord.c_str(), ( strWord.length() + 1 ) * sizeof(wchar_t) );
		pszContent += strWord.length() + 1;
	}

	*pszContent++ = 0;
	*pszContent++ = 0;
}

std::wstring CSecureRule::GetContentWords() const
{
	if ( m_pContent == NULL )
		return std::wstring();

	if ( m_nType == srContentRegExp )
		return std::wstring( m_pContent );

	assert( m_nType != srAddress );

	std::wstring strWords;
	for ( const wchar_t* pszFilter = m_pContent ; *pszFilter ; )
	{
		if ( strWords.length() ) strWords += ' ';
		strWords += pszFilter;

		pszFilter += _tcslen( pszFilter ) + 1;
	}

	return strWords;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule serialize


//////////////////////////////////////////////////////////////////////
// CSecureRule XML

CXMLElement* CSecureRule::ToXML()
{
	CXMLElement* pXML = new CXMLElement( NULL, L"rule" );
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
		strValue = std::format( L"{}",  m_nExpire  );
		pXML->AddAttribute( L"expire", strValue.c_str() );
	}

	// Format GUID directly instead of OLEAUT32!StringFromGUID2
	const GUID& guid = reinterpret_cast< const GUID& >( m_pGUID );
	std::wstring strGUID;
	strGUID = std::format( L"{:08X}-{:04X}-{:04X}-{:02X}{:02X}-{:02X}{:02X}{:02X}{:02X}{:02X}{:02X}", 
		guid.Data1,  guid.Data2,  guid.Data3, 
		guid.Data4[0],  guid.Data4[1],  guid.Data4[2],  guid.Data4[3], 
		guid.Data4[4],  guid.Data4[5],  guid.Data4[6],  guid.Data4[7]  );
	pXML->AddAttribute( L"guid", strGUID.c_str() );

	return pXML;
}

BOOL CSecureRule::FromXML(CXMLElement* pXML)
{
	m_sComment = pXML->GetAttributeValue( L"comment" );

	std::wstring strType = pXML->GetAttributeValue( L"type" );

	if ( _wcsicmp( strType.c_str(), L"address" ) == 0 )
	{
		int32_t x[4];

		m_nType = srAddress;

		std::wstring strAddress = pXML->GetAttributeValue( L"address" );
		if ( _stscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			m_nIP[0] = (uint8_t)x[0]; m_nIP[1] = (uint8_t)x[1];
			m_nIP[2] = (uint8_t)x[2]; m_nIP[3] = (uint8_t)x[3];
		}

		std::wstring strMask = pXML->GetAttributeValue( L"mask" );
		if ( _stscanf( strMask.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			m_nMask[0] = (uint8_t)x[0]; m_nMask[1] = (uint8_t)x[1];
			m_nMask[2] = (uint8_t)x[2]; m_nMask[3] = (uint8_t)x[3];
		}
	}
	else if ( _wcsicmp( strType.c_str(), L"ipv6address" ) == 0 )
	{
		m_nType = srAddressIPv6;
		SetIPv6( pXML->GetAttributeValue( L"address" ) );
	}
	else if ( _wcsicmp( strType.c_str(), L"content" ) == 0 )
	{
		m_nType = srContentAny;
		std::wstring strMatch = pXML->GetAttributeValue( L"match" );
		if ( _wcsicmp( strMatch.c_str(), L"all" ) == 0 )
			m_nType = srContentAll;
		else if ( _wcsicmp( strMatch.c_str(), L"regexp" ) == 0 )
			m_nType = srContentRegExp;
		SetContentWords( pXML->GetAttributeValue( L"content" ) );
		if ( m_pContent == NULL ) return FALSE;
	}
	else
	{
		return FALSE;
	}

	std::wstring strAction = pXML->GetAttributeValue( L"action" );

	if ( _wcsicmp( strAction.c_str(), L"null" ) == 0 )
	{
		m_nAction = srNull;
	}
	else if ( _wcsicmp( strAction.c_str(), L"accept" ) == 0 )
	{
		m_nAction = srAccept;
	}
	else if ( _wcsicmp( strAction.c_str(), L"deny" ) == 0 || strAction.empty() )
	{
		m_nAction = srDeny;
	}
	else
	{
		return FALSE;
	}

	std::wstring strExpire = pXML->GetAttributeValue( L"expire" );
	m_nExpire = srIndefinite;

	if ( _wcsicmp( strExpire.c_str(), L"session" ) == 0 )
	{
		m_nExpire = srSession;
	}
	else if ( _wcsicmp( strExpire.c_str(), L"indefinite" ) != 0 )
	{
		_stscanf( strExpire.c_str(), L"%lu", &m_nExpire );
	}

	MaskFix();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSecureRule Gnucelus strings

std::wstring CSecureRule::ToGnucleusString() const
{
	std::wstring strRule;

	if ( m_nType != srAddress ) return strRule;
	if ( m_nAction != srDeny ) return strRule;

	if ( *(uint32_t*)m_nMask == 0xFFFFFFFF )
	{
		strRule = std::format( L"{}.{}.{}.{}", 
			m_nIP[0],  m_nIP[1],  m_nIP[2],  m_nIP[3]  );
	}
	else
	{
		uint8_t nFrom[4], nTo[4];

		for ( int32_t nByte = 0 ; nByte < 4 ; ++nByte )
		{
			nFrom[ nByte ]	= m_nIP[ nByte ] & m_nMask[ nByte ];
			nTo[ nByte ]	= m_nIP[ nByte ] | ( ~m_nMask[ nByte ] );
		}

		strRule = std::format( L"{}.{}.{}.{}-{}.{}.{}.{}", 
			nFrom[0],  nFrom[1],  nFrom[2],  nFrom[3], 
			nTo[0],  nTo[1],  nTo[2],  nTo[3]  );
	}

	strRule += ':';
	strRule += m_sComment;
	strRule += ':';

	return strRule;
}

BOOL CSecureRule::FromGnucleusString(std::wstring& str)
{
	int32_t nPos, x[4];

	nPos = str.find(  ':'  );
	if ( nPos < 1 ) return FALSE;

	std::wstring strAddress = str.substr( 0,  nPos  );
	str = str.substr( (std::min)( size_t(  nPos + 1  ), str.size() ) );

	if ( _stscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) != 4 )
		return FALSE;

	m_nIP[0] = (uint8_t)x[0]; m_nIP[1] = (uint8_t)x[1];
	m_nIP[2] = (uint8_t)x[2]; m_nIP[3] = (uint8_t)x[3];

	nPos = strAddress.find(  '-'  );

	if ( nPos >= 0 )
	{
		strAddress = strAddress.substr( (std::min)( size_t(  nPos + 1  ), strAddress.size() ) );

		if ( _stscanf( strAddress.c_str(), L"%d.%d.%d.%d", &x[0], &x[1], &x[2], &x[3] ) != 4 )
			return FALSE;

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

	return TRUE;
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
				m_nIPv6.u.Byte[nIndex] = m_nIPv6.u.Byte[nIndex] & nMask;
				nIndex++;
			}

			for (int32_t i = nIndex; i < 16; i++)
				m_nIPv6.u.Byte[i] = 0;
		}
	}
}

void CSecureRule::ToList(CLiveList* pLiveList, int32_t nCount, uint32_t tNow) const
{
	CLiveItem* pItem = pLiveList->Add( (LPVOID)this );

	pItem->SetImage( 0, m_nAction );

	if ( m_nType == CSecureRule::srAddress )
	{
		if ( *(uint32_t*)m_nMask == 0xFFFFFFFF )
		{
			pItem->Format( 0, L"%u.%u.%u.%u",
				m_nIP[0], m_nIP[1], m_nIP[2], m_nIP[3] );
		}
		else
		{
			pItem->Format( 0, L"%u.%u.%u.%u/%u.%u.%u.%u",
				m_nIP[0], m_nIP[1], m_nIP[2], m_nIP[3],
				m_nMask[0], m_nMask[1], m_nMask[2], m_nMask[3] );
		}
	}
	else if( m_nType == CSecureRule::srAddressIPv6 )
	{
		if ( m_nIPv6PrefixLen >= 128 )
			pItem->Set( 0, IPv6ToString( &m_nIPv6 ) );
		else
			pItem->Format( 0, L"%s/%i", IPv6ToString( &m_nIPv6 ).c_str(), m_nIPv6PrefixLen );
	}
	else
	{
		pItem->Set( 0, GetContentWords() );
	}

	switch ( m_nAction )
	{
	case CSecureRule::srNull:
		pItem->Set( 1, L"N/A" );
		break;
	case CSecureRule::srAccept:
		pItem->Set( 1, L"Accept" );
		break;
	case CSecureRule::srDeny:
		pItem->Set( 1, L"Deny" );
		break;
	}

	if ( m_nExpire == CSecureRule::srIndefinite )
	{
		pItem->Set( 2, L"Never" );
	}
	else if ( m_nExpire == CSecureRule::srSession )
	{
		pItem->Set( 2, L"Session" );
	}
	else if ( m_nExpire >= tNow )
	{
		uint32_t nTime = ( m_nExpire - tNow );
		pItem->Format( 2, L"%ud %uh %um",
			nTime / 86400u, (nTime % 86400u) / 3600u, ( nTime % 3600u ) / 60u );
	}

	pItem->Format( 3, L"%i", nCount );
	pItem->Format( 4, L"%u (%u)", m_nToday, m_nEver );
	pItem->Set( 5, m_sComment );
}
