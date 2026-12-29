#include "StdAfx.h"
#include "Shareaza.h"
#include "BTPacket.h"
#include "CrawlSession.h"
#include "Datagrams.h"
#include "DiscoveryServices.h"
#include "Downloads.h"
#include "G1Neighbour.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "GProfile.h"
#include "Handshakes.h"
#include "HostCache.h"
#include "Library.h"
#include "LocalSearch.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHashMaster.h"
#include "QueryHit.h"
#include "QueryKeys.h"
#include "RouteCache.h"
#include "SearchManager.h"
#include "Transfers.h"
#include "UVLoop.h"

#include "MiniUPnP.h"		// UPnP tier 0 - MiniUPnPc library
// 彻底去 COM 后禁用 tiers 1/2（UPnPNAT / UPnPFinder 依赖 COM），仅保留 MiniUPnPc
#define UPNP_MAX		0	// UPnP max tier number (0 only, tiers 1/2 disabled)

inline bool IsValidDomainSymbol(wchar_t c)
{
	return ( ( c == L'.' ) ||
			 ( c >= L'a' && c <= L'z' ) ||
			 ( c >= L'0' && c <= L'9' ) ||
			 ( c == L'-' ) ||
			 ( c >= L'A' && c <= L'Z' ) );
}

inline bool IsValidDomain(const wchar_t* pszHost)
{
	if ( ! pszHost || ! *pszHost )
		// Empty
		return false;

	int32_t dot = 0;
	for ( const wchar_t* p = pszHost; *p; ++p )
	{
		if ( ! IsValidDomainSymbol( *p ) )
			// Invalid symbol
			return false;

		if ( *p == L'.' )
		{
			if ( dot == 0 )
				// Two dots or starting dot
				return false;
			dot = 0;
		}
		else
		{
			++dot;
			if ( dot > 63 )
				// Too long sub-name
				return false;
		}
	}
	if ( dot == 0 )
		// Ending dot
		return false;

	return true;
}

CNetwork Network;

//////////////////////////////////////////////////////////////////////
// CNetwork construction

CNetwork::CNetwork()
	: NodeRoute				( new CRouteCache() )
	, QueryRoute			( new CRouteCache() )
	, QueryKeys				( new CQueryKeys() )
	, UPnPFinder			( nullptr )
	, m_pHost				()
	, m_pHostIPv6			()
	, m_bAutoConnect		( FALSE )
	, m_bConnected			( false )
	, m_tStartedConnecting	( 0 )
	, m_nUPnPTier			( 0 )
	, m_bUPnPPortsForwarded	( TRI_UNKNOWN )
	, m_tUPnPMap			( 0 )
	, m_bHomeNetworkNAT		( FALSE )
{
	m_pHost.sin_family = AF_INET;
	m_pHostIPv6.sin6_family = AF_INET6;
}

CNetwork::~CNetwork()
{
	delete UPnPFinder;
	delete QueryKeys;
	delete QueryRoute;
	delete NodeRoute;
}

BOOL CNetwork::Init()
{
	// Start Windows Sockets 1.1
	WSADATA wsaData = {};
	for ( int32_t i = 1; i <= 2; i++ )
	{
		if ( WSAStartup( MAKEWORD( 1, 1 ), &wsaData ) )
			return FALSE;
		if ( MAKEWORD( HIBYTE ( wsaData.wVersion ), LOBYTE( wsaData.wVersion ) ) >= MAKEWORD( 1, 1 ) )
			break;
		if ( i == 2 )
			return FALSE;
		Cleanup();
	}

	return TRUE;
}

void CNetwork::Clear()
{
	// Remove port mappings
	DeletePorts();

	delete UPnPFinder;	UPnPFinder = NULL;
	delete QueryKeys;	QueryKeys = NULL;
	delete QueryRoute;	QueryRoute = NULL;
	delete NodeRoute;	NodeRoute = NULL;

	Cleanup();
}

//////////////////////////////////////////////////////////////////////
// CNetwork attributes

BOOL CNetwork::IsSelfIP(const IN_ADDR& nAddress) const
{
	if ( nAddress.s_addr == INADDR_ANY ||
		 nAddress.s_addr == INADDR_NONE )
	{
		return FALSE;
	}
	if ( nAddress.s_addr == m_pHost.sin_addr.s_addr )
	{
		return TRUE;
	}
	if ( nAddress.s_net == 127 )
	{
		return TRUE;
	}

	CQuickLock oHALock( m_pHASection );
	return ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), nAddress.s_addr ) != m_pHostAddresses.end() );
}

BOOL CNetwork::IsSelfIP(const IN6_ADDR& nAddress) const
{
	if ( IN6_IS_ADDR_UNSPECIFIED( &nAddress ) )
		return FALSE;

	if ( IN6_IS_ADDR_LOOPBACK( &nAddress ) )
		return TRUE;

	if ( IN6_ADDR_EQUAL( &nAddress, &m_pHostIPv6.sin6_addr ) )
		return TRUE;

	CQuickLock oHALock( m_pHASection );
	return m_pHostAddressesIPv6.find( nAddress ) != m_pHostAddressesIPv6.end();
}

bool CNetwork::IsAvailable() const
{
	ULONG nSize = 15000;
	std::vector< uint8_t > pBuffer( nSize );

	for ( int i = 0 ; i < 3 ; ++i )
	{
		ULONG nResult = GetAdaptersAddresses( AF_UNSPEC,
			GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
			NULL, (IP_ADAPTER_ADDRESSES*)pBuffer.data(), &nSize );
		if ( nResult == ERROR_BUFFER_OVERFLOW )
		{
			pBuffer.resize( nSize );
			continue;
		}
		if ( nResult != NO_ERROR )
			return false;

		for ( IP_ADAPTER_ADDRESSES* pAdapter = (IP_ADAPTER_ADDRESSES*)pBuffer.data() ;
			pAdapter != NULL ; pAdapter = pAdapter->Next )
		{
			if ( pAdapter->OperStatus == IfOperStatusUp && pAdapter->FirstGatewayAddress != NULL )
				return true;
		}
		return false;
	}

	return false;
}

bool CNetwork::IsConnected() const
{
	return m_bConnected;
}

bool CNetwork::IsListening() const
{
	return ( IsConnected() )
		&& ( m_pHost.sin_addr.S_un.S_addr != 0 )
		&& ( m_pHost.sin_port != 0 )
		&& ( Handshakes.IsValid() )
		&& ( Datagrams.IsValid() );
}


bool CNetwork::IsListeningIPv6() const
{
	return ( IsConnected() )
		&& ( !IN6_IS_ADDR_UNSPECIFIED( &m_pHostIPv6.sin6_addr ) )
		&& ( m_pHostIPv6.sin6_port != 0 )
		&& ( Handshakes.IsValid( true ) )
		&& ( Datagrams.IsValid( true ) );
}

bool CNetwork::IsWellConnected() const
{
	return IsConnected() && ( Neighbours.GetStableCount() != 0 );
}

bool CNetwork::IsStable() const
{
#ifdef LAN_MODE
	return IsListening();
#else // LAN_MODE
	return IsListening() && IsWellConnected();
#endif // LAN_MODE
}

bool CNetwork::IsStableIPv6() const
{
#ifdef LAN_MODE
	return IsListeningIPv6();
#else // LAN_MODE
	return IsListeningIPv6() && IsWellConnected();
#endif // LAN_MODE
}

