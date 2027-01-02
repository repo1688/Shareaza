#include "StdAfx.h"
#include "Shareaza.h"
#include "BTInfo.h"
#include "Network.h"
#include "QuerySearch.h"
#include "Settings.h"
#include "ShareazaURL.h"
#include "Transfer.h"

//////////////////////////////////////////////////////////////////////
// CShareazaURL construction

CShareazaURL::CShareazaURL(const wchar_t* pszURL)
	: m_nProtocol		( PROTOCOL_NULL )
	, m_nAction			( uriNull )
	, m_pTorrent		( nullptr )
	, m_pAddress		()
	, m_pAddressIPv6	()
	, m_nPort			( 0 )
	, m_pServerAddress	()
	, m_nServerPort		( 0 )
{
	if ( pszURL != nullptr ) Parse( pszURL );
}

CShareazaURL::CShareazaURL(CBTInfo* pTorrent)
	: CShareazaFile( static_cast< const CShareazaFile& >( *pTorrent ) )
	, m_nProtocol		( PROTOCOL_NULL )
	, m_nAction			( uriDownload )
	, m_pTorrent		( pTorrent )
	, m_pAddress		()
	, m_pAddressIPv6	()
	, m_nPort			( 0 )
	, m_pServerAddress	()
	, m_nServerPort		( 0 )
{
}

CShareazaURL::CShareazaURL(const CShareazaURL& pURL)
	: CShareazaFile( static_cast< const CShareazaFile& >( pURL ) )
	, m_nProtocol		( pURL.m_nProtocol )
	, m_nAction			( pURL.m_nAction )
	, m_pTorrent		( pURL.m_pTorrent ? new CBTInfo( *pURL.m_pTorrent ) : nullptr )
	, m_sAddress		( pURL.m_sAddress )
	, m_pAddress		( pURL.m_pAddress )
	, m_pAddressIPv6	( pURL.m_pAddressIPv6 )
	, m_nPort			( pURL.m_nPort )
	, m_pServerAddress	( pURL.m_pServerAddress )
	, m_nServerPort		( pURL.m_nServerPort )
	, m_sLogin			( pURL.m_sLogin )
	, m_sPassword		( pURL.m_sPassword )
	, m_oBTC			( pURL.m_oBTC )
{
}

