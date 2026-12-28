#include "StdAfx.h"
#include "UVLoop.h"
#include "Shareaza.h"
#include "DCClient.h"
#include "DCClients.h"
#include "DCNeighbour.h"
#include "DCPacket.h"
#include "HostCache.h"
#include "GProfile.h"
#include "LibraryMaps.h"
#include "LocalSearch.h"
#include "Network.h"
#include "Neighbours.h"
#include "Security.h"
#include "Settings.h"
#include "UploadQueue.h"
#include "UploadQueues.h"

CDCNeighbour::CDCNeighbour()
	: CNeighbour	( PROTOCOL_DC )
	, m_bExtended	( FALSE )
	, m_bNickValid	( FALSE )
	, m_nMyAddress	()
{
	m_nMyAddress.S_un.S_addr = 0;
	m_nNodeType = ntHub;
}

CDCNeighbour::~CDCNeighbour()
{
}

BOOL CDCNeighbour::ConnectToMe(const std::wstring& sNick)
{
	// $ConnectToMe RemoteNick SenderIp:SenderPort|

	if ( m_nState != nrsConnected )
		// Too early
		return FALSE;

	assert( ! sNick.empty() );

	std::wstring strRequest;

	SOCKADDR_IN nHost( Network.m_pHost );

	if (m_nMyAddress.S_un.S_addr)
		nHost.sin_addr = m_nMyAddress;
	
	strRequest = std::format( L"$ConnectToMe {} {}|", 
		DCClients.CreateNick( sNick.c_str() ).c_str(),  HostToString( &nHost ).c_str()  );

	if ( CDCPacket* pPacket = CDCPacket::New() )
	{
		pPacket->WriteString( strRequest.c_str(), FALSE );

		Send( pPacket );
	}

	return TRUE;
}

BOOL CDCNeighbour::ConnectTo(const IN_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic)
{
	std::wstring sHost = WideFromAscii( inet_ntoa( *pAddress ) );

	if ( CConnection::ConnectTo( pAddress, nPort ) )
	{
		UVWakeup.Watch( m_hSocket, Network.GetWakeupEvent(), UV_READABLE | UV_WRITABLE );

		wprintf( L"Initiating a neighbour connection to %s port %i...\n", sHost.c_str(), htons( m_pHost.sin_port ) );
	}
	else
	{
		wprintf( L"Unable to initiate a neighbour connection with %s.\n", sHost.c_str() );
		return FALSE;
	}

	m_nState = nrsConnecting;

	m_bAutomatic = bAutomatic;

	Neighbours.Add( this );

	return TRUE;
}

BOOL CDCNeighbour::ConnectTo(const IN6_ADDR* pAddress, uint16_t nPort, BOOL bAutomatic)
{
	std::wstring sHost( IPv6ToString( pAddress ) );

	if ( CConnection::ConnectTo( pAddress, nPort ) )
	{
		UVWakeup.Watch( m_hSocket, Network.GetWakeupEvent(), UV_READABLE | UV_WRITABLE );

		wprintf( L"Initiating a neighbour connection to %s port %i...\n", sHost.c_str(), htons( m_pHost.sin_port ) );
	}
	else
	{
		wprintf( L"Unable to initiate a neighbour connection with %s.\n", sHost.c_str() );
		return FALSE;
	}

	m_nState = nrsConnecting;

	m_bAutomatic = bAutomatic;

	Neighbours.Add( this );

	return TRUE;
}


BOOL CDCNeighbour::OnRead()
{
	CNeighbour::OnRead();

	return ProcessPackets();
}

BOOL CDCNeighbour::ProcessPackets()
{
	CLockedBuffer pInputLocked( GetInput() );

	if ( m_pZInput )
	{
		if ( m_pZInput->m_nLength == 0 )
		{
			if ( m_bZInputEOS )
			{
				// Got "End of Stream" so turn decompression off
				m_bZInputEOS = FALSE;
				RazaCompression::InflateStreamCleanup( m_pZSInput );
				delete m_pZInput;
				m_pZInput = NULL;
			}
			return TRUE;
		}
	}

	CBuffer* pInput = m_pZInput ? m_pZInput : (CBuffer*)pInputLocked;

	return ProcessPackets( pInput );
}