BOOL CNetwork::IsFirewalled(int32_t nCheck) const
{
#ifdef LAN_MODE
	(void)nCheck ;
	return FALSE;
#else // LAN_MODE
	if ( Settings.Connection.FirewallState == CONNECTION_OPEN )	// CHECK_BOTH, CHECK_TCP, CHECK_UDP, CHECK_TCP6, CHECK_UDP6
		return FALSE;		// We know we are not firewalled on both TCP and UDP
	else if ( nCheck == CHECK_IP )
		return IsFirewalledAddress( &Network.m_pHost.sin_addr ) || IsReserved( &Network.m_pHost.sin_addr );
	else if ( nCheck == CHECK_IP6 )
		return IsFirewalledAddress( &Network.m_pHostIPv6.sin6_addr ) || IsReserved( &Network.m_pHostIPv6.sin6_addr );
	else if ( Settings.Connection.FirewallState == CONNECTION_OPEN_TCPONLY && nCheck == CHECK_TCP )
		return FALSE;		// We know we are not firewalled on TCP port
	else if ( Settings.Connection.FirewallState == CONNECTION_OPEN_UDPONLY && nCheck == CHECK_UDP )
		return FALSE;		// We know we are not firewalled on UDP port
	else if ( Settings.Connection.FirewallState == CONNECTION_AUTO )
	{
		BOOL bTCPOpened = IsStable();
		BOOL bUDPOpened = Datagrams.IsStable();
		BOOL bTCP6Opened = IsStableIPv6();
		BOOL bUDP6Opened = Datagrams.IsStable( true );
		if( nCheck == CHECK_BOTH && bTCPOpened && bUDPOpened )
			return FALSE;	// We know we are not firewalled on both TCP and UDP
		else if ( nCheck == CHECK_TCP && bTCPOpened )
			return FALSE;	// We know we are not firewalled on TCP port
		else if ( nCheck == CHECK_UDP && bUDPOpened )
			return FALSE;	// We know we are not firewalled on UDP port
		else if ( nCheck == CHECK_TCP6 && bTCP6Opened)
			return FALSE;	// We know we are not firewalled on TCP6 port
		else if ( nCheck == CHECK_UDP6 && bUDP6Opened)
			return FALSE;	// We know we are not firewalled on UDP6 port
	}
	return TRUE;			// We know we are firewalled
#endif // LAN_MODE
}

uint32_t CNetwork::GetStableTime() const
{
	return IsStable() ? Handshakes.GetStableTime() : 0;
}

BOOL CNetwork::IsConnectedTo(const IN_ADDR* pAddress) const
{
	return IsSelfIP( *pAddress ) ||
		Handshakes.IsConnectedTo( pAddress ) ||
		Neighbours.Get( *pAddress ) ||
		Transfers.IsConnectedTo( pAddress );
}

BOOL CNetwork::IsConnectedTo(const IN6_ADDR* pAddress) const
{
	return IsSelfIP( *pAddress ) ||
		Handshakes.IsConnectedTo( pAddress ) ||
		Neighbours.Get( *pAddress ) ||
		Transfers.IsConnectedTo( pAddress );
}

BOOL CNetwork::ReadyToTransfer(uint64_t tNow) const
{
	if ( !IsConnected() )
		return FALSE;

	// If a connection isn't needed for transfers, we can start any time
	if ( !Settings.Connection.RequireForTransfers )
		return TRUE;

	// If we have not started connecting, we're not ready to transfer.
	if ( m_tStartedConnecting == 0 )
		return FALSE;

	// We should wait a short time after starting the connection sequence before starting downloads
	if ( Settings.Connection.SlowConnect )
		return ( ( tNow - m_tStartedConnecting ) > 8000ull * 1000000ull );		// 8 seconds for XPsp2 users
	else
		return ( ( tNow - m_tStartedConnecting ) > 4000ull * 1000000ull );		// 4 seconds for others
}

//////////////////////////////////////////////////////////////////////
// CNetwork connection

BOOL CNetwork::Connect(BOOL bAutoConnect)
{
	if ( theApp.m_bClosing )
		return FALSE;

	CRazaSingleLock pLock( &m_pSection, TRUE );

	if ( bAutoConnect )
	{
		m_bAutoConnect = TRUE;
	}

	// If we are already connected exit.
	if ( IsConnected() )
		return TRUE;

	m_tStartedConnecting	= uv_hrtime();
	BeginThread( "Network" );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CNetwork disconnect

void CNetwork::Disconnect()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	if ( !IsConnected() )
		return;

	wprintf( L"\n" );
	wprintf( L"Shutting down Shareaza network core...\n" );

	m_bAutoConnect			= FALSE;
	m_tStartedConnecting	= 0;

	pLock.Unlock();

	CloseThread();
}

//////////////////////////////////////////////////////////////////////
// CNetwork host connection

BOOL CNetwork::ConnectTo(const wchar_t* pszAddress, int32_t nPort, PROTOCOLID nProtocol, BOOL bNoUltraPeer)
{
	if ( nPort <= 0 || nPort > USHRT_MAX )
	{
		nPort = protocolPorts[ ( nProtocol == PROTOCOL_ANY ) ? PROTOCOL_NULL : nProtocol ];
	}

	SOCKADDR_IN6 saHost;
	if ( IPv6FromString( pszAddress, &saHost ) )
	{
		if ( saHost.sin6_port == 0 )
			saHost.sin6_port = htons( nPort );

		// It's IPv6 address
		HostCache.ForProtocol( nProtocol )->AddIPv6( &saHost.sin6_addr, ntohs( saHost.sin6_port ), NULL );

		Neighbours.ConnectTo( saHost.sin6_addr, ntohs( saHost.sin6_port ), nProtocol, FALSE, bNoUltraPeer );
		return TRUE;
	}
	else
	{
		// Try to quick resolve dotted IP address
		SOCKADDR_IN saHost;
		if ( ! Resolve( pszAddress, nPort, &saHost, FALSE ) )
			// Bad address
			return FALSE;

		if ( saHost.sin_addr.s_addr != INADDR_ANY )
		{
			// It's dotted IP address
			HostCache.ForProtocol( nProtocol )->Add( &saHost.sin_addr, ntohs( saHost.sin_port ), NULL );

			Neighbours.ConnectTo( saHost.sin_addr, ntohs( saHost.sin_port ), nProtocol, FALSE, bNoUltraPeer );
			return TRUE;
		}
	}

	return AsyncResolve( pszAddress, (uint16_t)nPort, nProtocol, bNoUltraPeer ? (uint8_t)RESOLVE_CONNECT : (uint8_t)RESOLVE_CONNECT_ULTRAPEER );
}

//////////////////////////////////////////////////////////////////////
// CNetwork local IP acquisition and sending

BOOL CNetwork::AcquireLocalAddress(SOCKET hSocket, bool bPort, const IN_ADDR* pFromAddress, const IN6_ADDR* pFromIPv6Address)
{
	// Ask the socket what it thinks our IP address on this end is
	SOCKADDR_IN pAddress = {};
	int32_t nSockLen = sizeof( pAddress );
	if ( getsockname( hSocket, (SOCKADDR*)&pAddress, &nSockLen ) != 0 )
	{
		SOCKADDR_IN6 pAddress = {};
		nSockLen = sizeof( pAddress );
		if ( getsockname( hSocket, (SOCKADDR*)&pAddress, &nSockLen ) != 0 )
			return FALSE;

		if ( bPort && pAddress.sin6_port )
			return AcquireLocalAddress( pAddress.sin6_addr, ntohs( pAddress.sin6_port ), pFromIPv6Address );
		else
			return AcquireLocalAddress( pAddress.sin6_addr, 0, pFromIPv6Address );
	}
	else
		return AcquireLocalAddress( pAddress.sin_addr, 0, pFromAddress );
}