CShareazaURL::~CShareazaURL()
{
	delete m_pTorrent;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL clear

void CShareazaURL::Clear()
{
	// CShareazaFile
	m_sName.clear();
	m_nSize					= SIZE_UNKNOWN;
	m_oSHA1.clear();
	m_oTiger.clear();
	m_oMD5.clear();
	m_oED2K.clear();
	m_oBTH.clear();
	m_sURL.clear();
	m_sPath.clear();

	// CShareazaURL
	m_nProtocol				= PROTOCOL_NULL;
	m_nAction				= uriNull;
	delete m_pTorrent;
	m_pTorrent = nullptr;
	m_sAddress.clear();
	m_pAddress.s_addr		= 0;
	RazaSetAddrUnspecified( &m_pAddressIPv6 );
	m_nPort					= 0;
	m_pServerAddress.s_addr = 0;
	RazaSetAddrUnspecified( &m_pIPv6ServerAddress );
	m_nServerPort			= 0;
	m_sLogin.clear();
	m_sPassword.clear();
	m_oBTC.clear();
}

//////////////////////////////////////////////////////////////////////
// Parse URL list

bool CShareazaURL::Parse(const std::wstring& sText, std::list< std::wstring >& pURLs, bool bResolve)
{
	pURLs.clear();

	// Split text to reverse string list
	std::vector< std::wstring > pParts = SplitTokens( sText, L"\n" );
	std::list< std::wstring > oReverse;
	for ( auto it = pParts.rbegin(); it != pParts.rend(); ++it )
	{
		std::wstring sPart = *it;
		sPart.erase( 0, sPart.find_first_not_of( L"\r\n\t ><�" ) );
		sPart.erase( sPart.find_last_not_of( L"\r\n\t ><�" ) + 1 );
		oReverse.push_front( sPart ); // second space is #160
	}

	std::wstring sBuf;
	for ( const std::wstring& sLine : oReverse )
	{
		if ( sLine.empty() )
			// Empty strings breaks URL
			sBuf.clear();
		else
		{
			// Append new line to current URL and parse
			sBuf.insert(  0,  sLine  );
			if ( Parse( sBuf.c_str(), bResolve ) )
			{
				// OK, new URL found
				pURLs.push_back( sBuf );
				sBuf.clear();
			}
		}
	}

	return ! pURLs.empty();
}

//////////////////////////////////////////////////////////////////////
// Parse single URL

bool CShareazaURL::Parse(const wchar_t* pszURL, bool bResolve)
{
	// Parse "good" URL
	if ( ParseRoot( pszURL, bResolve ) )
		return true;
	else
		// Parse "bad" URL
		return ParseRoot( URLDecode( pszURL ).c_str(), bResolve );
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL root parser

bool CShareazaURL::ParseRoot(const wchar_t* pszURL, bool bResolve)
{
	if ( wcsncmp( pszURL, L"http:", 5 ) == 0 )
	{
		return ParseHTTP( SkipSlashes( pszURL, 5 ), bResolve );
	}
	else if (wcsncmp(pszURL, L"https:", 6) == 0)
	{
		return ParseHTTPS(SkipSlashes(pszURL, 6), bResolve);
	}
	else if ( wcsncmp( pszURL, L"ftp:", 4 ) == 0 )
	{
		return ParseFTP( SkipSlashes( pszURL, 4 ), bResolve );
	}
	else if ( wcsncmp( pszURL, L"ftps:", 5 ) == 0 )
	{
		return ParseFTPS( SkipSlashes( pszURL, 5 ), bResolve );
	}
	else if ( RazaStrNICmp( pszURL, L"ed2kftp:", 8 ) == 0 )
	{
		return ParseED2KFTP( SkipSlashes( pszURL, 8 ), bResolve );
	}
	else if ( RazaStrNICmp( pszURL, L"btc:", 4 ) == 0 )
	{
		return ParseBTC( SkipSlashes( pszURL, 4 ), bResolve );
	}
	else if ( RazaStrNICmp( pszURL, L"magnet:", 7 ) == 0 )
	{
		return ParseMagnet( SkipSlashes( pszURL, 7 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"foxy:", 5 ) == 0 )
	{
		pszURL = SkipSlashes( pszURL, 5 );
		if ( RazaStrNICmp( pszURL, L"download?", 9 ) == 0 )			// Original
		{
			return ParseMagnet( pszURL + 9 );
		}
		else if ( RazaStrNICmp( pszURL, L"download/?", 10 ) == 0 )	// "Fixed" by IE
		{
			return ParseMagnet( pszURL + 10 );
		}
	}
	else if (	RazaStrNICmp( pszURL, L"shareaza:", 9 ) == 0 ||
				RazaStrNICmp( pszURL, L"gnutella:", 9 ) == 0 )
	{
		return ParseShareaza( SkipSlashes( pszURL, 9 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"gnet:", 5 ) == 0 )
	{
		return ParseShareaza( SkipSlashes( pszURL, 5 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"ed2k:", 5 ) == 0 )
	{
		return ParseDonkey( SkipSlashes( pszURL, 5 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"mp2p:", 5 ) == 0 )
	{
		return ParsePiolet( SkipSlashes( pszURL, 5 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"gwc:", 4 ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
	{
		return ParseShareaza( pszURL );
	}
	else if ( RazaStrNICmp( pszURL, L"dchub:", 6 ) == 0 )
	{
		return ParseDCHub( SkipSlashes( pszURL, 6 ), bResolve );
	}

	Clear();

	return false;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL HTTP

bool CShareazaURL::ParseHTTP(const wchar_t* pszURL, bool bResolve)
{
	Clear();

	std::wstring strURL = pszURL;

	int32_t nSlash = strURL.find(  L'/'  );

	if ( nSlash >= 0 )
	{
		m_sAddress	= strURL.substr( 0,  nSlash  );
		m_sPath		= strURL.substr( std::min( size_t(  nSlash  ), strURL.size() ) );
	}
	else
	{
		m_sAddress = strURL;
		m_sPath = L"/";
	}

	int32_t nAt = m_sAddress.find(  L'@'  );
	if ( nAt >= 0 ) m_sAddress = m_sAddress.substr( std::min( size_t(  nAt + 1  ), m_sAddress.size() ) );

	if ( m_sAddress.empty() ) return false;

	if ( StartsWith( m_sPath, L"/uri-res/N2R?" ) )
	{
		strURL = m_sPath.substr( std::min( size_t(  13  ), m_sPath.size() ) );
		if ( m_oSHA1.fromUrn( strURL.c_str() ) );
		else if ( m_oTiger.fromUrn( strURL.c_str() ) );
		else if ( m_oED2K.fromUrn( strURL.c_str() ) );
		else if ( m_oBTH.fromUrn( strURL.c_str() ) );
		else if ( m_oBTH.fromUrn< Hashes::base16Encoding >( strURL.c_str() ) );
		else if ( m_oMD5.fromUrn( strURL.c_str() ) );
		else
			return false;

		m_nAction	= uriSource;
	}
	else
	{
		m_nAction	= uriDownload;

		std::wstring sEncoded( m_sPath.substr( std::min( size_t(  m_sPath.rfind(  '/'  ) + 1  ), m_sPath.size() ) ) );
		sEncoded = sEncoded.substr( 0, sEncoded.find_first_of( L"?" ) );
		std::wstring sName( URLDecode( sEncoded.c_str() ) );
		if ( sName.length() )
		{
			m_sName = sName;
		}
	}

	bool bResult = 0;
	sockaddr_in6 pHost = {};
	if ( bResult = IPv6FromString( m_sAddress.c_str(), &pHost ) )
	{
		m_pAddressIPv6 = pHost.sin6_addr;

		if ( pHost.sin6_port )
			m_nPort = ntohs( pHost.sin6_port );
		else
			m_nPort = 80;
	}
	else
	{
		sockaddr_in saHost;

		bResult = Network.Resolve( m_sAddress.c_str(), 80, &saHost, bResolve );

		m_pAddress	= saHost.sin_addr;
		m_nPort		= htons( saHost.sin_port );
	}

	m_sURL = std::format( L"http://{}",  pszURL  );
	m_nProtocol	= PROTOCOL_HTTP;

	return bResult;
}

bool CShareazaURL::ParseHTTPS(const wchar_t* pszURL, bool bResolve)
{
	Clear();

	std::wstring strURL = pszURL;

	int32_t nSlash = strURL.find( L'/' );

	if (nSlash >= 0)
	{
		m_sAddress = strURL.substr( 0, nSlash );
		m_sPath = strURL.substr( std::min( size_t( nSlash ), strURL.size() ) );
	}
	else
	{
		m_sAddress = strURL;
		m_sPath = L"/";
	}

	int32_t nAt = m_sAddress.find( L'@' );
	if (nAt >= 0) m_sAddress = m_sAddress.substr( std::min( size_t( nAt + 1 ), m_sAddress.size() ) );

	if (m_sAddress.empty()) return false;

	if (StartsWith( m_sPath, L"/uri-res/N2R?" ))
	{
		strURL = m_sPath.substr( std::min( size_t( 13 ), m_sPath.size() ) );
		if (m_oSHA1.fromUrn(strURL.c_str()));
		else if (m_oTiger.fromUrn(strURL.c_str()));
		else if (m_oED2K.fromUrn(strURL.c_str()));
		else if (m_oBTH.fromUrn(strURL.c_str()));
		else if (m_oBTH.fromUrn< Hashes::base16Encoding >(strURL.c_str()));
		else if (m_oMD5.fromUrn(strURL.c_str()));
		else
			return false;

		m_nAction = uriSource;
	}
	else
	{
		m_nAction = uriDownload;

		std::wstring sEncoded( m_sPath.substr( std::min( size_t( m_sPath.rfind( '/' ) + 1 ), m_sPath.size() ) ) );
		sEncoded = sEncoded.substr( 0, sEncoded.find_first_of( L"?" ) );
		std::wstring sName( URLDecode( sEncoded.c_str() ) );
		if (sName.length())
		{
			m_sName = sName;
		}
	}

	bool bResult = 0;
	sockaddr_in6 pHost = {};
	if (bResult = IPv6FromString( m_sAddress.c_str(), &pHost))
	{
		m_pAddressIPv6 = pHost.sin6_addr;

		if (pHost.sin6_port)
			m_nPort = ntohs(pHost.sin6_port);
		else
			m_nPort = 443;
	}
	else
	{
		sockaddr_in saHost;

		bResult = Network.Resolve( m_sAddress.c_str(), 443, &saHost, bResolve);

		m_pAddress = saHost.sin_addr;
		m_nPort = htons(saHost.sin_port);
	}

	m_sURL = std::format( L"https://{}",  pszURL );
	m_nProtocol = PROTOCOL_SSL;

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL FTP

bool CShareazaURL::ParseFTPS(const wchar_t* pszURL, bool bResolve)
{
	return ParseFTP( pszURL, bResolve, true );
}

bool CShareazaURL::ParseFTP(const wchar_t* pszURL, bool bResolve, bool bFTPS)
{
	Clear();

	std::wstring strURL = pszURL;

	int32_t nSlash = strURL.find(  L'/'  );

	if ( nSlash >= 0 )
	{
		m_sAddress	= strURL.substr( 0,  nSlash  );
		m_sPath		= strURL.substr( std::min( size_t(  nSlash  ), strURL.size() ) );
	}
	else
	{
		m_sAddress = strURL;
		m_sPath = L"/";
	}

	int32_t nAt = m_sAddress.find(  L'@'  );
	if ( nAt >= 0 )
	{
		m_sLogin = m_sAddress.substr( 0,  nAt  );
		m_sAddress = m_sAddress.substr( std::min( size_t(  nAt + 1  ), m_sAddress.size() ) );

		int32_t nColon = m_sLogin.find(  L':'  );
		if ( nColon >= 0 )
		{
			m_sPassword = m_sLogin.substr( std::min( size_t(  nColon + 1  ), m_sLogin.size() ) );
			m_sLogin = m_sLogin.substr( 0,  nColon  );
		}
	}
	else
	{
		m_sLogin = L"anonymous";
		m_sPassword = L"guest@shareaza.com";
	}

	if ( m_sAddress.empty() || m_sLogin.empty() )
		return false;

	//add fix set name
	int32_t nPos = m_sPath.rfind(  '/'  );
	if ( !m_sName.length() && nPos >= 0 )
	{
		std::wstring sEncoded( m_sPath.substr( std::min( size_t(  nPos + 1  ), m_sPath.size() ) ) );
		sEncoded = sEncoded.substr( 0, sEncoded.find_first_of( L"?" ) );
		std::wstring sName( URLDecode( sEncoded.c_str() ) );
		if ( sName.length() )
		{
			m_sName = sName;
		}
	}

	sockaddr_in saHost;

	bool bResult = Network.Resolve( m_sAddress.c_str(), 21, &saHost, bResolve );

	m_pAddress	= saHost.sin_addr;
	m_nPort		= htons( saHost.sin_port );

	m_sURL = std::format( L"{}://{}", bFTPS ? L"ftps" : L"ftp", pszURL );
	m_nProtocol	= bFTPS ? PROTOCOL_FTPS : PROTOCOL_FTP;
	m_nAction	= uriDownload;

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL ED2KFTP

bool CShareazaURL::ParseED2KFTP(const wchar_t* pszURL, bool bResolve)
{
	Clear();

	std::wstring strURL = pszURL;
	bool bPush = false;

	int32_t nSlash = strURL.find(  L'/'  );
	if ( nSlash < 7 ) return false;

	m_sAddress	= strURL.substr( 0,  nSlash  );
	strURL		= strURL.substr( std::min( size_t(  nSlash + 1  ), strURL.size() ) );

	nSlash = strURL.find(  L'/'  );
	if ( nSlash != 32 ) return false;

	std::wstring strHash	= strURL.substr( 0,  32  );
	strURL			= strURL.substr( std::min( size_t(  33  ), strURL.size() ) );

	if ( !m_oED2K.fromString( strHash.c_str() ) ) return false;

	uint64_t nSize = 0;
	if ( ! RazaParseU64( strURL.c_str(), &nSize ) || nSize == 0 ) return false;
	m_nSize = nSize;

	nSlash = m_sAddress.find(  L'@'  );

	if ( nSlash > 0 )
	{
		strHash = m_sAddress.substr( 0,  nSlash  );
		m_sAddress = m_sAddress.substr( std::min( size_t(  nSlash + 1  ), m_sAddress.size() ) );
		if ( std::swscanf( strHash.c_str(), L"%lu", &m_pAddress.s_addr ) != 1 ) return false;
		bPush = true;
	}

	sockaddr_in saHost;
	bool bResult = Network.Resolve( m_sAddress.c_str(), protocolPorts[ PROTOCOL_ED2K ], &saHost, bResolve );

	if ( bPush )
	{
		m_pServerAddress	= saHost.sin_addr;
		m_nServerPort		= htons( saHost.sin_port );
		m_nPort				= 0;
	}
	else
	{
		m_pAddress	= saHost.sin_addr;
		m_nPort		= htons( saHost.sin_port );
	}

	m_sURL = std::format( L"ed2kftp://{}",  pszURL  );
	m_nProtocol	= PROTOCOL_ED2K;
	m_nAction	= uriDownload;

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL DC

bool CShareazaURL::ParseDCHub(const wchar_t* pszURL, bool bResolve)
{
	Clear();

	std::wstring strURL = pszURL;

	int32_t nSlash = strURL.find(  L'/'  );
	if ( nSlash != -1 )
	{
		m_sAddress	= strURL.substr( 0,  nSlash  );
		strURL		= strURL.substr( std::min( size_t(  nSlash + 1  ), strURL.size() ) );
		strURL.erase( 0, strURL.find_first_not_of( L"/" ) );

		int32_t nAt = m_sAddress.find(  L'@'  );
		if ( nAt >= 0 )
		{
			m_sLogin = URLDecode( m_sAddress.substr( 0,  nAt  ).c_str() );
			m_sAddress = m_sAddress.substr( std::min( size_t(  nAt + 1  ), m_sAddress.size() ) );
		}
	}
	if ( nSlash == -1 || strURL.empty() )
	{
		// Short version - hub address only
		m_sAddress.clear();
		return ParseShareazaHost( pszURL, false, PROTOCOL_DC );
	}

	// Full version - file URL
	int32_t nHash = strURL.find(  L"TTH:"  );
	if ( nHash != -1 )
	{
		std::wstring strHash = strURL.substr( std::min( size_t(  nHash + 4 ), strURL.size() ),  39  );
		strURL = strURL.substr( std::min( size_t(  nHash + 4 + 39  ), strURL.size() ) );

		if ( ! m_oTiger.fromString( strHash.c_str() ) )
			return false;

		uint64_t nSize = 0;
		if ( ( strURL.c_str()[ 0 ] == L'/' && RazaParseU64( strURL.c_str() + 1, &nSize ) ) && nSize != 0 )
			m_nSize = nSize;
	}
	else
	{
		m_sName = URLDecode( strURL.c_str() );
	}

	sockaddr_in saHost = {};
	bool bResult = Network.Resolve( m_sAddress.c_str(), protocolPorts[ PROTOCOL_DC ], &saHost, bResolve );

	m_pServerAddress	= saHost.sin_addr;
	m_nServerPort		= htons( saHost.sin_port );
	m_sURL = std::format( L"dchub://{}",  pszURL  );
	m_nProtocol			= PROTOCOL_DC;
	m_nAction			= uriDownload;

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL BitTorrent connection

bool CShareazaURL::ParseBTC(const wchar_t* pszURL, bool bResolve)
{
	Clear();

	std::wstring strURL = pszURL;

	int32_t nSlash = strURL.find(  L'/'  );
	if ( nSlash < 7 ) return false;

	m_sAddress	= strURL.substr( 0,  nSlash  );
	strURL		= strURL.substr( std::min( size_t(  nSlash + 1  ), strURL.size() ) );

	nSlash = strURL.find(  L'/'  );
	m_oBTC.clear();

	if ( nSlash == 32 )
	{
		std::wstring strGUID	= strURL.substr( 0,  32  );
		m_oBTC.fromString( strGUID.c_str() );
	}
	else if ( nSlash < 0 ) return false;

	strURL = strURL.substr( std::min( size_t(  nSlash + 1  ), strURL.size() ) );

	if ( !m_oBTH.fromString( strURL.c_str() ) ) return false;

	bool bResult = 0;
	sockaddr_in6 pHost = {};
	if ( bResult = IPv6FromString( m_sAddress.c_str(), &pHost ) )
	{
		m_pAddressIPv6 = pHost.sin6_addr;

		if ( pHost.sin6_port )
			m_nPort = ntohs( pHost.sin6_port );
		else
			m_nPort = protocolPorts[ PROTOCOL_BT ];
	}
	else
	{
		sockaddr_in saHost = {};
		bResult = Network.Resolve( m_sAddress.c_str(), protocolPorts[ PROTOCOL_BT ], &saHost, bResolve );

		m_pAddress	= saHost.sin_addr;
		m_nPort		= htons( saHost.sin_port );
	}

	m_sURL = std::format( L"btc://{}",  pszURL  );
	m_nProtocol	= PROTOCOL_BT;
	m_nAction	= uriDownload;

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse "magnet:" URLs

bool CShareazaURL::ParseMagnet(const wchar_t* pszURL)
{
	Clear();

	while ( *pszURL == L'?' ) ++pszURL;	// "magnet:?"

	std::wstring strURL( pszURL );
	CBTInfo* pTorrent = new CBTInfo();

	// TODO: Add multi-file magnets
	uint32_t nMyNumber = (uint32_t)-1;

	for ( strURL += L'&' ; strURL.length() ; )
	{
		std::wstring strPart = strURL.substr( 0, strURL.find_first_of( L"&" ) );
		strURL = strURL.substr( std::min( size_t(  strPart.length() + 1  ), strURL.size() ) );

		int32_t nEquals = strPart.find(  L'='  );
		if ( nEquals < 0 )
			continue;

		std::wstring strKey		= URLDecode( strPart.substr( 0,  nEquals  ).c_str() );
		std::wstring strValue	= URLDecode( strPart.substr( std::min( size_t(  nEquals + 1  ), strPart.size() ) ).c_str() );

		SafeString( strKey );
		SafeString( strValue );

		// Parse numbered keys
		uint32_t nNumber = 0;
		int32_t nDot = strKey.find(  L'.'  );
		if ( nDot > 0 )
		{
			if ( iswdigit( strKey[  nDot + 1  ] ) )
				nNumber = wcstoul( strKey.substr( std::min( size_t(  nDot + 1  ), strKey.size() ) ).c_str(), nullptr, 10 );
			strKey = strKey.substr( 0,  nDot  );
		}
		if ( nMyNumber == (uint32_t)-1 )
			nMyNumber = nNumber;

		if ( strKey.empty() || strValue.empty() )
			continue;

		for ( auto& ch : strKey ) ch = RazaToLower16( ch );

		if ( strKey == L"xt" ||	// "eXact Topic" (URN containing file hash)
			 strKey == L"xs" ||	// "eXact Source" (p2p link)
			 strKey == L"ws" ||	// "Web Seed" HTTP/FTP Seeding (GetRight style), BEP 19
			 strKey == L"as" ||	// "Acceptable Source" (web link to the online file)
			 strKey == L"tr" )	// "TRacker address" (tracker URL for BitTorrent downloads)
		{
			if ( StartsWith( strValue, L"urn:" ) ||
				 StartsWith( strValue, L"sha1:" ) ||
				 StartsWith( strValue, L"bitprint:" ) ||
				 StartsWith( strValue, L"tree:" ) ||
				 StartsWith( strValue, L"md5:" ) ||
				 StartsWith( strValue, L"btih:" ) ||
				 StartsWith( strValue, L"ed2k:" ) )
			{
				if ( nMyNumber == nNumber )
				{
					if ( ! m_oSHA1 )	m_oSHA1.fromUrn( strValue.c_str() );
					if ( ! m_oTiger )	m_oTiger.fromUrn( strValue.c_str() );
					if ( ! m_oMD5 )		m_oMD5.fromUrn( strValue.c_str() );
					if ( ! m_oED2K )	m_oED2K.fromUrn( strValue.c_str() );
					if ( ! m_oBTH )		m_oBTH.fromUrn( strValue.c_str() );
					if ( ! m_oBTH )		m_oBTH.fromUrn< Hashes::base16Encoding >( strValue.c_str() );
				}
			}
			else if ( StartsWith( strValue, L"http://" ) ||
					  StartsWith( strValue, L"http%3A//" ) ||
					  StartsWith( strValue, L"https://" ) ||
					  StartsWith( strValue, L"https%3A//" ) ||
					  StartsWith( strValue, L"udp://" ) ||
					  StartsWith( strValue, L"udp%3A//" ) ||
					  StartsWith( strValue, L"ftp://" ) ||
					  StartsWith( strValue, L"ftp%3A//" ) ||
					  StartsWith( strValue, L"dchub://" ) ||
					  StartsWith( strValue, L"dchub%3A//" ) )
			{
				/* Replace */ for ( size_t rpos = 0; ( rpos = strValue.find(  L" ", rpos ) ) != std::wstring::npos; ) { strValue.replace( rpos, wcslen(  L" " ),  L"%20"  ); rpos += wcslen(  L"%20"  ); };
				/* Replace */ for ( size_t rpos = 0; ( rpos = strValue.find(  L"%3A//", rpos ) ) != std::wstring::npos; ) { strValue.replace( rpos, wcslen(  L"%3A//" ),  L"://"  ); rpos += wcslen(  L"://"  ); };

				if ( strKey == L"xt" )		// "eXact Topic" (URN containing file hash)
				{
					if ( nMyNumber == nNumber )
					{
						if ( m_sURL.length() )
							m_sURL = L"@" + strURL + L", " + m_sURL;
						else
							m_sURL = L"@" + strURL;
					}
				}
				else if( strKey == L"tr" )	// "TRacker address" (tracker URL for BitTorrent downloads)
				{
					// Trackers are common
					pTorrent->SetTracker( strValue );
				}
				else
				{
					if ( nMyNumber == nNumber )
					{
						if ( m_sURL.length() )
							m_sURL = m_sURL + L", " + strValue;
						else
							m_sURL = m_sURL + strValue;
					}
				}
			}
		}
		else if ( strKey == L"dn" )	// "Display Name" (filename)
		{
			if ( nMyNumber == nNumber )
			{
				m_sName = strValue;
			}
		}
		else if ( strKey == L"kt" )	// "Keyword Topic" (key words for search)
		{
			if ( nMyNumber == nNumber )
			{
				m_sName = strValue;
				m_oSHA1.clear();
				m_oTiger.clear();
				m_oED2K.clear();
				m_oMD5.clear();
				m_oBTH.clear();
			}
		}
		else if ( strKey == L"xl" ||	// "eXact Length" (size in bytes)
				  strKey == L"sz" ||	// used by old Shareaza
				  strKey == L"fs" )	// used by Foxy
		{
			if ( nMyNumber == nNumber )
			{
				uint64_t nSize = 0;
				if ( m_nSize == SIZE_UNKNOWN && RazaParseU64( strValue.c_str(), &nSize ) && nSize != 0 )
				{
					m_nSize = nSize;
				}
			}
		}
		else if ( strKey == L"bn" )	// "Bittorrent Node" (BitTorrent node address for DHT bootstrapping)
		{
			// Nodes are common
			pTorrent->SetNode( strValue );
		}
		else if ( RazaStrICmp( strKey.c_str(), L"br" ) == 0 )
		{
			int64_t nBitrate = 0;
			if ( RazaParseI64( strValue.c_str(), &nBitrate ) )
				m_nBitrate = nBitrate;
	}
	}

	if ( m_oBTH && ! m_pTorrent )
	{
		pTorrent->SetTrackerMode( ( pTorrent->GetTrackerCount() > 1 ) ? CBTInfo::tMultiFinding : CBTInfo::tSingle );
		m_pTorrent = pTorrent;
		pTorrent = nullptr;
		m_pTorrent->m_nBitrate		= m_nBitrate;
		m_pTorrent->m_oMD5			= m_oMD5;
		m_pTorrent->m_oBTH			= m_oBTH;
		m_pTorrent->m_oSHA1			= m_oSHA1;
		m_pTorrent->m_oED2K			= m_oED2K;
		m_pTorrent->m_oTiger		= m_oTiger;
		m_pTorrent->m_sName			= m_sName;
		m_pTorrent->m_nSize			= m_nSize;
		LoadDefaultTrackers( *m_pTorrent );
	}
	else
	{
		delete pTorrent;
	}

	if ( HasHash() || m_sURL.length() )
	{
		m_nAction = uriDownload;
		return true;
	}
	else if ( m_sName.length() )
	{
		m_nAction = uriSearch;
		return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse "shareaza:" URLs

bool CShareazaURL::ParseShareaza(const wchar_t* pszURL)
{
	Clear();

	int32_t nIP[4];

	if ( std::swscanf( pszURL, L"%i.%i.%i.%i", &nIP[0], &nIP[1], &nIP[2], &nIP[3] ) == 4 )
	{
		return ParseShareazaHost( pszURL );
	}
	else if ( RazaStrNICmp( pszURL, L"host:", 5 ) == 0 ||
			  RazaStrNICmp( pszURL, L"node:", 5 ) == 0 )
	{
		return ParseShareazaHost( SkipSlashes( pszURL, 5 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"hub:", 4 ) == 0 )
	{
		return ParseShareazaHost( SkipSlashes( pszURL, 4 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"server:", 7 ) == 0 )
	{
		return ParseShareazaHost( SkipSlashes( pszURL, 7 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"browse:", 7 ) == 0 )
	{
		return ParseShareazaHost( SkipSlashes( pszURL, 7 ), true );
	}
	else if ( RazaStrNICmp( pszURL, L"gwc:", 4 ) == 0 )
	{
		return ParseDiscovery( SkipSlashes( pszURL, 4 ), CDiscoveryService::dsWebCache );
	}
	else if ( RazaStrNICmp( pszURL, L"meturl:", 7 ) == 0 )
	{
		return ParseDiscovery( SkipSlashes( pszURL, 7 ), CDiscoveryService::dsServerMet );
	}
	else if ( RazaStrNICmp( pszURL, DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 ||
			  RazaStrNICmp( pszURL, DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
	{
		return ParseDiscovery( pszURL, CDiscoveryService::dsGnutella );
	}
	else if ( RazaStrNICmp( pszURL, L"url:", 4 ) == 0 )
	{
		return Parse( SkipSlashes( pszURL, 4 ) );
	}
	else if ( RazaStrNICmp( pszURL, L"btnode:", 7 ) == 0 )
	{
		if ( ParseShareazaHost( SkipSlashes( pszURL, 7 ), false, PROTOCOL_BT ) )
		{
			m_sAddress = std::format( L"{}:{}",  m_sName.c_str(),  m_nPort  );
			return true;
		}
		return false;
	}
	else if ( RazaStrNICmp( pszURL, L"command:", 8 ) == 0 )
	{
		m_sName = pszURL + 8;
		if ( m_sName.empty() )
			return false;
		m_nAction = uriCommand;
		return true;
	}
	else
	{
		return ParseShareazaFile( pszURL );
	}
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse Shareaza host URL

bool CShareazaURL::ParseShareazaHost(const wchar_t* pszURL, bool bBrowse, PROTOCOLID nProtocol)
{
	m_sName = pszURL;
	m_sName = m_sName.substr( 0, m_sName.find_first_of( L"/\\" ) );
	m_nPort = protocolPorts[ nProtocol ];

	int32_t nPos = m_sName.find(  ':'  );

	if ( nPos >= 0 )
	{
		std::swscanf( m_sName.substr( std::min( size_t(  nPos + 1  ), m_sName.size() ) ).c_str(), L"%hu", &m_nPort );
		m_sName = m_sName.substr( 0,  nPos  );
	}

	int32_t nAt = m_sName.find(  L'@'  );
	if ( nAt >= 0 )
	{
		m_sLogin = URLDecode( m_sName.substr( 0,  nAt  ).c_str() );
		m_sName = m_sName.substr( std::min( size_t(  nAt + 1  ), m_sName.size() ) );
	}

	m_sName.erase( 0, m_sName.find_first_not_of( L" \t\r\n" ) );
	m_sName.erase( m_sName.find_last_not_of( L" \t\r\n" ) + 1 );

	m_nProtocol = nProtocol;
	m_nAction = bBrowse ? uriBrowse : uriHost;

	return m_sName.length();
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse Shareaza file URL

bool CShareazaURL::ParseShareazaFile(const wchar_t* pszURL)
{
	std::wstring strURL( pszURL );

	for ( strURL += '/' ; strURL.length() ; )
	{
		std::wstring strPart = strURL.substr( 0, strURL.find_first_of( L"/|" ) );
		strURL = strURL.substr( std::min( size_t(  strPart.length() + 1  ), strURL.size() ) );

		strPart.erase( 0, strPart.find_first_not_of( L" \t\r\n" ) );
		strPart.erase( strPart.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( strPart.empty() ) continue;

		if ( StartsWith( strPart, L"urn:" ) ||
			 StartsWith( strPart, L"sha1:" ) ||
			 StartsWith( strPart, L"bitprint:" ) ||
			 StartsWith( strPart, L"tree:tiger:" ) ||
			 StartsWith( strPart, L"md5:" ) ||
			 StartsWith( strPart, L"btih:" ) ||
			 StartsWith( strPart, L"ed2k:" ) )
		{
			if ( !m_oSHA1 ) m_oSHA1.fromUrn( strPart.c_str() );
			if ( !m_oTiger ) m_oTiger.fromUrn( strPart.c_str() );
			if ( !m_oMD5 ) m_oMD5.fromUrn( strPart.c_str() );
			if ( !m_oED2K ) m_oED2K.fromUrn( strPart.c_str() );
			if ( !m_oBTH ) m_oBTH.fromUrn( strPart.c_str() );
			if ( !m_oBTH ) m_oBTH.fromUrn< Hashes::base16Encoding >( strPart.c_str() );
		}
		else if ( StartsWith( strPart, L"source:" ) )
		{
			std::wstring strSource = URLDecode( strPart.substr( std::min( size_t(  7  ), strPart.size() ) ).c_str() );
			SafeString( strSource );

			if ( m_sURL.length() ) m_sURL += ',';
			m_sURL += L"http://";
			m_sURL += URLEncode( strSource.c_str() );
			m_sURL += L"/(^name^)";
		}
		else if ( StartsWith( strPart, L"name:" ) ||
				  StartsWith( strPart, L"file:" ) )
		{
			m_sName = URLDecode( strPart.substr( std::min( size_t(  5  ), strPart.size() ) ).c_str() );
			SafeString( m_sName );
		}
		else if ( wcschr( strPart.c_str(), L':' ) == nullptr )
		{
			m_sName = URLDecode( strPart.c_str() );
			SafeString( m_sName );
		}
	}

	if ( m_sURL.length() )
	{
		if ( m_sName.length() )
		{
			/* Replace */ for ( size_t rpos = 0; ( rpos = m_sURL.find(  L"(^name^)", rpos ) ) != std::wstring::npos; ) { m_sURL.replace( rpos, wcslen(  L"(^name^)" ),  URLEncode( m_sName.c_str() )  ); rpos += URLEncode( m_sName.c_str() ).length(); };
			/* Replace */ for ( size_t rpos = 0; ( rpos = m_sURL.find(  L"\\", rpos ) ) != std::wstring::npos; ) { m_sURL.replace( rpos, wcslen(  L"\\" ),  L"/"  ); rpos += wcslen(  L"/"  ); };
		}
		else
		{
			m_sURL.clear();
		}
	}

	if ( HasHash() || m_sURL.length() )
	{
		m_nAction = uriDownload;
		return true;
	}
	else if ( m_sName.length() )
	{
		m_nAction = uriSearch;
		return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse "ed2k:" URLs

bool CShareazaURL::ParseDonkey(const wchar_t* pszURL)
{
	Clear();

	if ( RazaStrNICmp( pszURL, L"|file|", 6 ) == 0 )
	{
		// ed2k://|file|Shareaza1600.exe|789544|3fb626ed1a9f4cb9921107f510148370|/
		// ed2k://|file|Shareaza_2.1.0.0.exe|3304944|A63D221505E99043B7E7308C67F81986|h=XY5VGKFVGJFYWMOAR5XS44YCEPXSL2JZ|/|sources,1.2.3.4:5555|/

		return ParseDonkeyFile( pszURL + 6 );
	}
	else if ( RazaStrNICmp( pszURL, L"|server|", 8 ) == 0 )
	{
		// ed2k://|server|1.2.3.4|4661|/

		return ParseDonkeyServer( pszURL + 8 );
	}
	else if ( RazaStrNICmp( pszURL, L"|meturl|", 8 ) == 0 )
	{
		return ParseDiscovery( pszURL + 8, CDiscoveryService::dsServerMet );
	}
	else if ( RazaStrNICmp( pszURL, L"|serverlist|", 12 ) == 0 )
	{
		return ParseDiscovery( pszURL + 12, CDiscoveryService::dsServerMet );
	}
	else if ( RazaStrNICmp( pszURL, L"|search|", 8 ) == 0 )
	{
		// ed2k://|search|Shareaza|/

		std::wstring sURL( pszURL + 8 );

		int32_t nSep = sURL.find(  L'|'  );
		if ( nSep <= 0 )
			return false;

		m_sName = URLDecode( sURL.substr( std::min( size_t(  0 ), sURL.size() ),  nSep  ).c_str() );
		m_sName.erase( 0, m_sName.find_first_not_of( L" \t\r\n" ) );
		m_sName.erase( m_sName.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( m_sName.empty() )
			return false;

		m_nAction = uriSearch;

		return true;
	}
	else
	{
		return false;
	}
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse eDonkey2000 file URL

static bool PopUrlPart(std::wstring& strURL, std::wstring& strPart)
{
	int32_t nSep = strURL.find( '|' );
	if ( nSep < 0 ) return false;
	strPart = strURL.substr( 0, nSep );
	strURL = strURL.substr( std::min( size_t( nSep + 1 ), strURL.size() ) );
	return true;
}

bool CShareazaURL::ParseDonkeyFile(const wchar_t* pszURL)
{
	std::wstring strURL( pszURL ), strPart;
	int32_t nSep;

	// Name
	if ( ! PopUrlPart( strURL, strPart ) ) return false;

	m_sName = URLDecode( strPart.c_str() );
	SafeString( m_sName );
	if ( m_sName.empty() ) return false;

	// Size
	if ( ! PopUrlPart( strURL, strPart ) ) return false;

	uint64_t nSize = 0;
	if ( ! RazaParseU64( strPart.c_str(), &nSize ) || nSize == 0 ) return false;
	m_nSize = nSize;

	// Hash
	if ( ! PopUrlPart( strURL, strPart ) ) return false;

	m_oED2K.fromString( strPart.c_str() );

	// URL is valid
	m_nAction = uriDownload;

	// AICH hash (h), HTTP source (s) and/or hash set (p)
	nSep = strURL.find(  '|'  );
	if ( nSep < 0 ) return true;
	strPart	= strURL.substr( 0,  nSep  );
	strURL	= strURL.substr( std::min( size_t(  nSep + 1  ), strURL.size() ) );
	while ( strPart != L"/" )
	{

		if ( wcsncmp( strPart.c_str(), L"h=", 2 ) == 0 )
		{
			// AICH hash
			 // theApp.Message(MSG_INFO, L"AICH") );
			 strPart = strPart.substr( std::min( size_t(  2  ), strPart.size() ) );
		}
		else if ( wcsncmp( strPart.c_str(), L"s=", 2 ) == 0 )
		{
			// HTTP source
			// theApp.Message(MSG_INFO, L"HTTP") );
			strPart = strPart.substr( std::min( size_t(  2  ), strPart.size() ) );

			if ( m_sURL.length() ) m_sURL += L", ";
			SafeString( strPart );
			m_sURL += strPart;
		}
		else if ( wcsncmp( strPart.c_str(), L"p=", 2 ) == 0 )
		{
			// Hash set
			// theApp.Message(MSG_INFO, L"hash set") );
			strPart = strPart.substr( std::min( size_t(  2  ), strPart.size() ) );
		}

		// Read in next chunk
		nSep = strURL.find(  '|'  );
		if ( nSep < 0 ) return true;
		strPart	= strURL.substr( 0,  nSep  );
		strURL	= strURL.substr( std::min( size_t(  nSep + 1  ), strURL.size() ) );

	}

	while ( strURL.length() > 8 )
	{
		// Source (Starts with |/|sources,
		nSep = strURL.find(  ','  );
		if ( nSep < 0 ) return true;
		strPart	= strURL.substr( 0,  nSep  );
		strURL	= strURL.substr( std::min( size_t(  nSep + 1  ), strURL.size() ) );

		if ( wcsncmp( strPart.c_str(), L"sources", 7 ) != 0 ) return true;

		nSep = strURL.find(  '|'  );
		if ( nSep < 0 ) return true;
		strPart	= strURL.substr( 0,  nSep  );
		strURL	= strURL.substr( std::min( size_t(  nSep + 1  ), strURL.size() ) );

		// Now we have the source in x.x.x.x:port format.
		std::wstring strEDFTP;
		strEDFTP = std::format( L"ed2kftp://{}/{}/{}/",  strPart.c_str(),  m_oED2K.toString().c_str(),  m_nSize  );
		SafeString( strEDFTP );
		if ( m_sURL.length() ) m_sURL += L", ";
		m_sURL += strEDFTP;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse eDonkey2000 server URL

bool CShareazaURL::ParseDonkeyServer(const wchar_t* pszURL)
{
	const wchar_t* pszPort = wcschr( pszURL, L'|' );
	if ( pszPort == nullptr ) return false;

	if ( std::swscanf( pszPort + 1, L"%hu", &m_nPort ) != 1 ) return false;

	m_sName = pszURL;
	m_sName = m_sName.substr( 0,  static_cast< int32_t >( pszPort - pszURL )  );

	m_sName.erase( 0, m_sName.find_first_not_of( L" \t\r\n" ) );
	m_sName.erase( m_sName.find_last_not_of( L" \t\r\n" ) + 1 );
	if ( m_sName.empty() ) return false;

	m_sAddress = std::format( L"{}:{}",  m_sName.c_str(),  m_nPort  );

	m_nProtocol = PROTOCOL_ED2K;
	m_nAction	= uriHost;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse "mp2p:" URLs

bool CShareazaURL::ParsePiolet(const wchar_t* pszURL)
{
	Clear();

	if ( RazaStrNICmp( pszURL, L"file|", 5 ) == 0 )
	{
		// mp2p://file|Shareaza1600.exe|789544|3fb626ed1a9f4cb9921107f510148370/

		return ParsePioletFile( pszURL + 5 );
	}
	else if ( RazaStrNICmp( pszURL, L"|file|", 6 ) == 0 )
	{
		// mp2p://|file|Shareaza1600.exe|789544|3fb626ed1a9f4cb9921107f510148370/

		return ParsePioletFile( pszURL + 6 );
	}
	else
	{
		return false;
	}
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse Piolet file URL

bool CShareazaURL::ParsePioletFile(const wchar_t* pszURL)
{
	std::wstring strURL( pszURL ), strPart;
	int32_t nSep;

	if ( ! PopUrlPart( strURL, strPart ) ) return false;

	m_sName = URLDecode( strPart.c_str() );
	SafeString( m_sName );
	if ( m_sName.empty() ) return false;

	if ( ! PopUrlPart( strURL, strPart ) ) return false;

	uint64_t nSize = 0;
	if ( ! RazaParseU64( strPart.c_str(), &nSize ) || nSize == 0 ) return false;
	m_nSize = nSize;

	strPart = strURL.substr( 0, strURL.find_first_of( L" |/" ) );
	m_oSHA1.fromString( strPart.c_str() );

	m_nAction = uriDownload;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CShareazaURL parse discovery service URL

bool CShareazaURL::ParseDiscovery(const wchar_t* pszURL, int32_t nType)
{
	if ( wcsncmp( pszURL, L"http://", 7 ) != 0 &&
		 wcsncmp( pszURL, L"https://", 8 ) != 0 &&
		 wcsncmp( pszURL, DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) != 0 &&
		 wcsncmp( pszURL, DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) != 0 &&
		 wcsncmp( pszURL, DSGnutellaTCP, wcslen(DSGnutellaTCP) ) != 0 &&
		 wcsncmp( pszURL, DSGnutella2TCP, wcslen(DSGnutella2TCP) ) != 0 ) return false;

	int32_t nPos;
	std::wstring strURL, strNets, strTemp = pszURL;
	m_nProtocol = PROTOCOL_NULL;

	nPos = strTemp.find(  '?'  );

	if ( nPos >= 0 )
	{
		strURL = strTemp.substr( 0,  nPos  );
		strNets = strTemp.substr( std::min( size_t(  nPos + 1  ), strTemp.size() ) );
	}
	else
		strURL = strTemp;

	if ( StartsWith( strNets, L"nets=" ) )
	{
		bool bG1 = false, bG2 = false;

		if ( StrIStr( strNets.c_str(), L"gnutella2" ) )
		{
			bG2 = true;
			/* Replace */ for ( size_t rpos = 0; ( rpos = strNets.find(  L"gnutella2", rpos ) ) != std::wstring::npos; ) { strNets.replace( rpos, wcslen(  L"gnutella2" ),  L""  ); rpos += wcslen(  L""  ); };
		}

		if ( StrIStr( strNets.c_str(), L"gnutella" ) )
			bG1 = true;

		if ( bG1 && bG2 )
			;
		else if ( bG2 )
		{
			m_nProtocol = PROTOCOL_G2;
		}
		else if ( bG1 )
		{
			m_nProtocol = PROTOCOL_G1;
		}
		else
			return false;
	}

	nPos = strURL.find(  '|'  );
	if ( nPos >= 0 )
		strURL = strURL.substr( 0,  nPos  );

	m_nAction	= uriDiscovery;
	m_sURL		= strURL;
	m_nSize		= nType;

	return true;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaURL query constructor

CQuerySearchPtr CShareazaURL::ToQuery() const
{
	if ( m_nAction != uriDownload && m_nAction != uriSearch )
		return CQuerySearchPtr();

	CQuerySearchPtr pSearch = new CQuerySearch();

	if ( m_sName.length() )
	{
		pSearch->m_sSearch = m_sName;
	}

	if ( m_oSHA1 )
	{
		pSearch->m_oSHA1 = m_oSHA1;
	}

	if ( m_oTiger )
	{
		pSearch->m_oTiger = m_oTiger;
	}

	if ( m_oED2K )
	{
		pSearch->m_oED2K = m_oED2K;
	}

	if ( m_oBTH )
	{
		pSearch->m_oBTH = m_oBTH;
	}

	if ( m_oMD5 )
	{
		pSearch->m_oMD5 = m_oMD5;
	}

	return pSearch;
}