BOOL CDCNeighbour::ProcessPackets(CBuffer* pInput)
{
	if ( ! pInput )
		return FALSE;

	BOOL bSuccess = TRUE;

	while ( CDCPacket* pPacket = CDCPacket::ReadBuffer( pInput ) )
	{
		try
		{
			bSuccess = OnPacket( pPacket );
		}
		catch ( const CRazaException& )
		{
			// Ignore parse errors (malformed data)
		}

		pPacket->Release();
		if ( ! bSuccess )
			break;

		if ( m_pZInput && m_pZInput != pInput )
			// Compression just turned on
			break;
	}

	return bSuccess;
}

BOOL CDCNeighbour::Send(CPacket* pPacket, BOOL bRelease, BOOL /*bBuffered*/)
{
	m_nOutputCount++;

	if ( m_pZOutput )
		pPacket->ToBuffer( m_pZOutput );
	else
		Write( pPacket );

	QueueRun();

	pPacket->SmartDump( &m_pHost, FALSE, TRUE, (DWORD_PTR)this );

	if ( bRelease ) pPacket->Release();

	return TRUE;
}

BOOL CDCNeighbour::SendUserInfo()
{
	// $MyINFO $ALL nick description<tag>$ $connection$e-mail$sharesize$|

	uint32_t nUploadSlots = 0;
	if ( CUploadQueue* pQueue = UploadQueues.SelectQueue( PROTOCOL_DC, NULL, 0, CUploadQueue::ulqBoth, NULL ) )
	{
		nUploadSlots = pQueue->m_nMaxTransfers;
	}

	QWORD nMyVolume = 0;
	LibraryMaps.GetStatistics( NULL, &nMyVolume );

	std::wstring sInfo;
	sInfo = std::format( L"$MyINFO $ALL {} https://github.com/ansani/Shareaza/releases<Shareaza V:{},M:{},H:{}/{}/{},S:{}>$ ${:.2f}{}${}${}$|", 
		// Registered nick
		m_sNick.c_str(), 
		// Client version
		theApp.m_sVersion.c_str(), 
		// User is in active(A),  passive(P),  or SOCKS5(5) mode 
		( Network.IsFirewalled( CHECK_IP ) ? L'P' : L'A' ), 
		// Number of connected hubs as regular user
		Neighbours.GetCount( PROTOCOL_DC, nrsConnected, ntHub ), 
		// Number of connected hubs as VIP
		0u, 
		// Number of connected hubs as operator
		0u, 
		// Number of upload slots
		nUploadSlots, 
		// Upload speed (Mbit/s)
		(float)Settings.Bandwidth.Uploads * Bytes / ( Kilobits * Kilobits ), 
		// User status: Normal(1),  Away(2,3),  Server(4,5),  Server Away(6,7)
		1, 
		// E-mail
		MyProfile.GetContact( L"Email" ).c_str(), 
		// Share size (bytes)
		nMyVolume << 10  );

	if ( CDCPacket* pPacket = CDCPacket::New() )
	{
		pPacket->WriteString( sInfo.c_str(), FALSE );

		return Send( pPacket );
	}

	return FALSE;
}

BOOL CDCNeighbour::OnConnected()
{
	if ( ! CNeighbour::OnConnected() )
		return FALSE;

	wprintf( L"Established a connection with neighbour %s, handshaking...\n", HostToString( &m_pHost ).c_str() );

	m_nState = nrsHandshake1; // Waiting for $Lock

	return TRUE;
}