BOOL CNetwork::AcquireLocalAddress(const wchar_t* pszHeader, uint16_t nPort, const IN_ADDR* pFromAddress, const IN6_ADDR* pFromIPv6Address)
{
	int32_t nIPb1, nIPb2, nIPb3, nIPb4;
	if ( swscanf_s( pszHeader, L"%i.%i.%i.%i", &nIPb1, &nIPb2, &nIPb3, &nIPb4 ) != 4 ||
		nIPb1 < 0 || nIPb1 > 255 ||
		nIPb2 < 0 || nIPb2 > 255 ||
		nIPb3 < 0 || nIPb3 > 255 ||
		nIPb4 < 0 || nIPb4 > 255 )
	{
		SOCKADDR_IN6 pHost;

		if ( IPv6FromString( pszHeader, &pHost ) )
			return AcquireLocalAddress( pHost.sin6_addr, nPort, pFromIPv6Address );
		else
			return FALSE;
	}

	IN_ADDR pAddress;
	pAddress.S_un.S_un_b.s_b1 = (uint8_t)nIPb1;
	pAddress.S_un.S_un_b.s_b2 = (uint8_t)nIPb2;
	pAddress.S_un.S_un_b.s_b3 = (uint8_t)nIPb3;
	pAddress.S_un.S_un_b.s_b4 = (uint8_t)nIPb4;
	return AcquireLocalAddress( pAddress, nPort, pFromAddress );
}

BOOL CNetwork::AcquireLocalAddress(const IN_ADDR& pAddress, uint16_t nPort, const IN_ADDR* pFromAddress)
{
	if ( nPort )
		m_pHost.sin_port = htons( nPort );

	if ( pAddress.s_addr == INADDR_ANY ||
		 pAddress.s_addr == INADDR_NONE )
		return FALSE;

	if ( IsReserved( &pAddress ) )
		return FALSE;

	if ( m_pHost.sin_addr.s_addr != pAddress.s_addr )
	{
		if ( pFromAddress != NULL && ! IsValidAddressFor( pFromAddress, &pAddress ) )
			return FALSE;

		int32_t nNet = GetNetworkLevel( &pAddress );

		if ( nNet == 1 ) // local area network
			m_bHomeNetworkNAT = TRUE;

		if ( nNet >= 3 ) // loopback or reserved
			return FALSE;


		CQuickLock oHALock( m_pHASection );

		// Add new address to address list
		if ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), pAddress.s_addr ) == m_pHostAddresses.end() )
			m_pHostAddresses.push_back( pAddress.s_addr );

		if ( IsFirewalledAddress( &pAddress ) )
			return FALSE;

		// Allow real IP only

		int32_t nMyNet = GetNetworkLevel( &m_pHost.sin_addr );

		if ( nMyNet >= nNet )
		{
			if ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), m_pHost.sin_addr.s_addr ) == m_pHostAddresses.end() )
				m_pHostAddresses.push_back( m_pHost.sin_addr.s_addr );

			m_pHost.sin_addr.s_addr = pAddress.s_addr;
		}
	}

	return TRUE;
}

