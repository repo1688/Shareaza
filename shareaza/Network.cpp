#include "StdAfx.h"
#include "Shareaza.h"
#include "Security.h"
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
	, m_bAutoConnect		( false )
	, m_bConnected			( false )
	, m_tStartedConnecting	( 0 )
	, m_nUPnPTier			( 0 )
	, m_bUPnPPortsForwarded	( TRI_UNKNOWN )
	, m_tUPnPMap			( 0 )
	, m_bHomeNetworkNAT		( false )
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

bool CNetwork::Init()
{
	// libuv initializes the sockets subsystem on demand; no Winsock startup needed.
	return true;
}

void CNetwork::Clear()
{
	// Remove port mappings
	DeletePorts();

	delete UPnPFinder;	UPnPFinder = nullptr;
	delete QueryKeys;	QueryKeys = nullptr;
	delete QueryRoute;	QueryRoute = nullptr;
	delete NodeRoute;	NodeRoute = nullptr;

	Cleanup();
}

//////////////////////////////////////////////////////////////////////
// CNetwork attributes

bool CNetwork::IsSelfIP(const in_addr& nAddress) const
{
	if ( nAddress.s_addr == INADDR_ANY ||
		 nAddress.s_addr == INADDR_NONE )
	{
		return false;
	}
	if ( nAddress.s_addr == m_pHost.sin_addr.s_addr )
	{
		return true;
	}
	if ( RazaIpv4Octet( nAddress, 1 ) == 127 )
	{
		return true;
	}

	std::lock_guard< decltype(m_pHASection) > oHALock( m_pHASection );
	return ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), nAddress.s_addr ) != m_pHostAddresses.end() );
}

bool CNetwork::IsSelfIP(const in6_addr& nAddress) const
{
	if ( IN6_IS_ADDR_UNSPECIFIED( &nAddress ) )
		return false;

	if ( IN6_IS_ADDR_LOOPBACK( &nAddress ) )
		return true;

	if ( IN6_ARE_ADDR_EQUAL( &nAddress, &m_pHostIPv6.sin6_addr ) )
		return true;

	std::lock_guard< decltype(m_pHASection) > oHALock( m_pHASection );
	return m_pHostAddressesIPv6.find( nAddress ) != m_pHostAddressesIPv6.end();
}

bool CNetwork::IsAvailable() const
{
	// uv_interface_addresses enumerates adapters on both platforms; non-internal
	// routable addresses indicate network availability.
	int nCount = 0;
	uv_interface_address_t* pAddresses = nullptr;
	if ( uv_interface_addresses( &pAddresses, &nCount ) != 0 || pAddresses == nullptr )
		return false;
	bool bAvailable = false;
	for ( int i = 0 ; i < nCount ; ++i )
	{
		const uv_interface_address_t& oAddr = pAddresses[ i ];
		if ( oAddr.is_internal ) continue;
		if ( RazaInterfaceFamily( oAddr ) == AF_INET )
		{
			const uint32_t nIp = oAddr.address.address4.sin_addr.s_addr;
			if ( nIp != 0 && nIp != htonl( INADDR_LOOPBACK ) )
			{
				bAvailable = true;
				break;
			}
		}
		else if ( RazaInterfaceFamily( oAddr ) == AF_INET6 )
		{
			if ( ! IN6_IS_ADDR_LOOPBACK( &oAddr.address.address6.sin6_addr ) &&
				 ! IN6_IS_ADDR_UNSPECIFIED( &oAddr.address.address6.sin6_addr ) )
			{
				bAvailable = true;
				break;
			}
		}
	}
	uv_free_interface_addresses( pAddresses, nCount );
	return bAvailable;
}


bool CNetwork::IsConnected() const
{
	return m_bConnected;
}