void CDCNeighbour::OnDropped()
{
	if ( m_nState == nrsConnecting )
	{
		Close( L"Unable to initiate a neighbour connection with %s (refused)." );
	}
	else
	{
		Close( L"Neighbour %s dropped the connection unexpectedly." );
	}
}

BOOL CDCNeighbour::OnPacket(CDCPacket* pPacket)
{
	pPacket->SmartDump( &m_pHost, FALSE, FALSE, (DWORD_PTR)this );

	m_nInputCount++;
	m_tLastPacket = uv_hrtime();

	if ( pPacket->m_nLength < 2  )
	{
		return OnPing();
	}
	else if ( *pPacket->m_pBuffer == '<' )
	{
		// 聊天功能已移除：忽略聊天消息。
		return TRUE;
	}
	else if ( *pPacket->m_pBuffer != '$' )
	{
		return OnUnknown( pPacket );
	}

	if ( pPacket->Compare( _P("$Search ") ) )
	{
		return OnQuery( pPacket );
	}
	else if ( pPacket->Compare( _P("$HubTopic ") ) )
	{
		return OnHubTopic( pPacket );
	}
	else if ( pPacket->Compare( _P("$HubName" ) ) )
	{
		return OnHubName( pPacket );
	}

	// Convert '|' to '\0' (make ASCIIZ)
	pPacket->m_pBuffer[ pPacket->m_nLength - 1 ] = 0;
	const char* szCommand = (const char*)pPacket->m_pBuffer;

	// Split off parameters
	char* szParams = strchr( (char*)pPacket->m_pBuffer, ' ' );
	if ( szParams )
	{
		*szParams++ = 0;
	}

	if ( strcmp( szCommand, "$MyINFO" ) == 0 )
	{
		return OnUserInfo( szParams );
	}
	else if ( strcmp( szCommand, "$Quit" ) == 0 )
	{
		return OnQuit( szParams );
	}
	else if ( strcmp( szCommand, "$Lock" ) == 0 )
	{
		return OnLock( szParams );
	}
	else if ( strcmp( szCommand, "$Supports" ) == 0 )
	{
		return OnSupports( szParams );
	}
	else if ( strcmp( szCommand, "$Hello" ) == 0 )
	{
		return OnHello( szParams );
	}
	else if ( strcmp( szCommand, "$OpList" ) == 0 )
	{
		return OnOpList( szParams );
	}
	else if ( strcmp( szCommand, "$ConnectToMe" ) == 0 )
	{
		return OnConnectToMe( szParams );
	}
	else if ( strcmp( szCommand, "$ForceMove " ) == 0 )
	{
		return OnForceMove( szParams );
	}
	else if ( strcmp( szCommand, "$ValidateDenide" ) == 0 )
	{
		return OnValidateDenide();
	}
	else if ( strcmp( szCommand, "$GetPass" ) == 0 )
	{
		return OnGetPass();
	}
	else if ( strcmp( szCommand, "$UserIP" ) == 0 )
	{
		return OnUserIP( szParams );
	}
	else if ( strcmp( szCommand, "$ZOn" ) == 0 )
	{
		return OnZOn();
	}
	else if ( strcmp( szCommand, "$RevConnectToMe" ) == 0 )
	{
		return OnRevConnectToMe( szParams );
	}

	return OnUnknown( pPacket );
}

BOOL CDCNeighbour::OnUnknown(CDCPacket* pPacket)
{
	wprintf( L"%s >> UNKNOWN COMMAND: %s\n", HostToString( &m_pHost ).c_str(), std::wstring( (const char*)pPacket->m_pBuffer, (const char*)pPacket->m_pBuffer + pPacket->m_nLength ).c_str() );

	return TRUE;
}

BOOL CDCNeighbour::OnPing()
{
	// Ping
	// |

	return TRUE;
}

