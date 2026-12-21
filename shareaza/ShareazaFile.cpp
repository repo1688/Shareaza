#include "StdAfx.h"
#include "Shareaza.h"
#include "Network.h"
#include "ShareazaFile.h"
#include "Magnet.h"

inline bool validAndEqual(QWORD nLeft, QWORD nRight)
{
	return ( nLeft != SIZE_UNKNOWN && nRight != SIZE_UNKNOWN && nLeft == nRight );
}

inline bool validAndUnequal(QWORD nLeft, QWORD nRight)
{
	return ( nLeft != SIZE_UNKNOWN && nRight != SIZE_UNKNOWN && nLeft != nRight );
}

inline bool validAndEqual(const std::wstring& sLeft, const std::wstring& sRight)
{
	return ( sLeft.length() && sRight.length() && ! _wcsicmp( sLeft.c_str(), sRight.c_str() ) );
}

inline bool validAndUnequal(const std::wstring& sLeft, const std::wstring& sRight)
{
	return ( sLeft.length() && sRight.length() && _wcsicmp( sLeft.c_str(), sRight.c_str() ) );
}

// CShareazaFile

CShareazaFile::CShareazaFile() :
	m_nSize( SIZE_UNKNOWN ),
	m_nBitrate( 0 )
{
}

CShareazaFile::CShareazaFile(const CShareazaFile& pFile) :
	m_sName( pFile.m_sName ),
	m_nSize( pFile.m_nSize ),
	m_nBitrate( pFile.m_nBitrate ),
	m_oSHA1( pFile.m_oSHA1 ),
	m_oTiger( pFile.m_oTiger ),
	m_oED2K( pFile.m_oED2K ),
	m_oBTH( pFile.m_oBTH ),
	m_oMD5( pFile.m_oMD5 ),
	m_sPath( pFile.m_sPath ),
	m_sURL( pFile.m_sURL )
{
}

CShareazaFile& CShareazaFile::operator=(const CShareazaFile& pFile)
{
	m_sName = pFile.m_sName;
	m_nSize = pFile.m_nSize;
	m_nBitrate = pFile.m_nBitrate;
	m_oSHA1 = pFile.m_oSHA1;
	m_oTiger = pFile.m_oTiger;
	m_oED2K = pFile.m_oED2K;
	m_oBTH = pFile.m_oBTH;
	m_oMD5 = pFile.m_oMD5;
	m_sPath = pFile.m_sPath;
	m_sURL = pFile.m_sURL;
	return *this;
}

bool CShareazaFile::operator==(const CShareazaFile& pFile) const
{
	if ( this == &pFile )
	{
		// Same object
		return true;
	}

	if ( validAndUnequal( m_nSize,  pFile.m_nSize  ) ||
		 validAndUnequal( m_oSHA1,  pFile.m_oSHA1  ) ||
		 validAndUnequal( m_oTiger, pFile.m_oTiger ) ||
		 validAndUnequal( m_oED2K,  pFile.m_oED2K  ) ||
		 validAndUnequal( m_oMD5,   pFile.m_oMD5   ) )
	{
		// Different sizes or hashes (excluding BitTorrent)
		return false;
	}

	if ( validAndEqual( m_oSHA1,  pFile.m_oSHA1  ) ||
		 validAndEqual( m_oTiger, pFile.m_oTiger ) ||
		 validAndEqual( m_oED2K,  pFile.m_oED2K  ) ||
		 validAndEqual( m_oMD5,   pFile.m_oMD5   ) )
	{
		// Same hash (excluding BitTorrent)
		return true;
	}

	if ( validAndEqual( m_oBTH,  pFile.m_oBTH  ) &&
		 validAndEqual( m_sName, pFile.m_sName ) )
	{
		// Same name and BitTorrent hash
		return true;
	}

	// Insufficient data
	return false;
}

bool CShareazaFile::operator!=(const CShareazaFile& pFile) const
{
	if ( this == &pFile )
	{
		// Same object
		return false;
	}

	if ( validAndUnequal( m_nSize,  pFile.m_nSize  ) ||
		 validAndUnequal( m_oSHA1,  pFile.m_oSHA1  ) ||
		 validAndUnequal( m_oTiger, pFile.m_oTiger ) ||
		 validAndUnequal( m_oED2K,  pFile.m_oED2K  ) ||
		 validAndUnequal( m_oMD5,   pFile.m_oMD5   ) )
	{
		// Different sizes or hashes (excluding BitTorrent)
		return true;
	}

	// Insufficient data
	return false;
}