bool CNetwork::IsListening() const
{
	return ( IsConnected() )
		&& ( m_pHost.sin_addr.s_addr != 0 )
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

bool CNetwork::IsFirewalled(int32_t nCheck) const
{
#ifdef LAN_MODE
	(void)nCheck ;
	return false;
#else // LAN_MODE
	if ( Settings.Connection.FirewallState == CONNECTION_OPEN )	// CHECK_BOTH, CHECK_TCP, CHECK_UDP, CHECK_TCP6, CHECK_UDP6
		return false;		// We know we are not firewalled on both TCP and UDP
	else if ( nCheck == CHECK_IP )
		return IsFirewalledAddress( &Network.m_pHost.sin_addr ) || IsReserved( &Network.m_pHost.sin_addr );
	else if ( nCheck == CHECK_IP6 )
		return IsFirewalledAddress( &Network.m_pHostIPv6.sin6_addr ) || IsReserved( &Network.m_pHostIPv6.sin6_addr );
	else if ( Settings.Connection.FirewallState == CONNECTION_OPEN_TCPONLY && nCheck == CHECK_TCP )
		return false;		// We know we are not firewalled on TCP port
	else if ( Settings.Connection.FirewallState == CONNECTION_OPEN_UDPONLY && nCheck == CHECK_UDP )
		return false;		// We know we are not firewalled on UDP port
	else if ( Settings.Connection.FirewallState == CONNECTION_AUTO )
	{
		bool bTCPOpened = IsStable();
		bool bUDPOpened = Datagrams.IsStable();
		bool bTCP6Opened = IsStableIPv6();
		bool bUDP6Opened = Datagrams.IsStable( true );
		if( nCheck == CHECK_BOTH && bTCPOpened && bUDPOpened )
			return false;	// We know we are not firewalled on both TCP and UDP
		else if ( nCheck == CHECK_TCP && bTCPOpened )
			return false;	// We know we are not firewalled on TCP port
		else if ( nCheck == CHECK_UDP && bUDPOpened )
			return false;	// We know we are not firewalled on UDP port
		else if ( nCheck == CHECK_TCP6 && bTCP6Opened)
			return false;	// We know we are not firewalled on TCP6 port
		else if ( nCheck == CHECK_UDP6 && bUDP6Opened)
			return false;	// We know we are not firewalled on UDP6 port
	}
	return true;			// We know we are firewalled
#endif // LAN_MODE
}

uint32_t CNetwork::GetStableTime() const
{
	return IsStable() ? Handshakes.GetStableTime() : 0;
}

bool CNetwork::IsConnectedTo(const in_addr* pAddress) const
{
	return IsSelfIP( *pAddress ) ||
		Handshakes.IsConnectedTo( pAddress ) ||
		Neighbours.Get( *pAddress ) ||
		Transfers.IsConnectedTo( pAddress );
}

bool CNetwork::IsConnectedTo(const in6_addr* pAddress) const
{
	return IsSelfIP( *pAddress ) ||
		Handshakes.IsConnectedTo( pAddress ) ||
		Neighbours.Get( *pAddress ) ||
		Transfers.IsConnectedTo( pAddress );
}

bool CNetwork::ReadyToTransfer(uint64_t tNow) const
{
	if ( !IsConnected() )
		return false;

	// If a connection isn't needed for transfers, we can start any time
	if ( !Settings.Connection.RequireForTransfers )
		return true;

	// If we have not started connecting, we're not ready to transfer.
	if ( m_tStartedConnecting == 0 )
		return false;

	// We should wait a short time after starting the connection sequence before starting downloads
	if ( Settings.Connection.SlowConnect )
		return ( ( tNow - m_tStartedConnecting ) > 8000ull * 1000000ull );		// 8 seconds for XPsp2 users
	else
		return ( ( tNow - m_tStartedConnecting ) > 4000ull * 1000000ull );		// 4 seconds for others
}

//////////////////////////////////////////////////////////////////////
// CNetwork connection

bool CNetwork::Connect(bool bAutoConnect)
{
	if ( theApp.m_bClosing )
		return false;

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	if ( bAutoConnect )
	{
		m_bAutoConnect = true;
	}

	// If we are already connected exit.
	if ( IsConnected() )
		return true;

	m_tStartedConnecting	= uv_hrtime();
	BeginThread( "Network" );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CNetwork disconnect

void CNetwork::Disconnect()
{
	wprintf( L"Shutting down Shareaza network core...\n" );

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds( 2000 ) ) )
	{
		// 退出期间网络线程可能长时间持有 m_pSection；有界等待线程结束，
		// 避免主退出序列无限阻塞导致门禁 90s 超时强杀。
		CloseThread();
		return;
	}

	if ( !IsConnected() )
		return;

	m_bAutoConnect			= false;
	m_tStartedConnecting	= 0;

	pLock.unlock();

	CloseThread();
}

//////////////////////////////////////////////////////////////////////
// CNetwork host connection

bool CNetwork::ConnectTo(const wchar_t* pszAddress, int32_t nPort, PROTOCOLID nProtocol, bool bNoUltraPeer)
{
	if ( nPort <= 0 || nPort > USHRT_MAX )
	{
		nPort = protocolPorts[ ( nProtocol == PROTOCOL_ANY ) ? PROTOCOL_NULL : nProtocol ];
	}

	sockaddr_in6 saHost;
	if ( IPv6FromString( pszAddress, &saHost ) )
	{
		if ( saHost.sin6_port == 0 )
			saHost.sin6_port = htons( nPort );

		// It's IPv6 address
		HostCache.ForProtocol( nProtocol )->AddIPv6( &saHost.sin6_addr, ntohs( saHost.sin6_port ), nullptr );

		Neighbours.ConnectTo( saHost.sin6_addr, ntohs( saHost.sin6_port ), nProtocol, false, bNoUltraPeer );
		return true;
	}
	else
	{
		// Try to quick resolve dotted IP address
		sockaddr_in saHost;
		if ( ! Resolve( pszAddress, nPort, &saHost, false ) )
			// Bad address
			return false;

		if ( saHost.sin_addr.s_addr != INADDR_ANY )
		{
			// It's dotted IP address
			HostCache.ForProtocol( nProtocol )->Add( &saHost.sin_addr, ntohs( saHost.sin_port ), nullptr );

			Neighbours.ConnectTo( saHost.sin_addr, ntohs( saHost.sin_port ), nProtocol, false, bNoUltraPeer );
			return true;
		}
	}

	return AsyncResolve( pszAddress, (uint16_t)nPort, nProtocol, bNoUltraPeer ? (uint8_t)RESOLVE_CONNECT : (uint8_t)RESOLVE_CONNECT_ULTRAPEER );
}

//////////////////////////////////////////////////////////////////////
// CNetwork local IP acquisition and sending

bool CNetwork::AcquireLocalAddress(uv_os_sock_t hSocket, bool bPort, const in_addr* pFromAddress, const in6_addr* pFromIPv6Address)
{
	// Ask the socket what it thinks our IP address on this end is
	sockaddr_in pAddress = {};
	RazaSockLen nSockLen = sizeof( pAddress );
	if ( getsockname( hSocket, (sockaddr*)&pAddress, &nSockLen ) != 0 )
	{
		sockaddr_in6 pAddress = {};
		nSockLen = sizeof( pAddress );
		if ( getsockname( hSocket, (sockaddr*)&pAddress, &nSockLen ) != 0 )
			return false;

		if ( bPort && pAddress.sin6_port )
			return AcquireLocalAddress( pAddress.sin6_addr, ntohs( pAddress.sin6_port ), pFromIPv6Address );
		else
			return AcquireLocalAddress( pAddress.sin6_addr, 0, pFromIPv6Address );
	}
	else
		return AcquireLocalAddress( pAddress.sin_addr, 0, pFromAddress );
}