BOOL CDCNeighbour::OnQuery(CDCPacket* pPacket)
{
	// Search request
	// Active user
	// $Search SenderIP:SenderPort (F|T)?(F|T)?Size?Type?String|
	// Passive user
	// $Search Hub:Nick (F|T)?(F|T)?Size?Type?String|

	CQuerySearchPtr pSearch = CQuerySearch::FromPacket( pPacket, NULL, TRUE );
	if ( ! pSearch  || pSearch->m_bDropMe )
	{
		if ( ! pSearch )
		{
			DEBUG_ONLY( pPacket->Debug( L"Malformed Query." ) );
			wprintf( L"Received a malformatted query packet from %s, ignoring.\n", m_sAddress.c_str() );
		}
		m_nDropCount++;
		return TRUE;
	}

	pSearch->m_pMyHub = m_pHost;
	pSearch->m_sMyHub = m_sServerName;
	pSearch->m_sMyNick = m_sNick;

	if ( pSearch->m_bUDP )
	{
		if ( pSearch->IsIPv6Endpoint() ? Security.IsDenied( &pSearch->m_pEndpointIPv6.sin6_addr ) : Security.IsDenied( &pSearch->m_pEndpoint.sin_addr ) )
		{
			m_nDropCount++;
			return TRUE;
		}

		Network.OnQuerySearch( new CLocalSearch( pSearch, PROTOCOL_DC ) );
	}
	else
	{
		Network.OnQuerySearch( new CLocalSearch( pSearch, this ) );
	}

	return TRUE;
}

BOOL CDCNeighbour::OnLock(char* szParams)
{
	// $Lock [EXTENDEDPROTOCOL]Challenge Pk=Vendor|

	if  ( char* szLock = szParams )
	{
		m_bExtended = ( strncmp( szParams, _P("EXTENDEDPROTOCOL") ) == 0 );

		if ( char* szUserAgent = strstr( szParams, " Pk=" ) )
		{
			// Good way
			*szUserAgent = 0;
			szUserAgent += 4;
			m_sUserAgent = UTF8Decode( szUserAgent );
		}
		else
		{
			// Bad way
			szUserAgent = strchr( szParams, ' ' );
			if ( szUserAgent )
			{
				*szUserAgent++ = 0;
				m_sUserAgent = UTF8Decode( szUserAgent );
			}
		}

		if ( m_nState < nrsHandshake2 )
		{
			m_nState = nrsHandshake2;	// Waiting for $Hello
		}

		if ( m_nNodeType == ntHub )
		{
			HostCache.DC.Add( &m_pHost.sin_addr, htons( m_pHost.sin_port ) );
		}

		if ( m_bExtended )
		{
			if ( CDCPacket* pPacket = CDCPacket::New() )
			{
				pPacket->Write( _P(DC_HUB_SUPPORTS) );
				Send( pPacket );
			}
		}

		std::string strKey = DCClients.MakeKey( szLock );
		if ( CDCPacket* pPacket = CDCPacket::New() )
		{
			pPacket->Write( _P("$Key ") );
			pPacket->Write( strKey.c_str(), (uint32_t)strKey.size() );
			pPacket->Write( _P("|") );
			Send( pPacket );
		}

		m_bNickValid = FALSE;
		
		if ( CHostCacheHostPtr pServer = HostCache.DC.Find( &m_pHost.sin_addr ) )
		{
			m_sNick = pServer->m_sUser;
		}
		
		m_sNick = DCClients.CreateNick( m_sNick.c_str() );

		if ( CDCPacket* pPacket = CDCPacket::New() )
		{
			pPacket->Write( _P("$ValidateNick ") );
			pPacket->WriteString( m_sNick.c_str(), FALSE );
			pPacket->Write( _P("|") );
			Send( pPacket );
		}
	}

	return TRUE;
}