std::wstring CShareazaFile::GetURL(const IN_ADDR& nAddress, uint16_t nPort) const
{
	return GetURL( WideFromAscii( inet_ntoa( nAddress  ) ), nPort );
}

std::wstring CShareazaFile::GetURL(const IN6_ADDR& nAddress, uint16_t nPort) const
{
	return GetURL( IPv6ToString( &nAddress, true), nPort );
}

std::wstring CShareazaFile::GetURL(std::wstring sAddress, uint16_t nPort) const
{
	std::wstring strURL;
	if ( m_oSHA1 )
	{
		strURL = std::format( L"http://{}:{}/uri-res/N2R?{}", 
			sAddress.c_str(), 
			nPort,  m_oSHA1.toUrn().c_str()  );
	}
	else if ( m_oTiger )
	{
		strURL = std::format( L"http://{}:{}/uri-res/N2R?{}", 
			sAddress.c_str(), 
			nPort,  m_oTiger.toUrn().c_str()  );
	}
	else if ( m_oED2K )
	{
		strURL = std::format( L"http://{}:{}/uri-res/N2R?{}", 
			sAddress.c_str(), 
			nPort,  m_oED2K.toUrn().c_str()  );
	}
	else if ( m_oMD5 )
	{
		strURL = std::format( L"http://{}:{}/uri-res/N2R?{}", 
			sAddress.c_str(), 
			nPort,  m_oMD5.toUrn().c_str()  );
	}
	else if ( m_oBTH )
	{
		strURL = std::format( L"http://{}:{}/uri-res/N2R?{}", 
			sAddress.c_str(), 
			nPort,  m_oBTH.toUrn().c_str()  );
	}
	return strURL;
}

std::wstring CShareazaFile::GetBitprint() const
{
	if ( m_oSHA1 || m_oTiger )
		return GetURN();
	else
		return std::wstring();
}

std::wstring CShareazaFile::GetURN() const
{
	if ( m_oSHA1 && m_oTiger )
		return Hashes::TigerHash::urns[ 2 ].signature + m_oSHA1.toString() + L'.' + m_oTiger.toString();
	else if ( m_oSHA1 )
		return m_oSHA1.toUrn();
	else if ( m_oTiger )
		return m_oTiger.toUrn();
	else if ( m_oED2K )
		return m_oED2K.toUrn();
	else if ( m_oMD5 )
		return m_oMD5.toUrn();
	else if ( m_oBTH )
		return m_oBTH.toUrn();
	else
		return std::wstring();
}

std::wstring CShareazaFile::GetShortURN() const
{
	if ( m_oSHA1 && m_oTiger )
		return Hashes::TigerHash::urns[ 3 ].signature + m_oSHA1.toString() + L'.' + m_oTiger.toString();
	else if ( m_oSHA1 )
		return m_oSHA1.toShortUrn();
	else if ( m_oTiger )
		return m_oTiger.toShortUrn();
	else if ( m_oED2K )
		return m_oED2K.toShortUrn();
	else if ( m_oMD5 )
		return m_oMD5.toShortUrn();
	else if ( m_oBTH )
		return m_oBTH.toShortUrn();
	else
		return std::wstring();
}