bool CNetwork::AcquireLocalAddress(const wchar_t* pszHeader, uint16_t nPort, const in_addr* pFromAddress, const in6_addr* pFromIPv6Address)
{
	int32_t nIPb1, nIPb2, nIPb3, nIPb4;
	if ( std::swscanf( pszHeader, L"%i.%i.%i.%i", &nIPb1, &nIPb2, &nIPb3, &nIPb4 ) != 4 ||
		nIPb1 < 0 || nIPb1 > 255 ||
		nIPb2 < 0 || nIPb2 > 255 ||
		nIPb3 < 0 || nIPb3 > 255 ||
		nIPb4 < 0 || nIPb4 > 255 )
	{
		sockaddr_in6 pHost;

		if ( IPv6FromString( pszHeader, &pHost ) )
			return AcquireLocalAddress( pHost.sin6_addr, nPort, pFromIPv6Address );
		else
			return false;
	}

	in_addr pAddress;
	RazaSetIpv4Octet( pAddress, 1, static_cast<uint8_t>( (uint8_t)nIPb1 ) );
	RazaSetIpv4Octet( pAddress, 2, static_cast<uint8_t>( (uint8_t)nIPb2 ) );
	RazaSetIpv4Octet( pAddress, 3, static_cast<uint8_t>( (uint8_t)nIPb3 ) );
	RazaSetIpv4Octet( pAddress, 4, static_cast<uint8_t>( (uint8_t)nIPb4 ) );
	return AcquireLocalAddress( pAddress, nPort, pFromAddress );
}

bool CNetwork::AcquireLocalAddress(const in_addr& pAddress, uint16_t nPort, const in_addr* pFromAddress)
{
	if ( nPort )
		m_pHost.sin_port = htons( nPort );

	if ( pAddress.s_addr == INADDR_ANY ||
		 pAddress.s_addr == INADDR_NONE )
		return false;

	if ( IsReserved( &pAddress ) )
		return false;

	if ( m_pHost.sin_addr.s_addr != pAddress.s_addr )
	{
		if ( pFromAddress != nullptr && ! IsValidAddressFor( pFromAddress, &pAddress ) )
			return false;

		int32_t nNet = GetNetworkLevel( &pAddress );

		if ( nNet == 1 ) // local area network
			m_bHomeNetworkNAT = true;

		if ( nNet >= 3 ) // loopback or reserved
			return false;

		std::lock_guard< decltype(m_pHASection) > oHALock( m_pHASection );

		// Add new address to address list
		if ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), pAddress.s_addr ) == m_pHostAddresses.end() )
			m_pHostAddresses.push_back( pAddress.s_addr );

		if ( IsFirewalledAddress( &pAddress ) )
			return false;

		// Allow real IP only

		int32_t nMyNet = GetNetworkLevel( &m_pHost.sin_addr );

		if ( nMyNet >= nNet )
		{
			if ( std::find( m_pHostAddresses.begin(), m_pHostAddresses.end(), m_pHost.sin_addr.s_addr ) == m_pHostAddresses.end() )
				m_pHostAddresses.push_back( m_pHost.sin_addr.s_addr );

			m_pHost.sin_addr.s_addr = pAddress.s_addr;
		}
	}

	return true;
}

bool CNetwork::AcquireLocalAddress(const in6_addr& pAddress, uint16_t nPort, const in6_addr* pFromAddress)
{

	if ( nPort )
		m_pHostIPv6.sin6_port = htons( nPort );

	int32_t nFromNet = GetNetworkLevel( pFromAddress );
	int32_t nNet = GetNetworkLevel( &pAddress );
	int32_t nMyNet = GetNetworkLevel( &m_pHostIPv6.sin6_addr );

	if ( ! pFromAddress || ( nFromNet < 4 && nFromNet >= nNet ) )
	{
		if ( nNet >= 3 ) // loopback or reserved
			return false;

		std::lock_guard< decltype(m_pHASection) > oHALock( m_pHASection );

		if ( m_pHostAddressesIPv6.find( pAddress ) == m_pHostAddressesIPv6.end() )
			m_pHostAddressesIPv6.insert( pAddress );

		if ( nMyNet >= nNet )
		{
			if ( m_pHostAddressesIPv6.find( m_pHostIPv6.sin6_addr ) == m_pHostAddressesIPv6.end() )
				m_pHostAddressesIPv6.insert( m_pHostIPv6.sin6_addr );

			m_pHostIPv6.sin6_addr = pAddress;
		}
	}
	return true;
}

//////////////////////////////////////////////////////////////////////
// CNetwork GGUID generation

void CNetwork::CreateID(Hashes::Guid& oID)
{
	Verify( ShareazaCreateGuid( &oID[ 0 ] ) );
	Verify( oID.validate() );
}

//////////////////////////////////////////////////////////////////////
// CNetwork name resolution