BOOL CDCNeighbour::OnSupports(char* szParams)
{
	// $Supports [option1]...[optionN]|

	m_bExtended = TRUE;

	m_oFeatures.clear();
	std::wstring strFeatures = WideFromAscii( szParams );
	for ( ; ! strFeatures.empty(); )
	{
		size_t nSpaceEnd = strFeatures.find( L' ' );
		std::wstring strFeature = ( nSpaceEnd == std::wstring::npos ) ? strFeatures : strFeatures.substr( 0, nSpaceEnd );
		strFeatures = strFeatures.substr( std::min( size_t(  strFeature.length() + 1  ), strFeatures.size() ) );
		if ( strFeature.empty() )
			continue;
		if ( std::find( m_oFeatures.begin(), m_oFeatures.end(), strFeature ) == m_oFeatures.end() )
		{
			m_oFeatures.push_back( strFeature );
		}				
	}

	return TRUE;
}

BOOL CDCNeighbour::OnHello(char* szNick)
{
	// User logged-in
	// $Hello Nick|

	m_nState = nrsConnected;

	m_bNickValid = TRUE;
	m_sNick = UTF8Decode( szNick );

	if ( CHostCacheHostPtr pServer = HostCache.DC.Find( &m_pHost.sin_addr ) )
	{
		pServer->m_sUser = m_sNick;
		HostCache.DC.m_nCookie++;
	}

	// NMDC version
	if ( CDCPacket* pPacket = CDCPacket::New() )
	{
		pPacket->Write( _P("$Version 1,0091|") );
		Send( pPacket );
	}

	SendUserInfo();

	// Request nick list
	if ( CDCPacket* pPacket = CDCPacket::New() )
	{
		pPacket->Write( _P("$GetNickList|") );
		Send( pPacket );
	}

	return TRUE;
}

BOOL CDCNeighbour::OnHubName(CDCPacket *pPacket)
{
	// Name of hub
	// $HubName Title [Description]|

	std::wstring sDescription;
	int32_t nHubInfo = pPacket->Find( ' ', 9 );
	if ( nHubInfo != -1 )
	{
		m_sServerName = UTF8Decode( (const char*)&pPacket->m_pBuffer[ 9 ], nHubInfo - 9 );
		sDescription = UTF8Decode( (const char*)&pPacket->m_pBuffer[ nHubInfo + 1 ], pPacket->m_nLength - nHubInfo - 2 );
		sDescription.erase( 0, sDescription.find_first_not_of( L" -" ) );
	}
	else
		m_sServerName = UTF8Decode( (const char*)&pPacket->m_pBuffer[ 9 ], pPacket->m_nLength - 9 - 1 );

	if ( CHostCacheHostPtr pServer = HostCache.DC.Find( &m_pHost.sin_addr ) )
	{
		pServer->m_sName = m_sServerName;
		pServer->m_sDescription = sDescription;
		HostCache.DC.m_nCookie++;
	}

	return TRUE;
}

BOOL CDCNeighbour::OnHubTopic(CDCPacket* /*pPacket*/)
{
	// 聊天功能已移除：忽略 hub 主题。
	return TRUE;
}

BOOL CDCNeighbour::OnOpList(char* /*szParams*/)
{
	// Hub operators list
	// $OpList operator1|

	// TODO: Implement DC++ operator list

	return TRUE;
}

BOOL CDCNeighbour::OnUserInfo(char* /*szInfo*/)
{
	// 聊天/用户列表功能已移除：忽略 $MyINFO。

	return TRUE;
}

BOOL CDCNeighbour::OnQuit(char* /*szNick*/)
{
	// 聊天/用户列表功能已移除：忽略 $Quit。

	return TRUE;
}

BOOL CDCNeighbour::OnUserIP(char* szIP)
{
	// User address
	// $UserIP MyNick IP|

	if ( char* szMyNick = szIP )
	{
		if ( char* szAddress = strchr( szMyNick, ' ' ) )
		{
			*szAddress++ = 0;
			if ( char* szAddressEnd = strchr( szAddress, '$' ) )
				*szAddressEnd = 0;

			std::wstring sNick( UTF8Decode( szMyNick ) );

			if ( m_bNickValid && m_sNick == sNick )
			{
				m_nMyAddress.S_un.S_addr = inet_addr( szAddress );
				Network.AcquireLocalAddress( m_nMyAddress, 0, &m_pHost.sin_addr );
			}
		}
	}

	return TRUE;
}