BOOL CNetwork::AcquireLocalAddress(const IN6_ADDR& pAddress, uint16_t nPort, const IN6_ADDR* pFromAddress)
{

	if ( nPort )
		m_pHostIPv6.sin6_port = htons( nPort );

	int32_t nFromNet = GetNetworkLevel( pFromAddress );
	int32_t nNet = GetNetworkLevel( &pAddress );
	int32_t nMyNet = GetNetworkLevel( &m_pHostIPv6.sin6_addr );

	if ( ! pFromAddress || ( nFromNet < 4 && nFromNet >= nNet ) )
	{
		if ( nNet >= 3 ) // loopback or reserved
			return FALSE;

		CQuickLock oHALock( m_pHASection );

		if ( m_pHostAddressesIPv6.find( pAddress ) == m_pHostAddressesIPv6.end() )
			m_pHostAddressesIPv6.insert( pAddress );

		if ( nMyNet >= nNet )
		{
			if ( m_pHostAddressesIPv6.find( m_pHostIPv6.sin6_addr ) == m_pHostAddressesIPv6.end() )
				m_pHostAddressesIPv6.insert( m_pHostIPv6.sin6_addr );

			m_pHostIPv6.sin6_addr = pAddress;
		}
	}
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CNetwork GGUID generation

void CNetwork::CreateID(Hashes::Guid& oID)
{
	Verify( ShareazaCreateGuid( reinterpret_cast<GUID*>( &oID[ 0 ] ) ) );
	Verify( oID.validate() );
}

//////////////////////////////////////////////////////////////////////
// CNetwork name resolution

BOOL CNetwork::Resolve(const wchar_t* pszHost, int32_t nPort, SOCKADDR_IN* pHost, BOOL bNames)
{
	ZeroMemory( pHost, sizeof(*pHost) );
	pHost->sin_family	= PF_INET;
	pHost->sin_port		= htons( u_short( nPort ) );

	if ( pszHost == NULL || *pszHost == 0 ) return FALSE;

	std::wstring strHost( pszHost );

	int32_t nColon = strHost.find(  ':'  );

	if ( nColon >= 0 )
	{
		if ( swscanf_s( strHost.substr( std::min( size_t(  nColon + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
		{
			pHost->sin_port = htons( u_short( nPort ) );
		}

		strHost = strHost.substr( 0,  nColon  );
	}

	if ( ! IsValidDomain( strHost.c_str() ) )
		return FALSE;

	std::string sHost( AnsiEncode( strHost.c_str() ) );

	uint32_t dwIP = inet_addr( sHost.c_str() );

	if ( dwIP == INADDR_NONE )
	{
		if ( ! bNames ) return TRUE;

		HOSTENT* pLookup = gethostbyname( sHost.c_str() );

		if ( pLookup == NULL ) return FALSE;

		CopyMemory( &pHost->sin_addr, pLookup->h_addr, sizeof pHost->sin_addr );
	}
	else
	{
		CopyMemory( &pHost->sin_addr, &dwIP, sizeof pHost->sin_addr );
	}

	return TRUE;
}

BOOL CNetwork::AsyncResolve(const wchar_t* pszAddress, uint16_t nPort, PROTOCOLID nProtocol, uint8_t nCommand)
{
	if ( ! UVLoop.IsRunning() )
	{
		wprintf( L"Unable to resolve host \"%s\" (no event loop).\n", pszAddress );
		return FALSE;
	}

	wprintf( L"Resolving host \"%s\"...\n", pszAddress );

	ResolveStruct* pResolve = new ResolveStruct;
	pResolve->m_sAddress = pszAddress;
	pResolve->m_nProtocol = nProtocol;
	pResolve->m_nPort = nPort;
	pResolve->m_nCommand = nCommand;
	pResolve->m_bCancelled = false;

	uv_getaddrinfo_t* req = new uv_getaddrinfo_t();
	addrinfo hints = {};
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	const std::string sAddress = AnsiEncode( pszAddress );
	if ( uv_getaddrinfo( UVLoop.GetLoop(), req, OnResolve, sAddress.c_str(), NULL, &hints ) != 0 )
	{
		delete req;
		delete pResolve;
		wprintf( L"Unable to resolve host \"%s\".\n", pszAddress );
		return FALSE;
	}

	{
		CQuickLock pLock( m_pLookupsSection );
		m_pLookups[ req ] = pResolve;
		#ifdef _DEBUG
			 wprintf( L"Network name resolver has %u pending requests.\n", m_pLookups.size() );
		#endif
		req = NULL;		// Ownership handed off to libuv callback
		pResolve = NULL;	// Ownership handed off to the lookup map
	}

	return TRUE;
}

UINT CNetwork::GetResolveCount() const
{
	CQuickLock pLock( m_pLookupsSection );

	return (UINT)m_pLookups.size();
}

void CNetwork::ClearResolve()
{
	CQuickLock pLock( m_pLookupsSection );

	for ( auto it = m_pLookups.begin(); it != m_pLookups.end(); )
	{
		uv_getaddrinfo_t* req = it->first;
		ResolveStruct* pResolve = it->second;
		pResolve->m_bCancelled = true;

		if ( uv_cancel( reinterpret_cast< uv_req_t* >( req ) ) == 0 )
		{
			// Callback will not be invoked for a successfully cancelled request.
			it = m_pLookups.erase( it );
			delete req;
			delete pResolve;
		}
		else
		{
			// Completion is already queued; OnResolve will release both objects
			// and skip HandleResolved because m_bCancelled is set.
			++it;
		}
	}
}

BOOL CNetwork::IsValidAddressFor(const IN_ADDR* pForAddress, const IN_ADDR* pAddress) const
{
	assert( pForAddress && pAddress );

	if ( pForAddress == NULL || pAddress == NULL )
		return FALSE;

	if ( pForAddress->s_net == 127 && pAddress->s_net == 127 ) // Loopback
		return TRUE;

	if ( IsReserved( pAddress ) )
		return FALSE;

	if ( ! IsLocalAreaNetwork( pAddress ) ) // This internet address valid for all
		return TRUE;

	// Here pAddress is home or LAN

	if ( pForAddress->s_net == 127 ) // For loopback valid all
		return TRUE;
	
	if ( ! IsLocalAreaNetwork( pForAddress ) ) // pForAddress is internet address and pAddress in not
		return FALSE;

	if ( IsHomeNetwork( pForAddress ) ) // For home network host valid all
		return TRUE;
	
	// Here pForAddress is local area network

	if ( m_bHomeNetworkNAT &&
		 IsHomeNetwork( pAddress ) )
		return FALSE;
		
	// pForAddress and pAddress in local area network 
	return TRUE;
}

BOOL CNetwork::IsValidAddressFor(const IN6_ADDR* pForAddress, const IN6_ADDR* pAddress) const
{
	if ( pForAddress == NULL || pAddress == NULL )
		return FALSE;

	if ( IN6_IS_ADDR_UNSPECIFIED( pForAddress ) && ! IN6_IS_ADDR_GLOBAL( pAddress ) )
		return FALSE;

	if ( GetNetworkLevel( pForAddress ) < GetNetworkLevel( pAddress ) )
		return FALSE;

	return TRUE;
}

int32_t CNetwork::GetNetworkLevel( const IN_ADDR* pAddress ) const
{
	if ( pAddress == NULL )
		return 5; // null

	if ( pAddress->s_net == 127 ) 
		return 3; // loopback

	if ( IsReserved( pAddress ) )
		return 4; // reserved

	if ( IsHomeNetwork( pAddress ) )
		return 2; // home network

	if ( IsLocalAreaNetwork( pAddress ) )
		return 1; // local area network

	return 0; // internet
}

int32_t CNetwork::GetNetworkLevel( const IN6_ADDR* pAddress ) const
{
	if ( pAddress == NULL )
		return 5; // null

	if ( IN6_IS_ADDR_LOOPBACK( pAddress ) ) 
		return 3; // loopback

	if ( IsReserved( pAddress ) )
		return 4; // reserved

	if ( IN6_IS_ADDR_LINKLOCAL( pAddress ) )
		return 2; // home network

	if ( IN6_IS_ADDR_SITELOCAL( pAddress ) )
		return 1; // local area network

	return 0; // internet
}

IN_ADDR CNetwork::GetMyAddressFor( const IN_ADDR* pAddress ) const
{
	IN_ADDR nMyHomeAddress = { 0 };
	IN_ADDR nMyLanAddress = { 0 };
	IN_ADDR nMyInternetAddress = { 0 };


	int32_t nNet = GetNetworkLevel( pAddress );

	if ( nNet <= 1 && IsSelfIP( *pAddress ) )
		nNet++;

	if ( nNet == 3 ) // loopback
	{
		IN_ADDR nMyAddress = { 0 };
		nMyAddress.S_un.S_addr = 0x0100007f; // 127.0.0.1 (loopback)
		return nMyAddress;
	}

	switch ( GetNetworkLevel( &m_pHost.sin_addr ) )
	{
	case 2:
		if ( nNet == 2 ) // For home network host
			return m_pHost.sin_addr; // Our home address
		else
			nMyHomeAddress = m_pHost.sin_addr;
	break;
	case 1:
		if ( nNet == 1 ) // For Local Area Network host
			return m_pHost.sin_addr; // Our LAN address
		else
			nMyLanAddress = m_pHost.sin_addr;
	break;
	case 0:
		if ( nNet == 0 || nNet >= 4 ) // For null, reserved or internet host
			return m_pHost.sin_addr; // Our internet address
		else
			nMyInternetAddress = m_pHost.sin_addr;
	break;
	}

	for ( ULONG nAddress : m_pHostAddresses )
	{
		
		IN_ADDR nMyAddress = { 0 };
		nMyAddress.s_addr = nAddress;
		
		if ( m_pHost.sin_addr.s_addr == nMyAddress.s_addr )
			continue;

		switch ( GetNetworkLevel( &nMyAddress ) )
		{
		case 2:
			if ( nNet == 2 ) // For home network host
				return nMyAddress; // Our home address
			else
				nMyHomeAddress = nMyAddress;
		break;
		case 1:
			if ( nNet == 1 ) // For Local Area Network host
				return nMyAddress; // Our LAN address
			else
				nMyLanAddress = nMyAddress;
		break;
		case 0:
			if ( nNet == 0 || nNet >= 4 ) // For null, reserved or internet host
				return nMyAddress; // Our internet address
			else
				nMyInternetAddress = nMyAddress;
		break;
		}
	}

	if ( nNet == 2 && // For home host
		 nMyLanAddress.S_un.S_addr ) // It can not be that we do not know our home address, but we know the LAN address.
		return nMyLanAddress;
	
	if ( nNet == 1 &&  // For Local Area Network host
		 nMyHomeAddress.S_un.S_addr ) // Perhaps we are connected to a local network without a home router.
		return nMyHomeAddress;
	
	// By default we give our internet address or zero net.
	return nMyInternetAddress;
}

IN6_ADDR CNetwork::GetMyAddressFor( const IN6_ADDR* pAddress ) const
{
	IN6_ADDR nMyHomeAddress = {};
	IN6_ADDR nMyLanAddress = {};
	IN6_ADDR nMyInternetAddress = {};


	int32_t nNet = GetNetworkLevel( pAddress );

	if ( nNet <= 1 && IsSelfIP( *pAddress ) )
		nNet++;

	if ( nNet == 3 ) // loopback
		return in6addr_loopback;

	switch ( GetNetworkLevel( &m_pHostIPv6.sin6_addr ) )
	{
	case 2:
		if ( nNet == 2 ) // For home network host
			return m_pHostIPv6.sin6_addr; // Our home address
		else
			nMyHomeAddress = m_pHostIPv6.sin6_addr;
	break;
	case 1:
		if ( nNet == 1 ) // For Local Area Network host
			return m_pHostIPv6.sin6_addr; // Our LAN address
		else
			nMyLanAddress = m_pHostIPv6.sin6_addr;
	break;
	case 0:
		if ( nNet == 0 || nNet >= 4 ) // For null, reserved or internet host
			return m_pHostIPv6.sin6_addr; // Our internet address
		else
			nMyInternetAddress = m_pHostIPv6.sin6_addr;
	break;
	}

	for (  ipv6_set::const_iterator pos = m_pHostAddressesIPv6.begin(); pos != m_pHostAddressesIPv6.end(); pos++ )
	{
		
		IN6_ADDR nMyAddress = *pos;
		
		if ( IN6_ADDR_EQUAL( &m_pHostIPv6.sin6_addr, &nMyAddress ) )
			continue;

		switch ( GetNetworkLevel( &nMyAddress ) )
		{
		case 2:
			if ( nNet == 2 ) // For home network host
				return nMyAddress; // Our home address
			else
				nMyHomeAddress = nMyAddress;
		break;
		case 1:
			if ( nNet == 1 ) // For Local Area Network host
				return nMyAddress; // Our LAN address
			else
				nMyLanAddress = nMyAddress;
		break;
		case 0:
			if ( nNet == 0 || nNet >= 4 ) // For null, reserved or internet host
				return nMyAddress; // Our internet address
			else
				nMyInternetAddress = nMyAddress;
		break;
		}
	}

	if ( nNet == 2 && // For home host
		 !IN6_IS_ADDR_UNSPECIFIED( &nMyLanAddress ) ) // It can not be that we do not know our home address, but we know the LAN address.
		return nMyLanAddress;
	
	if ( nNet == 1 &&  // For Local Area Network host
		 !IN6_IS_ADDR_UNSPECIFIED( &nMyHomeAddress ) ) // Perhaps we are connected to a local network without a home router.
		return nMyHomeAddress;
	
	// By default we give our internet address or zero net.
	return nMyInternetAddress;
}

BOOL CNetwork::IsHomeNetwork(const IN_ADDR* pAddress) const
{
	if ( ! IsLocalAreaNetwork( pAddress ) )
		return FALSE;

	if ( ( pAddress->S_un.S_addr & 0xFFFF ) == 0xFEA9 ) // 169.254.0.0/16
		return TRUE;	

	// Take an IP address table
	char mib[ sizeof(MIB_IPADDRTABLE) + 32 * sizeof(MIB_IPADDRROW) ];
	ULONG nSize = sizeof(mib);
	PMIB_IPADDRTABLE ipAddr = (PMIB_IPADDRTABLE)mib;

	if ( GetIpAddrTable( ipAddr, &nSize, TRUE ) == NO_ERROR )
	{
		uint32_t nCount = ipAddr->dwNumEntries;
		for ( uint32_t nIf = 0 ; nIf < nCount ; nIf++ )
		{
			uint32_t dwAddr = ipAddr->table[ nIf ].dwAddr;
			uint32_t dwMask = ipAddr->table[ nIf ].dwMask;
			
			if ( dwAddr == 0x0100007f || dwAddr == 0x0 ) // loopback or 0.0.0.0
				continue; 
			
			IN_ADDR nMyAddress = { 0 };
			nMyAddress.S_un.S_addr = dwAddr;
			
			if ( ! IsLocalAreaNetwork( &nMyAddress ) ) 
				continue;
			
			if ( ( dwAddr & dwMask ) == ( pAddress->S_un.S_addr & dwMask ) ) // We check that the address in the same subnet
			{
				MIB_IFROW ifRow = {};
				ifRow.dwIndex = ipAddr->table[ nIf ].dwIndex;
				// Check interface
				if ( GetIfEntry( &ifRow ) != NO_ERROR || ifRow.dwAdminStatus != MIB_IF_ADMIN_STATUS_UP )
					continue;

				return TRUE;
			}
		}
	}
	return FALSE;
}

BOOL CNetwork::IsLocalAreaNetwork(const IN_ADDR* pAddress) const
{
	if ( ( pAddress->S_un.S_addr & 0xFFFF ) == 0xA8C0 )	// 192.168.0.0/16
		return TRUE;
	if ( ( pAddress->S_un.S_addr & 0xFFFF ) == 0xFEA9 )	// 169.254.0.0/16
		return TRUE;
	if ( ( pAddress->S_un.S_addr & 0xF0FF ) == 0x10AC )	// 172.16.0.0/12
		return TRUE;
	if ( ( pAddress->S_un.S_addr & 0xFF ) == 0x0A )		// 10.0.0.0/8
		return TRUE;
	return FALSE;
}

// CNetwork firewalled address checking

BOOL CNetwork::IsFirewalledAddress(const IN_ADDR* pAddress, BOOL bIncludeSelf, BOOL bIgnoreLocalIP) const
{
	if ( ! pAddress )
		return TRUE;
	if ( ! pAddress->S_un.S_addr )						// 0.0.0.0
		return TRUE;
	if ( bIncludeSelf && IsSelfIP( *pAddress ) )
		return TRUE;
#ifdef LAN_MODE
	if ( IsLocalAreaNetwork( pAddress ) )
		return FALSE;
	return TRUE;
#else // LAN_MODE
	if ( ! bIgnoreLocalIP )
		return FALSE;
	if ( IsLocalAreaNetwork( pAddress ) )
		return TRUE;
	if ( ( pAddress->S_un.S_addr & 0xFF ) == 0x7F )		// 127.0.0.0/8
		return TRUE;
	return FALSE;
#endif // LAN_MODE
}

BOOL CNetwork::IsFirewalledAddress(const IN6_ADDR* pAddress, BOOL bIncludeSelf, BOOL bIgnoreLocalIP) const
{
	if ( ! pAddress )
		return TRUE;
	if ( IN6_IS_ADDR_UNSPECIFIED( pAddress ) )
		return TRUE;
	if ( bIncludeSelf && IsSelfIP( *pAddress ) )
		return TRUE;
	if ( ! bIgnoreLocalIP )
		return FALSE;
	if ( IN6_IS_ADDR_LINKLOCAL( pAddress ) )
		return TRUE;
	if ( IN6_IS_ADDR_SITELOCAL( pAddress ) )
		return TRUE;
	if ( IN6_IS_ADDR_LOOPBACK( pAddress ) )
		return TRUE;

	return FALSE;
}

// Get external incoming port (in host byte order)

uint16_t CNetwork::GetPort() const
{
	return m_pHost.sin_port ? ntohs( m_pHost.sin_port ) : (uint16_t)Settings.Connection.InPort;
}

// Returns TRUE if the IP address is reserved.
// Private addresses are treated as reserved when Connection.IgnoreLocalIP = TRUE.
// The code is based on nmap code and updated according to
// http://www.cymru.com/Documents/bogon-bn-nonagg.txt
// and http://www.iana.org/assignments/ipv4-address-space

BOOL CNetwork::IsReserved(const IN_ADDR* pAddress) const
{
	char *ip = (char*)&(pAddress->s_addr);
	uint8_t i1 = ip[ 0 ], i2 = ip[ 1 ], i3 = ip[ 2 ], i4 = ip[ 3 ];

	switch ( i1 )
	{
		case 0:         // 000/8 is IANA reserved
		case 6:         // USA Army ISC
		case 7:         // used for BGP protocol
		case 55:        // misc. USA Armed forces
		case 127:       // 127/8 is reserved for loopback
			return TRUE;
		default:
			break;
	}

	// 192.0.2.0/24 is reserved for documentation and examples
	// 192.88.99.0/24 is used as 6to4 Relay anycast prefix by RFC3068
	if ( i1 == 192 )
	{
		if ( i2 == 0 && i3 == 2 ) return TRUE;
		if ( i2 == 88 && i3 == 99 ) return TRUE;
	}

	// 198.18.0.0/15 is used for benchmark tests by RFC2544
	if ( i1 == 198 && i2 == 18 && i3 >= 1 && i3 <= 64 ) return TRUE;

	// 204.152.64.0/23 is some Sun proprietary clustering thing
	if ( i1 == 204 && i2 == 152 && ( i3 == 64 || i3 == 65 ) )
		return TRUE;

	// 224-239/8 is all multicast stuff
	// 240-255/8 is IANA reserved
	if ( i1 >= 224 ) return TRUE;

	// 255.255.255.255, we already tested for i1
	if ( i2 == 255 && i3 == 255 && i4 == 255 ) return TRUE;

	return FALSE;
}

BOOL CNetwork::IsReserved(const IN6_ADDR* pAddress) const
{
	if ( IN6_IS_ADDR_UNSPECIFIED( pAddress ) ) return TRUE;
	if ( IN6_IS_ADDR_MULTICAST( pAddress ) ) return TRUE;
	if ( IN6_IS_ADDR_LOOPBACK( pAddress ) ) return TRUE;
	return FALSE;
}

uint16_t CNetwork::RandomPort() const
{
	return GetRandomNum( uint16_t(10000), uint16_t(60000) );
}

//////////////////////////////////////////////////////////////////////
// CNetwork thread run

bool CNetwork::PreRun()
{
	CQuickLock oLock( m_pSection );

	// Begin network startup
	wprintf( L"Starting Shareaza network core...\n" );

	// Act like server application
	SetThreadExecutionState( ES_SYSTEM_REQUIRED | ES_CONTINUOUS );

	m_bConnected = true;

	// Get host name
	gethostname( ( m_sHostName.resize( std::max( size_t( 255 ), m_sHostName.size() ) ), &m_sHostName[0] ), 255 );
	m_sHostName.resize( strlen( m_sHostName.c_str() ) );

	// Get all IPs
	if ( hostent* h = gethostbyname( m_sHostName.c_str() ) )
	{
		for ( char** p = h->h_addr_list ; p && *p ; p++ )
		{
			AcquireLocalAddress( *(IN_ADDR*)*p );
		}
	}

	if ( Settings.Connection.InPort == 0 ) // random port
		Settings.Connection.InPort = Network.RandomPort();

	Resolve( Settings.Connection.InHost.c_str(), Settings.Connection.InPort, &m_pHost );

	if ( /*IsFirewalled()*/Settings.Connection.FirewallState == CONNECTION_FIREWALLED ) // Temp disable
		wprintf( L"Firewalled, not listening for incoming connections.\n" );

	SOCKADDR_IN pOutgoing;

	if ( Resolve( Settings.Connection.OutHost.c_str(), 0, &pOutgoing ) )
	{
		wprintf( L"Outgoing connections will be from %s port %i.\n", WideFromAscii( inet_ntoa( pOutgoing.sin_addr  ) ).c_str(), htons( pOutgoing.sin_port ) );
	}
	else if ( Settings.Connection.OutHost.length() )
	{
		wprintf( L"Can't resolve %s for outgoing connections. Outgoing connections will use the default interface.\n", Settings.Connection.OutHost.c_str() );
	}

	// Map ports using NAT UPnP and Control Point UPnP methods and acquire external IP on success
	MapPorts();

	return true;
}

void CNetwork::OnRun()
{
	bool bListen = false;

	if ( PreRun() )
	{
		while ( IsThreadEnabled() )
		{
			Doze( 100 );

			if ( ! theApp.m_bLive )
			{
				Sleep( 0 );
				continue;
			}

			if ( UPnPFinder && UPnPFinder->IsAsyncFindRunning() )
			{
				Sleep( 0 );
				continue;
			}

			uint64_t tNow = uv_hrtime();
			if ( Settings.Connection.EnableUPnP )
			{
				if ( m_bUPnPPortsForwarded == TRI_FALSE )
				{
					// Try another UPnP tier
					if ( m_nUPnPTier < UPNP_MAX )
					{
						++m_nUPnPTier;
						delete UPnPFinder;	UPnPFinder = NULL;
						MapPorts();
						continue;
					}
				}

				// Refresh UPnP port mappings
				if ( tNow > m_tUPnPMap + (uint64_t)Settings.Connection.UPnPRefreshTime * 1000000ull )
				{
					MapPorts();
					continue;
				}
			}

			CRazaSingleLock oLock( &m_pSection, FALSE );
			if ( oLock.Lock( 100 ) )
			{
				if ( ! bListen )
				{
					if ( ! Handshakes.Listen() || ! Datagrams.Listen() )
					{
						Datagrams.Disconnect();
						Handshakes.Disconnect();

						DeletePorts();

						// Change port to random
						Settings.Connection.InPort = Network.RandomPort();

						oLock.Unlock();

						Sleep( 1000 );

						continue;
					}

					bListen = true;

					Neighbours.Connect();

					NodeRoute->SetDuration( Settings.Gnutella.RouteCache );
					QueryRoute->SetDuration( Settings.Gnutella.RouteCache );

					Neighbours.IsG2HubCapable( FALSE, TRUE );
					Neighbours.IsG1UltrapeerCapable( FALSE, TRUE );
				}

				DiscoveryServices.Execute();
				Datagrams.OnRun();
				SearchManager.OnRun();
				QueryHashMaster.Build();
				CrawlSession.OnRun();

				oLock.Unlock();
			}
			else if ( ! bListen )
				continue;

			Neighbours.OnRun();

			RunJobs();

			HostCache.PruneOldHosts();	// Every minute
		}
	}

	PostRun();
}

void CNetwork::PostRun()
{
	CQuickLock oLock( m_pSection );

	m_bConnected = false;

	Neighbours.Close();
	Handshakes.Disconnect();

	Neighbours.Close();
	Datagrams.Disconnect();

	NodeRoute->Clear();
	QueryRoute->Clear();

	ClearResolve();

	ClearJobs();

	DiscoveryServices.Stop();

	if ( m_bUPnPPortsForwarded == TRI_FALSE )
	{
		m_nUPnPTier = 0;
	}
	DeletePorts();
	delete UPnPFinder;	UPnPFinder = NULL;

	CQuickLock oHALock( m_pHASection );
	m_pHostAddresses.clear();

	// Act like regular application
	SetThreadExecutionState( ES_CONTINUOUS );

	wprintf( L"Disconnected from the network.\n" );
	wprintf( L"\n" );
}

//////////////////////////////////////////////////////////////////////
// CNetwork resolve callback

void CNetwork::OnResolve(uv_getaddrinfo_t* req, int status, addrinfo* res)
{
	ResolveStruct* pRaw = NULL;
	{
		CQuickLock pLock( Network.m_pLookupsSection );
		auto it = Network.m_pLookups.find( req );
		if ( it != Network.m_pLookups.end() )
		{
			pRaw = it->second;
			Network.m_pLookups.erase( it );
		}
		#ifdef _DEBUG
			 wprintf( L"Network name resolver has %u pending requests.\n", Network.m_pLookups.size() );
		#endif
	}

	ResolveStruct* pResolve = pRaw;

	IN_ADDR nAddress = {};
	bool bSuccess = ( status == 0 && res != NULL && res->ai_family == AF_INET );
	if ( bSuccess )
		nAddress = reinterpret_cast< sockaddr_in* >( res->ai_addr )->sin_addr;

	if ( res )
		uv_freeaddrinfo( res );
	delete req;

	if ( pResolve && ! pResolve->m_bCancelled )
		Network.HandleResolved( pResolve, bSuccess ? &nAddress : NULL );
	delete pResolve;
}

void CNetwork::HandleResolved(const ResolveStruct* pResolve, const IN_ADDR* pAddress)
{
	if ( ! pResolve )
		return;

	if ( pAddress )
	{
		switch ( pResolve->m_nCommand )
		{
		case RESOLVE_ONLY:
			HostCache.OnResolve( pResolve->m_nProtocol, pResolve->m_sAddress.c_str(), pAddress, pResolve->m_nPort );
			break;

		case RESOLVE_CONNECT_ULTRAPEER:
		case RESOLVE_CONNECT:
			HostCache.OnResolve( pResolve->m_nProtocol, pResolve->m_sAddress.c_str(), pAddress, pResolve->m_nPort );
			Neighbours.ConnectTo( *pAddress, pResolve->m_nPort, pResolve->m_nProtocol, FALSE, ( pResolve->m_nCommand == RESOLVE_CONNECT ) );
			break;

		case RESOLVE_DISCOVERY:
			DiscoveryServices.OnResolve( pResolve->m_nProtocol, pResolve->m_sAddress.c_str(), pAddress, pResolve->m_nPort );
			break;

		default:
			;
		}
	}
	else
	{
		wprintf( L"Unable to resolve host \"%s\".\n", pResolve->m_sAddress.c_str() );

		switch ( pResolve->m_nCommand )
		{
		case RESOLVE_ONLY:
			break;

		case RESOLVE_CONNECT_ULTRAPEER:
		case RESOLVE_CONNECT:
			HostCache.OnResolve( pResolve->m_nProtocol, pResolve->m_sAddress.c_str() );
			break;

		case RESOLVE_DISCOVERY:
			DiscoveryServices.OnResolve( pResolve->m_nProtocol, pResolve->m_sAddress.c_str() );
			break;

		default:
			;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CNetwork get node route

BOOL CNetwork::GetNodeRoute(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour, SOCKADDR_IN* pEndpoint)
{
	if ( validAndEqual( oGUID, Hashes::Guid( MyProfile.oGUID ) ) ) return FALSE;

	if ( NodeRoute->Lookup( oGUID, ppNeighbour, pEndpoint ) ) return TRUE;
	if ( ppNeighbour == NULL ) return FALSE;

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CNeighbour* pNeighbour = entry.second;

		if ( validAndEqual( pNeighbour->m_oGUID, oGUID ) )
		{
			*ppNeighbour = pNeighbour;
			return TRUE;
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CNetwork route generic packets

BOOL CNetwork::RoutePacket(CG2Packet* pPacket)
{
	Hashes::Guid oGUID;

	if ( ! pPacket->GetTo( oGUID ) || validAndEqual( oGUID, Hashes::Guid( MyProfile.oGUID ) ) ) return FALSE;

	CNeighbour* pOrigin = NULL;
	SOCKADDR_IN pEndpoint;

	if ( GetNodeRoute( oGUID, &pOrigin, &pEndpoint ) )
	{
		if ( pOrigin != NULL )
		{
			if ( pOrigin->m_nProtocol == PROTOCOL_G1 &&
				 pPacket->IsType( G2_PACKET_PUSH ) )
			{
				CG1Neighbour* pG1 = (CG1Neighbour*)pOrigin;
				pPacket->SkipCompound();
				pG1->SendG2Push( oGUID, pPacket );
			}
			else
			{
				pOrigin->Send( pPacket, FALSE, TRUE );
			}
		}
		else
		{
			Datagrams.Send( &pEndpoint, pPacket, FALSE );
		}

	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CNetwork send a push request

BOOL CNetwork::SendPush(const Hashes::Guid& oGUID, uint32_t nIndex)
{
	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 250 ) ) return TRUE;

	if ( ! IsListening() ) return FALSE;

	Hashes::Guid oGUID2 = oGUID;
	SOCKADDR_IN pEndpoint;
	CNeighbour* pOrigin;
	int32_t nCount = 0;

	while ( GetNodeRoute( oGUID2, &pOrigin, &pEndpoint ) )
	{
		if ( pOrigin != NULL && pOrigin->m_nProtocol == PROTOCOL_G1 )
		{
			CG1Packet* pPacket = CG1Packet::New( G1_PACKET_PUSH,
				Settings.Gnutella1.MaximumTTL - 1 );

			pPacket->Write( oGUID );
			pPacket->WriteLongLE( nIndex );
			pPacket->WriteLongLE( m_pHost.sin_addr.S_un.S_addr );
			pPacket->WriteShortLE( htons( m_pHost.sin_port ) );

			pOrigin->Send( pPacket );
		}
		else
		{
			CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PUSH, TRUE );

			pPacket->WritePacket( G2_PACKET_TO, 16 );
			pPacket->Write( oGUID );

			pPacket->WriteByte( 0 );
			pPacket->WriteLongLE( m_pHost.sin_addr.S_un.S_addr );
			pPacket->WriteShortBE( htons( m_pHost.sin_port ) );
			pPacket->Write( &m_pHostIPv6.sin6_addr, sizeof( IN6_ADDR ) );
			pPacket->WriteShortBE( htons( m_pHostIPv6.sin6_port ) );

			if ( pOrigin != NULL )
			{
				pOrigin->Send( pPacket );
			}
			else
			{
				Datagrams.Send( &pEndpoint, pPacket );
			}
		}

		oGUID2[15] ++;
		nCount++;
	}

	return nCount > 0;
}

//////////////////////////////////////////////////////////////////////
// CNetwork hit routing

BOOL CNetwork::RouteHits(CQueryHit* pHits, CPacket* pPacket)
{
	SOCKADDR_IN pEndpoint;
	CNeighbour* pOrigin;

	if ( ! QueryRoute->Lookup( pHits->m_oSearchID, &pOrigin, &pEndpoint ) ) return FALSE;

	BOOL bWrapped = FALSE;

	if ( pPacket->m_nProtocol == PROTOCOL_G1 )
	{
		CG1Packet* pG1 = (CG1Packet*)pPacket;
		if ( ! pG1->Hop() ) return FALSE;
	}
	else if ( pPacket->m_nProtocol == PROTOCOL_G2 )
	{
		CG2Packet* pG2 = (CG2Packet*)pPacket;

		if ( pG2->IsType( G2_PACKET_HIT ) && pG2->m_nLength > 17 )
		{
			uint8_t* pHops = pG2->m_pBuffer + pG2->m_nLength - 17;
			if ( *pHops > Settings.Gnutella1.MaximumTTL ) return FALSE;
			(*pHops) ++;
		}
		else if ( pG2->IsType( G2_PACKET_HIT_WRAP ) )
		{
			if ( ! pG2->SeekToWrapped() ) return FALSE;
			GNUTELLAPACKET* pG1 = (GNUTELLAPACKET*)( pPacket->m_pBuffer + pPacket->m_nPosition );
			if ( pG1->m_nTTL == 0 ) return FALSE;
			pG1->m_nTTL --;
			pG1->m_nHops ++;
			bWrapped = TRUE;
		}
	}

	if ( pOrigin != NULL )
	{
		if ( pOrigin->m_nProtocol == pPacket->m_nProtocol )
		{
			pOrigin->Send( pPacket, FALSE, FALSE );	// Dont buffer
		}
		else if ( pOrigin->m_nProtocol == PROTOCOL_G1 && pPacket->m_nProtocol == PROTOCOL_G2 )
		{
			if ( ! bWrapped ) return FALSE;
			pPacket = CG1Packet::New( (GNUTELLAPACKET*)( pPacket->m_pBuffer + pPacket->m_nPosition ) );
			pOrigin->Send( pPacket, TRUE, TRUE );
		}
		else if ( pOrigin->m_nProtocol == PROTOCOL_G2 && pPacket->m_nProtocol == PROTOCOL_G1 )
		{
			pPacket = CG2Packet::New( G2_PACKET_HIT_WRAP, (CG1Packet*)pPacket );
			pOrigin->Send( pPacket, TRUE, FALSE );	// Dont buffer
		}
		else
		{
			// Should not happen either (logic flaw)
			return FALSE;
		}
	}
	else if ( pPacket->m_nProtocol == PROTOCOL_G2 )
	{
		if ( IsSelfIP( pEndpoint.sin_addr ) ) return FALSE;
		Datagrams.Send( &pEndpoint, pPacket, FALSE );
	}
	else
	{
		if ( IsSelfIP( pEndpoint.sin_addr ) ) return FALSE;
		pPacket = CG2Packet::New( G2_PACKET_HIT_WRAP, (CG1Packet*)pPacket );
		Datagrams.Send( &pEndpoint, pPacket, TRUE );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CNetwork common handler functions

BOOL CNetwork::OnPush(const Hashes::Guid& oGUID, CConnection* pConnection)
{
	if ( Downloads.OnPush( oGUID, pConnection ) )
		return TRUE;

	return FALSE;
}

void CNetwork::OnQuerySearch(CLocalSearch* pSearch)
{
	CQuickLock oLock( m_pJobSection );

	// TODO: Add overload protection code

	m_oJobs.push_back( CJob( CJob::Search, pSearch ) );
}

void CNetwork::OnQueryHits(CQueryHit* pHits)
{
	CQuickLock oLock( m_pJobSection );

	// TODO: Add overload protection code

	m_oJobs.push_back( CJob( CJob::Hit, pHits ) );
}

void CNetwork::RunJobs()
{
	// Spend here no more than 250 ms at once
	uint64_t nStop = uv_hrtime() + 250ull * 1000000ull;

	CRazaSingleLock oJobLock( &m_pJobSection, TRUE );

	while ( ! m_oJobs.empty() && uv_hrtime() < nStop )
	{
		CJob oJob = m_oJobs.front();
		m_oJobs.pop_front();
		oJobLock.Unlock();

		bool bKeep = true;
		CRazaSingleLock oNetworkLock( &m_pSection, FALSE );
		if ( oNetworkLock.Lock( 250 ) )
		{
			switch ( oJob.GetType() )
			{
			case CJob::Hit:
				bKeep = ProcessQueryHits( oJob );
				break;

			case CJob::Search:
				bKeep = ProcessQuerySearch( oJob );
				break;

			default:
				;
			}
			oNetworkLock.Unlock();
		}

		oJobLock.Lock();
		if ( bKeep )
		{
			// Go to next iteration
			m_oJobs.push_back( oJob );
		}
	}
}

void CNetwork::ClearJobs()
{
	CQuickLock oLock( m_pJobSection );

	while ( ! m_oJobs.empty() )
	{
		CJob oJob = m_oJobs.front();
		m_oJobs.pop_front();

		switch ( oJob.GetType() )
		{
		case CJob::Search:
			delete (CLocalSearch*)oJob.GetData();
			break;

		case CJob::Hit:
			((CQueryHit*)oJob.GetData())->Delete();
			break;

		default:
			assert( FALSE );
		}
	}
}

bool CNetwork::ProcessQuerySearch(CNetwork::CJob& oJob)
{
	CLocalSearch* pSearch = (CLocalSearch*)oJob.GetData();

	switch( oJob.GetStage() )
	{
	case 0:
		// 搜索监视窗口已删除，直接进入下一步
		oJob.Next();
		break;

	case 1:
		// Downloads search
		if ( pSearch->Execute( -1, true, false ) )
		{
			oJob.Next();
		}
		break;

	case 2:
		// Library search
		if ( pSearch->Execute( -1, false, true ) )
		{
			oJob.Next();
		}
		break;
	}

	if ( oJob.GetStage() == 3 )
	{
		// Clean-up
		delete pSearch;

		return false;
	}

	return true;
}

bool CNetwork::ProcessQueryHits(CNetwork::CJob& oJob)
{
	CQueryHit* pHits = (CQueryHit*)oJob.GetData();

	switch( oJob.GetStage() )
	{
	case 0:
		// Update downloads
		if ( Downloads.OnQueryHits( pHits ) )
		{
			oJob.Next();
		}
		break;

	case 1:
		// Update library files alternate sources
		if ( Library.OnQueryHits( pHits ) )
		{
			oJob.Next();
		}
		break;

	case 2:
		oJob.Next();
		break;
	}

	if ( oJob.GetStage() == 3 )
	{
		// Clean-up
		pHits->Delete();

		return false;
	}

	return true;
}

SOCKET CNetwork::AcceptSocket(SOCKET hSocket, SOCKADDR_IN* addr, LPCONDITIONPROC lpfnCondition, DWORD_PTR dwCallbackData)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		int32_t len = sizeof( SOCKADDR_IN );
		return WSAAccept( hSocket, (SOCKADDR*)addr, &len, lpfnCondition, dwCallbackData );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return INVALID_SOCKET;
	}
}

SOCKET CNetwork::AcceptSocket(SOCKET hSocket, SOCKADDR_IN6* addr, LPCONDITIONPROC lpfnCondition, DWORD_PTR dwCallbackData)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		int32_t len = sizeof( SOCKADDR_IN6 );
		return WSAAccept( hSocket, (SOCKADDR*)addr, &len, lpfnCondition, dwCallbackData );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return INVALID_SOCKET;
	}
}

void CNetwork::CloseSocket(SOCKET& hSocket, const bool bForce)
{
	if ( hSocket != INVALID_SOCKET )
	{
		__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
		{
			// Detach any libuv readiness watcher before the socket handle is released.
			UVWakeup.Unwatch( hSocket );

			if ( bForce )
			{
				const LINGER ls = { 1, 0 };
				setsockopt( hSocket, SOL_SOCKET, SO_LINGER, (char*)&ls, sizeof( ls ) );
			}
			else
			{
				shutdown( hSocket, SD_BOTH );
			}
			closesocket( hSocket );
		}
		__except( EXCEPTION_EXECUTE_HANDLER )
		{
		}
		hSocket = INVALID_SOCKET;
	}
}

int32_t CNetwork::SSLSend(SSL *s, const char* buf, int32_t len)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return SSL_write(s, buf, len);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return -1;
	}
}


int32_t CNetwork::Send(SOCKET s, const char* buf, int32_t len)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return send( s, buf, len, 0 );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

int32_t CNetwork::SendTo(SOCKET s, const char* buf, int32_t len, const SOCKADDR_IN* pTo)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return sendto( s, buf, len, 0, (const SOCKADDR*)pTo, sizeof( SOCKADDR_IN ) );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

int32_t CNetwork::SendTo(SOCKET s, const char* buf, int32_t len, const SOCKADDR_IN6* pTo)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return sendto( s, buf, len, 0, (const SOCKADDR*)pTo, sizeof( SOCKADDR_IN6 ) );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

int32_t CNetwork::Recv(SOCKET s, char* buf, int32_t len)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return recv( s, buf, len, 0 );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

int32_t CNetwork::SSLRecv(SSL* s, char* buf, int32_t len)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		return SSL_read(s, buf, len);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return -1;
	}
}


int32_t CNetwork::RecvFrom(SOCKET s, char* buf, int32_t len, SOCKADDR_IN* pFrom)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		int32_t nFromLen = sizeof( SOCKADDR_IN );
		return recvfrom( s, buf, len, 0, (SOCKADDR*)pFrom, &nFromLen );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

int32_t CNetwork::RecvFrom(SOCKET s, char* buf, int32_t len, SOCKADDR_IN6* pFrom)
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		int32_t nFromLen = sizeof( SOCKADDR_IN6 );
		return recvfrom( s, buf, len, 0, (SOCKADDR*)pFrom, &nFromLen );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return -1;
	}
}

void CNetwork::Cleanup()
{
	__try	// Fix against stupid firewalls like (iS3 Anti-Spyware or Norman Virus Control)
	{
		WSACleanup();
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
	}
}

void CNetwork::MapPorts()
{
	m_tUPnPMap = uv_hrtime();

	if ( ! Settings.Connection.EnableUPnP )
		return;

	m_bUPnPPortsForwarded = TRI_UNKNOWN;

	if ( ! UPnPFinder )
	{
		if ( m_nUPnPTier > UPNP_MAX )
			m_nUPnPTier = 0;

		switch ( m_nUPnPTier )
		{
		case 0:
			delete UPnPFinder;
			UPnPFinder = new CMiniUPnP();
			break;
		// tiers 1/2 已禁用（依赖 COM 的 UPnPNAT / UPnPFinder）
		}
	}

	if ( UPnPFinder )
	{
		wprintf( L"Trying to setup port mappings (tier %u)...\n", m_nUPnPTier );
		UPnPFinder->StartDiscovery();
	}
}

void CNetwork::DeletePorts()
{
	if ( UPnPFinder )
		UPnPFinder->StopAsyncFind();

	if ( UPnPFinder && Settings.Connection.DeleteUPnPPorts )
		UPnPFinder->DeletePorts();

	m_bUPnPPortsForwarded = TRI_UNKNOWN;
	m_tUPnPMap = 0;
}

void CNetwork::OnMapSuccess()
{
	wprintf( L"UPnP port mapping succeeded (tier %u).\n", m_nUPnPTier );

	m_bUPnPPortsForwarded = TRI_TRUE;
	m_tUPnPMap = uv_hrtime();
}

void CNetwork::OnMapFailed()
{
	wprintf( L"UPnP port mapping failed (tier %u).\n", m_nUPnPTier );

	m_bUPnPPortsForwarded = TRI_FALSE;
	m_tUPnPMap = uv_hrtime();
}