bool CNetwork::Resolve(const wchar_t* pszHost, int32_t nPort, sockaddr_in* pHost, bool bNames)
{
	std::memset( pHost, 0,  sizeof(*pHost) );
	pHost->sin_family	= PF_INET;
	pHost->sin_port		= htons( u_short( nPort ) );

	if ( pszHost == nullptr || *pszHost == 0 ) return false;

	std::wstring strHost( pszHost );

	int32_t nColon = strHost.find(  ':'  );

	if ( nColon >= 0 )
	{
		if ( std::swscanf( strHost.substr( std::min( size_t(  nColon + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
		{
			pHost->sin_port = htons( u_short( nPort ) );
		}

		strHost = strHost.substr( 0,  nColon  );
	}

	if ( ! IsValidDomain( strHost.c_str() ) )
		return false;

	std::string sHost( AnsiEncode( strHost.c_str() ) );

	uint32_t dwIP = inet_addr( sHost.c_str() );

	if ( dwIP == INADDR_NONE )
	{
		if ( ! bNames ) return true;

		hostent* pLookup = gethostbyname( sHost.c_str() );

		if ( pLookup == nullptr ) return false;

		std::memcpy( &pHost->sin_addr, pLookup->h_addr, sizeof pHost->sin_addr );
	}
	else
	{
		std::memcpy( &pHost->sin_addr, &dwIP, sizeof pHost->sin_addr );
	}

	return true;
}

bool CNetwork::AsyncResolve(const wchar_t* pszAddress, uint16_t nPort, PROTOCOLID nProtocol, uint8_t nCommand)
{
	if ( ! UVLoop.IsRunning() )
	{
		return false;
	}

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
	if ( uv_getaddrinfo( UVLoop.GetLoop(), req, OnResolve, sAddress.c_str(), nullptr, &hints ) != 0 )
	{
		delete req;
		delete pResolve;
		return false;
	}

	{
		std::lock_guard< decltype(m_pLookupsSection) > pLock( m_pLookupsSection );
		m_pLookups[ req ] = pResolve;
		#ifdef _DEBUG
			 wprintf( L"Network name resolver has %u pending requests.\n", m_pLookups.size() );
		#endif
		req = nullptr;		// Ownership handed off to libuv callback
		pResolve = nullptr;	// Ownership handed off to the lookup map
	}

	return true;
}

uint32_t CNetwork::GetResolveCount() const
{
	std::lock_guard< decltype(m_pLookupsSection) > pLock( m_pLookupsSection );

	return (uint32_t)m_pLookups.size();
}

void CNetwork::ClearResolve()
{
	std::lock_guard< decltype(m_pLookupsSection) > pLock( m_pLookupsSection );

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

bool CNetwork::IsValidAddressFor(const in_addr* pForAddress, const in_addr* pAddress) const
{
	assert( pForAddress && pAddress );

	if ( pForAddress == nullptr || pAddress == nullptr )
		return false;

	if ( RazaIpv4Octet( *pForAddress, 1 ) == 127 && RazaIpv4Octet( *pAddress, 1 ) == 127 ) // Loopback
		return true;

	if ( IsReserved( pAddress ) )
		return false;

	if ( ! IsLocalAreaNetwork( pAddress ) ) // This internet address valid for all
		return true;

	// Here pAddress is home or LAN

	if ( RazaIpv4Octet( *pForAddress, 1 ) == 127 ) // For loopback valid all
		return true;
	
	if ( ! IsLocalAreaNetwork( pForAddress ) ) // pForAddress is internet address and pAddress in not
		return false;

	if ( IsHomeNetwork( pForAddress ) ) // For home network host valid all
		return true;
	
	// Here pForAddress is local area network

	if ( m_bHomeNetworkNAT &&
		 IsHomeNetwork( pAddress ) )
		return false;
		
	// pForAddress and pAddress in local area network 
	return true;
}

bool CNetwork::IsValidAddressFor(const in6_addr* pForAddress, const in6_addr* pAddress) const
{
	if ( pForAddress == nullptr || pAddress == nullptr )
		return false;

	if ( IN6_IS_ADDR_UNSPECIFIED( pForAddress ) && ! RazaIsGlobalIPv6( pAddress ) )
		return false;

	if ( GetNetworkLevel( pForAddress ) < GetNetworkLevel( pAddress ) )
		return false;

	return true;
}

int32_t CNetwork::GetNetworkLevel( const in_addr* pAddress ) const
{
	if ( pAddress == nullptr )
		return 5; // null

	if ( RazaIpv4Octet( *pAddress, 1 ) == 127 ) 
		return 3; // loopback

	if ( IsReserved( pAddress ) )
		return 4; // reserved

	if ( IsHomeNetwork( pAddress ) )
		return 2; // home network

	if ( IsLocalAreaNetwork( pAddress ) )
		return 1; // local area network

	return 0; // internet
}

int32_t CNetwork::GetNetworkLevel( const in6_addr* pAddress ) const
{
	if ( pAddress == nullptr )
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

in_addr CNetwork::GetMyAddressFor( const in_addr* pAddress ) const
{
	in_addr nMyHomeAddress = { 0 };
	in_addr nMyLanAddress = { 0 };
	in_addr nMyInternetAddress = { 0 };

	int32_t nNet = GetNetworkLevel( pAddress );

	if ( nNet <= 1 && IsSelfIP( *pAddress ) )
		nNet++;

	if ( nNet == 3 ) // loopback
	{
		in_addr nMyAddress = { 0 };
		nMyAddress.s_addr = 0x0100007f; // 127.0.0.1 (loopback)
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

	for ( uint32_t nAddress : m_pHostAddresses )
	{
		
		in_addr nMyAddress = { 0 };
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
		 nMyLanAddress.s_addr ) // It can not be that we do not know our home address, but we know the LAN address.
		return nMyLanAddress;
	
	if ( nNet == 1 &&  // For Local Area Network host
		 nMyHomeAddress.s_addr ) // Perhaps we are connected to a local network without a home router.
		return nMyHomeAddress;
	
	// By default we give our internet address or zero net.
	return nMyInternetAddress;
}

in6_addr CNetwork::GetMyAddressFor( const in6_addr* pAddress ) const
{
	in6_addr nMyHomeAddress = {};
	in6_addr nMyLanAddress = {};
	in6_addr nMyInternetAddress = {};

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
		
		in6_addr nMyAddress = *pos;
		
		if ( IN6_ARE_ADDR_EQUAL( &m_pHostIPv6.sin6_addr, &nMyAddress ) )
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

bool CNetwork::IsHomeNetwork(const in_addr* pAddress) const
{
	if ( ! IsLocalAreaNetwork( pAddress ) )
		return false;

	if ( ( pAddress->s_addr & 0xFFFF ) == 0xFEA9 ) // 169.254.0.0/16
		return true;

	int nCount = 0;
	uv_interface_address_t* pAddresses = nullptr;
	if ( uv_interface_addresses( &pAddresses, &nCount ) != 0 || pAddresses == nullptr )
		return false;

	bool bResult = false;
	for ( int i = 0; i < nCount; ++i )
	{
		const uv_interface_address_t& oAddr = pAddresses[ i ];
		if ( oAddr.is_internal || RazaInterfaceFamily( oAddr ) != AF_INET )
			continue;
		const uint32_t nAddr = oAddr.address.address4.sin_addr.s_addr;
		const uint32_t nMask = oAddr.netmask.netmask4.sin_addr.s_addr;
		if ( nAddr == 0 || nAddr == htonl( INADDR_LOOPBACK ) )
			continue;
		in_addr nMyAddress = {};
		nMyAddress.s_addr = nAddr;
		if ( ! IsLocalAreaNetwork( &nMyAddress ) )
			continue;
		if ( ( nAddr & nMask ) == ( pAddress->s_addr & nMask ) )
		{
			bResult = true;
			break;
		}
	}
	uv_free_interface_addresses( pAddresses, nCount );
	return bResult;
}

bool CNetwork::IsLocalAreaNetwork(const in_addr* pAddress) const
{
	if ( ( pAddress->s_addr & 0xFFFF ) == 0xA8C0 )	// 192.168.0.0/16
		return true;
	if ( ( pAddress->s_addr & 0xFFFF ) == 0xFEA9 )	// 169.254.0.0/16
		return true;
	if ( ( pAddress->s_addr & 0xF0FF ) == 0x10AC )	// 172.16.0.0/12
		return true;
	if ( ( pAddress->s_addr & 0xFF ) == 0x0A )		// 10.0.0.0/8
		return true;
	return false;
}

// CNetwork firewalled address checking

bool CNetwork::IsFirewalledAddress(const in_addr* pAddress, bool bIncludeSelf, bool bIgnoreLocalIP) const
{
	if ( ! pAddress )
		return true;
	if ( ! pAddress->s_addr )						// 0.0.0.0
		return true;
	if ( bIncludeSelf && IsSelfIP( *pAddress ) )
		return true;
#ifdef LAN_MODE
	if ( IsLocalAreaNetwork( pAddress ) )
		return false;
	return true;
#else // LAN_MODE
	if ( ! bIgnoreLocalIP )
		return false;
	if ( IsLocalAreaNetwork( pAddress ) )
		return true;
	if ( ( pAddress->s_addr & 0xFF ) == 0x7F )		// 127.0.0.0/8
		return true;
	return false;
#endif // LAN_MODE
}

bool CNetwork::IsFirewalledAddress(const in6_addr* pAddress, bool bIncludeSelf, bool bIgnoreLocalIP) const
{
	if ( ! pAddress )
		return true;
	if ( IN6_IS_ADDR_UNSPECIFIED( pAddress ) )
		return true;
	if ( bIncludeSelf && IsSelfIP( *pAddress ) )
		return true;
	if ( ! bIgnoreLocalIP )
		return false;
	if ( IN6_IS_ADDR_LINKLOCAL( pAddress ) )
		return true;
	if ( IN6_IS_ADDR_SITELOCAL( pAddress ) )
		return true;
	if ( IN6_IS_ADDR_LOOPBACK( pAddress ) )
		return true;

	return false;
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

bool CNetwork::IsReserved(const in_addr* pAddress) const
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
			return true;
		default:
			break;
	}

	// 192.0.2.0/24 is reserved for documentation and examples
	// 192.88.99.0/24 is used as 6to4 Relay anycast prefix by RFC3068
	if ( i1 == 192 )
	{
		if ( i2 == 0 && i3 == 2 ) return true;
		if ( i2 == 88 && i3 == 99 ) return true;
	}

	// 198.18.0.0/15 is used for benchmark tests by RFC2544
	if ( i1 == 198 && i2 == 18 && i3 >= 1 && i3 <= 64 ) return true;

	// 204.152.64.0/23 is some Sun proprietary clustering thing
	if ( i1 == 204 && i2 == 152 && ( i3 == 64 || i3 == 65 ) )
		return true;

	// 224-239/8 is all multicast stuff
	// 240-255/8 is IANA reserved
	if ( i1 >= 224 ) return true;

	// 255.255.255.255, we already tested for i1
	if ( i2 == 255 && i3 == 255 && i4 == 255 ) return true;

	return false;
}

bool CNetwork::IsReserved(const in6_addr* pAddress) const
{
	if ( IN6_IS_ADDR_UNSPECIFIED( pAddress ) ) return true;
	if ( IN6_IS_ADDR_MULTICAST( pAddress ) ) return true;
	if ( IN6_IS_ADDR_LOOPBACK( pAddress ) ) return true;
	return false;
}

uint16_t CNetwork::RandomPort() const
{
	return GetRandomNum( uint16_t(10000), uint16_t(60000) );
}

//////////////////////////////////////////////////////////////////////
// CNetwork thread run

bool CNetwork::PreRun()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// Begin network startup

	m_bConnected = true;

	// Get host name
	gethostname( ( m_sHostName.resize( std::max( size_t( 255 ), m_sHostName.size() ) ), &m_sHostName[0] ), 255 );
	m_sHostName.resize( strlen( m_sHostName.c_str() ) );

	// Get all IPs
	if ( hostent* h = gethostbyname( m_sHostName.c_str() ) )
	{
		for ( char** p = h->h_addr_list ; p && *p ; p++ )
		{
			AcquireLocalAddress( *(in_addr*)*p );
		}
	}

	if ( Settings.Connection.InPort == 0 ) // random port
		Settings.Connection.InPort = Network.RandomPort();

	Resolve( Settings.Connection.InHost.c_str(), Settings.Connection.InPort, &m_pHost );

	sockaddr_in pOutgoing;

	if ( Resolve( Settings.Connection.OutHost.c_str(), 0, &pOutgoing ) )
	{
	}
	else if ( Settings.Connection.OutHost.length() )
	{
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
				RazaSleep( 0 );
				continue;
			}

			if ( UPnPFinder && UPnPFinder->IsAsyncFindRunning() )
			{
				RazaSleep( 0 );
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
						delete UPnPFinder;	UPnPFinder = nullptr;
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

			std::unique_lock< decltype(m_pSection) > oLock( m_pSection, std::defer_lock );
			if ( oLock.try_lock_for( std::chrono::milliseconds(100) ) )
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

						oLock.unlock();

						RazaSleep( 1000 );

						continue;
					}

					bListen = true;

					Neighbours.Connect();

					NodeRoute->SetDuration( Settings.Gnutella.RouteCache );
					QueryRoute->SetDuration( Settings.Gnutella.RouteCache );

					Neighbours.IsG2HubCapable( false, true );
					Neighbours.IsG1UltrapeerCapable( false, true );
				}

				DiscoveryServices.Execute();
				Datagrams.OnRun();
				SearchManager.OnRun();
				QueryHashMaster.Build();
				CrawlSession.OnRun();

				oLock.unlock();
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
	std::unique_lock< decltype(m_pSection) > oLock( m_pSection );

	m_bConnected = false;

	Neighbours.Close();
	Handshakes.Disconnect();

	Neighbours.Close();
	Datagrams.Disconnect();

	NodeRoute->Clear();
	QueryRoute->Clear();

	ClearResolve();

	ClearJobs();

	// DiscoveryServices.Stop 会等待 HTTP 请求线程退出，而该线程可能回调
	// Network.m_pSection（如 OnResolve）；持锁调用会形成 AB-BA 死锁。
	oLock.unlock();
	DiscoveryServices.Stop();

	if ( m_bUPnPPortsForwarded == TRI_FALSE )
	{
		m_nUPnPTier = 0;
	}
	DeletePorts();
	delete UPnPFinder;	UPnPFinder = nullptr;

	std::lock_guard< decltype(m_pHASection) > oHALock( m_pHASection );
	m_pHostAddresses.clear();

}

//////////////////////////////////////////////////////////////////////
// CNetwork resolve callback

void CNetwork::OnResolve(uv_getaddrinfo_t* req, int status, addrinfo* res)
{
	ResolveStruct* pRaw = nullptr;
	{
		std::lock_guard< decltype(Network.m_pLookupsSection) > pLock( Network.m_pLookupsSection );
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

	in_addr nAddress = {};
	bool bSuccess = ( status == 0 && res != nullptr && res->ai_family == AF_INET );
	if ( bSuccess )
		nAddress = reinterpret_cast< sockaddr_in* >( res->ai_addr )->sin_addr;

	if ( res )
		uv_freeaddrinfo( res );
	delete req;

	if ( pResolve && ! pResolve->m_bCancelled )
		Network.HandleResolved( pResolve, bSuccess ? &nAddress : nullptr );
	delete pResolve;
}

void CNetwork::HandleResolved(const ResolveStruct* pResolve, const in_addr* pAddress)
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
			Neighbours.ConnectTo( *pAddress, pResolve->m_nPort, pResolve->m_nProtocol, false, ( pResolve->m_nCommand == RESOLVE_CONNECT ) );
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

bool CNetwork::GetNodeRoute(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour, sockaddr_in* pEndpoint)
{
	if ( validAndEqual( oGUID, Hashes::Guid( MyProfile.oGUID ) ) ) return false;

	if ( NodeRoute->Lookup( oGUID, ppNeighbour, pEndpoint ) ) return true;
	if ( ppNeighbour == nullptr ) return false;

	for ( const auto& entry : Neighbours.GetIndex() )
	{
		CNeighbour* pNeighbour = entry.second;

		if ( validAndEqual( pNeighbour->m_oGUID, oGUID ) )
		{
			*ppNeighbour = pNeighbour;
			return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CNetwork route generic packets

bool CNetwork::RoutePacket(CG2Packet* pPacket)
{
	Hashes::Guid oGUID;

	if ( ! pPacket->GetTo( oGUID ) || validAndEqual( oGUID, Hashes::Guid( MyProfile.oGUID ) ) ) return false;

	CNeighbour* pOrigin = nullptr;
	sockaddr_in pEndpoint;

	if ( GetNodeRoute( oGUID, &pOrigin, &pEndpoint ) )
	{
		if ( pOrigin != nullptr )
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
				pOrigin->Send( pPacket, false, true );
			}
		}
		else
		{
			Datagrams.Send( &pEndpoint, pPacket, false );
		}

	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CNetwork send a push request

bool CNetwork::SendPush(const Hashes::Guid& oGUID, uint32_t nIndex)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) ) return true;

	if ( ! IsListening() ) return false;

	Hashes::Guid oGUID2 = oGUID;
	sockaddr_in pEndpoint;
	CNeighbour* pOrigin;
	int32_t nCount = 0;

	while ( GetNodeRoute( oGUID2, &pOrigin, &pEndpoint ) )
	{
		if ( pOrigin != nullptr && pOrigin->m_nProtocol == PROTOCOL_G1 )
		{
			CG1Packet* pPacket = CG1Packet::New( G1_PACKET_PUSH,
				Settings.Gnutella1.MaximumTTL - 1 );

			pPacket->Write( oGUID );
			pPacket->WriteLongLE( nIndex );
			pPacket->WriteLongLE( m_pHost.sin_addr.s_addr );
			pPacket->WriteShortLE( htons( m_pHost.sin_port ) );

			pOrigin->Send( pPacket );
		}
		else
		{
			CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PUSH, true );

			pPacket->WritePacket( G2_PACKET_TO, 16 );
			pPacket->Write( oGUID );

			pPacket->WriteByte( 0 );
			pPacket->WriteLongLE( m_pHost.sin_addr.s_addr );
			pPacket->WriteShortBE( htons( m_pHost.sin_port ) );
			pPacket->Write( &m_pHostIPv6.sin6_addr, sizeof( in6_addr ) );
			pPacket->WriteShortBE( htons( m_pHostIPv6.sin6_port ) );

			if ( pOrigin != nullptr )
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

bool CNetwork::RouteHits(CQueryHit* pHits, CPacket* pPacket)
{
	sockaddr_in pEndpoint;
	CNeighbour* pOrigin;

	if ( ! QueryRoute->Lookup( pHits->m_oSearchID, &pOrigin, &pEndpoint ) ) return false;

	bool bWrapped = false;

	if ( pPacket->m_nProtocol == PROTOCOL_G1 )
	{
		CG1Packet* pG1 = (CG1Packet*)pPacket;
		if ( ! pG1->Hop() ) return false;
	}
	else if ( pPacket->m_nProtocol == PROTOCOL_G2 )
	{
		CG2Packet* pG2 = (CG2Packet*)pPacket;

		if ( pG2->IsType( G2_PACKET_HIT ) && pG2->m_nLength > 17 )
		{
			uint8_t* pHops = pG2->m_pBuffer + pG2->m_nLength - 17;
			if ( *pHops > Settings.Gnutella1.MaximumTTL ) return false;
			(*pHops) ++;
		}
		else if ( pG2->IsType( G2_PACKET_HIT_WRAP ) )
		{
			if ( ! pG2->SeekToWrapped() ) return false;
			GNUTELLAPACKET* pG1 = (GNUTELLAPACKET*)( pPacket->m_pBuffer + pPacket->m_nPosition );
			if ( pG1->m_nTTL == 0 ) return false;
			pG1->m_nTTL --;
			pG1->m_nHops ++;
			bWrapped = true;
		}
	}

	if ( pOrigin != nullptr )
	{
		if ( pOrigin->m_nProtocol == pPacket->m_nProtocol )
		{
			pOrigin->Send( pPacket, false, false );	// Dont buffer
		}
		else if ( pOrigin->m_nProtocol == PROTOCOL_G1 && pPacket->m_nProtocol == PROTOCOL_G2 )
		{
			if ( ! bWrapped ) return false;
			pPacket = CG1Packet::New( (GNUTELLAPACKET*)( pPacket->m_pBuffer + pPacket->m_nPosition ) );
			pOrigin->Send( pPacket, true, true );
		}
		else if ( pOrigin->m_nProtocol == PROTOCOL_G2 && pPacket->m_nProtocol == PROTOCOL_G1 )
		{
			pPacket = CG2Packet::New( G2_PACKET_HIT_WRAP, (CG1Packet*)pPacket );
			pOrigin->Send( pPacket, true, false );	// Dont buffer
		}
		else
		{
			// Should not happen either (logic flaw)
			return false;
		}
	}
	else if ( pPacket->m_nProtocol == PROTOCOL_G2 )
	{
		if ( IsSelfIP( pEndpoint.sin_addr ) ) return false;
		Datagrams.Send( &pEndpoint, pPacket, false );
	}
	else
	{
		if ( IsSelfIP( pEndpoint.sin_addr ) ) return false;
		pPacket = CG2Packet::New( G2_PACKET_HIT_WRAP, (CG1Packet*)pPacket );
		Datagrams.Send( &pEndpoint, pPacket, true );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CNetwork common handler functions

bool CNetwork::OnPush(const Hashes::Guid& oGUID, CConnection* pConnection)
{
	if ( Downloads.OnPush( oGUID, pConnection ) )
		return true;

	return false;
}

void CNetwork::OnQuerySearch(CLocalSearch* pSearch)
{
	std::lock_guard< decltype(m_pJobSection) > oLock( m_pJobSection );

	// TODO: Add overload protection code

	m_oJobs.push_back( CJob( CJob::Search, pSearch ) );
}

void CNetwork::OnQueryHits(CQueryHit* pHits)
{
	std::lock_guard< decltype(m_pJobSection) > oLock( m_pJobSection );

	// TODO: Add overload protection code

	m_oJobs.push_back( CJob( CJob::Hit, pHits ) );
}

void CNetwork::RunJobs()
{
	// Spend here no more than 250 ms at once
	uint64_t nStop = uv_hrtime() + 250ull * 1000000ull;

	std::unique_lock< decltype(m_pJobSection) > oJobLock( m_pJobSection );

	while ( ! m_oJobs.empty() && uv_hrtime() < nStop )
	{
		CJob oJob = m_oJobs.front();
		m_oJobs.pop_front();
		oJobLock.unlock();

		bool bKeep = true;
		std::unique_lock< decltype(m_pSection) > oNetworkLock( m_pSection, std::defer_lock );
		if ( oNetworkLock.try_lock_for( std::chrono::milliseconds(250) ) )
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
			oNetworkLock.unlock();
		}

		oJobLock.lock();
		if ( bKeep )
		{
			// Go to next iteration
			m_oJobs.push_back( oJob );
		}
	}
}

void CNetwork::ClearJobs()
{
	std::lock_guard< decltype(m_pJobSection) > oLock( m_pJobSection );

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
			assert( false );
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

template< typename TAddr >
static uv_os_sock_t RazaAcceptChecked(uv_os_sock_t hSocket, TAddr* addr)
{
	TAddr peer = {};
	RazaSockLen len = sizeof( peer );
	uv_os_sock_t hAccepted = ::accept( hSocket, (sockaddr*)&peer, &len );
	if ( hAccepted == static_cast< uv_os_sock_t >( -1 ) ) return static_cast< uv_os_sock_t >( -1 );
	const bool bDenied = [&]() -> bool {
		if constexpr ( std::is_same_v< TAddr, sockaddr_in6 > )
			return Security.IsDenied( &peer.sin6_addr ) != false;
		else
			return Security.IsDenied( &peer.sin_addr ) != false;
	}();
	if ( bDenied )
	{
		RazaCloseSocket( hAccepted );
		return static_cast< uv_os_sock_t >( -1 );
	}
	if ( addr ) *addr = peer;
	return hAccepted;
}

uv_os_sock_t CNetwork::AcceptSocket(uv_os_sock_t hSocket, sockaddr_in* addr)
{
	return RazaAcceptChecked( hSocket, addr );
}

uv_os_sock_t CNetwork::AcceptSocket(uv_os_sock_t hSocket, sockaddr_in6* addr)
{
	return RazaAcceptChecked( hSocket, addr );
}

void CNetwork::CloseSocket(uv_os_sock_t& hSocket, const bool bForce)
{
	if ( hSocket != static_cast< uv_os_sock_t >( -1 ) )
	{
		// Detach any libuv readiness watcher before the socket handle is released.
		UVWakeup.Unwatch( hSocket );

		if ( bForce )
		{
			const linger ls = { 1, 0 };
			setsockopt( hSocket, SOL_SOCKET, SO_LINGER, (char*)&ls, sizeof( ls ) );
		}
		else
		{
			shutdown( hSocket, RazaShutBoth );
		}
		RazaCloseSocket( hSocket );
		hSocket = static_cast< uv_os_sock_t >( -1 );
	}
}

int32_t CNetwork::SSLSend(SSL *s, const char* buf, int32_t len)
{
	return SSL_write(s, buf, len);
}

int32_t CNetwork::Send(uv_os_sock_t s, const char* buf, int32_t len)
{
	return send( s, buf, len, 0 );
}

int32_t CNetwork::SendTo(uv_os_sock_t s, const char* buf, int32_t len, const sockaddr_in* pTo)
{
	return sendto( s, buf, len, 0, (const sockaddr*)pTo, sizeof( sockaddr_in ) );
}

int32_t CNetwork::SendTo(uv_os_sock_t s, const char* buf, int32_t len, const sockaddr_in6* pTo)
{
	return sendto( s, buf, len, 0, (const sockaddr*)pTo, sizeof( sockaddr_in6 ) );
}

int32_t CNetwork::Recv(uv_os_sock_t s, char* buf, int32_t len)
{
	return recv( s, buf, len, 0 );
}

int32_t CNetwork::SSLRecv(SSL* s, char* buf, int32_t len)
{
	return SSL_read(s, buf, len);
}

int32_t CNetwork::RecvFrom(uv_os_sock_t s, char* buf, int32_t len, sockaddr_in* pFrom)
{
	RazaSockLen nFromLen = sizeof( sockaddr_in );
	return recvfrom( s, buf, len, 0, (sockaddr*)pFrom, &nFromLen );
}

int32_t CNetwork::RecvFrom(uv_os_sock_t s, char* buf, int32_t len, sockaddr_in6* pFrom)
{
	RazaSockLen nFromLen = sizeof( sockaddr_in6 );
	return recvfrom( s, buf, len, 0, (sockaddr*)pFrom, &nFromLen );
}

void CNetwork::Cleanup()
{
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

	m_bUPnPPortsForwarded = TRI_TRUE;
	m_tUPnPMap = uv_hrtime();
}

void CNetwork::OnMapFailed()
{

	m_bUPnPPortsForwarded = TRI_FALSE;
	m_tUPnPMap = uv_hrtime();
}