BOOL CDCNeighbour::OnConnectToMe(char* szParams)
{
	// Client connection request
	// $ConnectToMe MyNick SenderIp:SenderPort|
	// or
	// $ConnectToMe SenderNick MyNick SenderIp:SenderPort|

	if ( char* szSenderNick = szParams )
	{
		if ( char* szMyNick = strchr( szSenderNick, ' ' ) )
		{
			*szMyNick++ = 0;
			char* szAddress = strchr( szMyNick, ' ' );
			if ( szAddress )
			{
				*szAddress++ = 0;
			}
			else
			{
				szAddress = szMyNick;
				szMyNick = szSenderNick;
				szSenderNick = "";
			}

			std::wstring sMyNick( UTF8Decode( szMyNick) );
			std::wstring sSenderNick( UTF8Decode( szSenderNick ) );

			if ( char* szPort = strchr( szAddress, ':' ) )
			{
				*szPort++ = 0;
				int32_t nPort = atoi( szPort );
				IN_ADDR nAddress;
				nAddress.s_addr = inet_addr( szAddress );
				if ( m_sNick == sMyNick )
				{
					// Ok
					DCClients.ConnectTo( &nAddress, (uint16_t)nPort, this, sSenderNick );
				}
				else
				{
					// Wrong nick, bad IP
				}
			}
		}
	}

	return TRUE;
}

BOOL CDCNeighbour::OnForceMove(char* szParams)
{
	// User redirection
	// $ForceMove IP:Port|

	if ( char* szAddress = szParams )
	{
		int32_t nPort = protocolPorts[ PROTOCOL_DC ];
		if ( char* szPort = strchr( szAddress, ':' ) )
		{
			*szPort++ = 0;
			nPort = atoi( szPort );
		}

		Network.ConnectTo( UTF8Decode( szAddress ).c_str(), nPort, PROTOCOL_DC );
	}

	return TRUE;
}

BOOL CDCNeighbour::OnRevConnectToMe(char* szParams)
{
	// Callback connection request
	// $RevConnectToMe RemoteNick MyNick|

	if ( char* szRemoteNick = szParams )
	{
		if ( char* szMyNick = strchr( szRemoteNick, ' ' ) )
		{
			*szMyNick++ = 0;

			std::wstring sNick( UTF8Decode( szMyNick ) );
			std::wstring sRemoteNick( UTF8Decode( szRemoteNick ) );

			if ( m_bNickValid && m_sNick == sNick )
			{
				ConnectToMe( sRemoteNick );
			}
		}
	}

	return TRUE;
}

BOOL CDCNeighbour::OnZOn()
{
	// ZLib stream compression enabled
	// $ZOn|

	assert( m_pZInput == NULL );
	m_pZInput  = new CBuffer();

	return TRUE;
}

BOOL CDCNeighbour::OnValidateDenide()
{
	// Bad user nick
	// $ValidateDenide[ Nick]|

	m_bNickValid = FALSE;
	m_sNick = L"Shareaza" + std::format( L"{:04}", GetRandomNum( 0u, 9999u ) );

	if ( CHostCacheHostPtr pServer = HostCache.DC.Find( &m_pHost.sin_addr ) )
	{
		pServer->m_sUser = m_sNick;
	}

	if ( CDCPacket* pPacket = CDCPacket::New() )
	{
		pPacket->Write( _P("$ValidateNick ") );
		pPacket->WriteString( m_sNick.c_str(), FALSE );
		pPacket->Write( _P("|") );
		Send( pPacket );
	}

	return TRUE;
}

BOOL CDCNeighbour::OnGetPass()
{
	// Password request
	// $GetPass|

	// TODO: Implement DC++ registered user support - for now just change nick

	return OnValidateDenide();
}