// Tokenize helper: mimics the old CString::Tokenize semantics
// (skips leading delimiters, sets iPos to -1 when no more tokens exist)
static std::wstring TokenizeNext( const std::wstring& sText, const wchar_t* pszDelims, int32_t& iPos )
{
	if ( iPos < 0 || size_t( iPos ) >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nBegin = size_t( iPos );
	while ( nBegin < sText.length() && wcschr( pszDelims, sText[ nBegin ] ) != NULL )
		nBegin ++;
	if ( nBegin >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nEnd = sText.find_first_of( pszDelims, nBegin );
	if ( nEnd == std::wstring::npos )
	{
		iPos = -1;
		return sText.substr( nBegin );
	}
	iPos = int32_t( nEnd ) + 1;
	return sText.substr( nBegin, nEnd - nBegin );
}

std::wstring CShareazaFile::GetFilename() const
{
	std::wstring sFilename;
	if ( m_oBTH )
		sFilename = std::wstring( L"btih_" ) + m_oBTH.toString();
	else if ( m_oTiger )
		sFilename = std::wstring( L"ttr_"  ) + m_oTiger.toString();
	else if ( m_oSHA1 )
		sFilename = std::wstring( L"sha1_" ) + m_oSHA1.toString();
	else if ( m_oED2K )
		sFilename = std::wstring( L"ed2k_" ) + m_oED2K.toString();
	else if ( m_oMD5 )
		sFilename = std::wstring( L"md5_"  ) + m_oMD5.toString();
	else
		sFilename = std::format( L"rand_{:2}{:2}{:2}{:2}", 
			GetRandomNum( 0, 99 ),  GetRandomNum( 0, 99 ),  
			GetRandomNum( 0, 99 ),  GetRandomNum( 0, 99 )  );
	return sFilename;
}

bool CShareazaFile::SplitStringToURLs(const wchar_t* pszURLs, CMapStringToFILETIME& oUrls) const
{
	std::wstring strURLs( pszURLs );

	// Fix buggy URLs
	/* Replace */ for ( size_t rpos = 0; ( rpos = strURLs.find(  L"Zhttp://", rpos ) ) != std::wstring::npos; ) { strURLs.replace( rpos, wcslen(  L"Zhttp://" ),  L"Z, http://"  ); rpos += wcslen(  L"Z, http://"  ); };
	/* Replace */ for ( size_t rpos = 0; ( rpos = strURLs.find(  L"Z%2C http://", rpos ) ) != std::wstring::npos; ) { strURLs.replace( rpos, wcslen(  L"Z%2C http://" ),  L"Z, http://"  ); rpos += wcslen(  L"Z, http://"  ); };

	// Temporary replace quoted commas
	bool bQuote = false;
	for ( int32_t nScan = 0 ; nScan < strURLs.length() ; nScan++ )
	{
		if ( strURLs[ nScan ] == '\"' )
		{
			bQuote = ! bQuote;
			strURLs[  nScan ] =  ' ' ;
		}
		else if ( strURLs[ nScan ] == ',' && bQuote )
		{
			strURLs[  nScan ] =  '\x1f' ;
		}
	}

	int32_t nStart = 0;
	for (;;)
	{
		std::wstring strURL = TokenizeNext( strURLs, L",", nStart );
		if ( strURL.empty() )
			break;
		/* Replace */ for ( size_t rpos = 0; ( rpos = strURL.find( L'\x1f', rpos ) ) != std::wstring::npos; ) { strURL.replace( rpos, 1, 1, L',' ); rpos += 1; };	// Restore quoted commas
		strURL.erase( 0, strURL.find_first_not_of( L" \t\r\n" ) ), strURL.erase( strURL.find_last_not_of( L" \t\r\n" ) + 1 );

		// Get time
		FILETIME tSeen = { 0, 0 };
		int32_t nPos = strURL.rfind(  ' '  );
		std::wstring strTail = strURL.substr( (std::min)( size_t( nPos + 1 ), strURL.size() ) );
		strTail.erase( 0, strTail.find_first_not_of( L" \t\r\n" ) );
		if ( nPos > 8 && TimeFromString( strTail.c_str(), &tSeen ) )
		{
			strURL = strURL.substr( 0, nPos );
			strURL.erase( strURL.find_last_not_of( L" \t\r\n" ) + 1 );
		}

		// Convert short "h.o.s.t:port" to full source URL
		nPos = strURL.find(  ':'  );
		if ( nPos > 6 && strURL.length() > nPos + 1 &&
			strURL[  nPos + 1  ] != '/' )
		{
			int32_t nPort;
			if ( _stscanf( strURL.substr( (std::min)( size_t( nPos + 1 ), strURL.size() ) ).c_str(), L"%i", &nPort ) != 1 )
				nPort = 0;
			uint32_t nAddress = inet_addr( (const char*)CT2CA( strURL.substr( 0, nPos ).c_str() ) );
			if ( nPort > 0 && nPort <= USHRT_MAX && nAddress != INADDR_NONE &&
				! Network.IsFirewalledAddress( (IN_ADDR*)&nAddress, TRUE ) &&
				! Network.IsReserved( (IN_ADDR*)&nAddress ) )
			{
				strURL = GetURL( *(IN_ADDR*)&nAddress, static_cast< uint16_t >( nPort ) );
			}
			else
			{
				strURL.clear();
			}
		}

		if ( strURL.length() )
		{
			/* Replace */ for ( size_t rpos = 0; ( rpos = strURL.find(  L"%2C", rpos ) ) != std::wstring::npos; ) { strURL.replace( rpos, wcslen(  L"%2C" ),  L","  ); rpos += wcslen(  L","  ); };
			oUrls[ strURL ] = tSeen;
		}
	}

	return ! oUrls.empty();
}
	
//////////////////////////////////////////////////////////////////////
