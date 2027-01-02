#include "StdAfx.h"
#include "UVLoop.h"
#include "Shareaza.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "DownloadTransferDC.h"
#include "DCClient.h"
#include "DCClients.h"
#include "DCNeighbour.h"
#include "HostCache.h"
#include "Network.h"
#include "Neighbours.h"
#include "Settings.h"
#include "UploadTransfer.h"
#include "UploadTransferDC.h"
#include "VendorCache.h"

CDCClient::CDCClient(const in_addr* pHubAddress, uint16_t nHubPort, const wchar_t* szNick, const wchar_t* szRemoteNick)
	: CTransfer				( PROTOCOL_DC )
	, m_sNick				( DCClients.CreateNick( szNick ) )
	, m_bExtended			( false )
	, m_pDownloadTransfer	( nullptr )
	, m_pUploadTransfer		( nullptr )
	, m_bDirection			( TRI_UNKNOWN )
	, m_bNumberSent			( false )
	, m_nNumber				( GenerateNumber() )
	, m_nRemoteNumber		( -1 )
	, m_bLogin				( false )
	, m_bKey				( false )
{
	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Creating client 0x%08x\n", (void *)this );
	#else
	;
	#endif

	m_mInput.pLimit = &Settings.Bandwidth.Request;
	m_mOutput.pLimit = &Settings.Bandwidth.Request;

	std::memset( &m_pServer, 0,  sizeof( m_pServer ) );
	m_pServer.sin_family = AF_INET;
	if ( pHubAddress ) m_pServer.sin_addr = *pHubAddress;
	if ( nHubPort ) m_pServer.sin_port = htons( nHubPort );

	if ( szRemoteNick && *szRemoteNick )
	{
		m_sRemoteNick = szRemoteNick;
		DCClients.CreateGUID( m_sRemoteNick, m_oGUID );
	}
}

CDCClient::~CDCClient()
{
	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Destroying client 0x%08x\n", (void *)this );
	#else
	;
	#endif

	assert( ! IsValid() );
	assert( m_pUploadTransfer == nullptr );
	assert( m_pDownloadTransfer == nullptr );

	DCClients.Remove( this );
}

std::wstring CDCClient::GetUserAgent()
{
	return m_sUserAgent.empty() ? protocolNames[ m_nProtocol ] : m_sUserAgent.c_str();
}

void CDCClient::Merge(CDCClient* pClient)
{
	assert( pClient != nullptr );

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Merging client 0x%08x to 0x%08x\n", (void *)pClient, (void *)this );
	#else
	;
	#endif

	if ( pClient->m_pDownloadTransfer )
	{
		DetachDownload();

		m_pDownloadTransfer = pClient->m_pDownloadTransfer;
		m_pDownloadTransfer->m_pClient = this;
		pClient->m_pDownloadTransfer = nullptr;
	}

	if ( pClient->m_pUploadTransfer )
	{
		DetachUpload();

		m_pUploadTransfer = pClient->m_pUploadTransfer;
		m_pUploadTransfer->m_pClient = this;
		pClient->m_pUploadTransfer = nullptr;
	}

	pClient->Remove();
}

std::string CDCClient::GenerateLock() const
{
	char cLock[ 256 ] = {};
	std::snprintf( cLock, std::size( cLock ),
		"EXTENDEDPROTOCOL::Shareaza::%s:%u",
		inet_ntoa( m_pHost.sin_addr ), htons( m_pHost.sin_port ) );
	return cLock;
}

int32_t CDCClient::GenerateNumber() const
{
	return GetRandomNum( 0u, 0x7FFFu );
}

bool CDCClient::CanDownload() const
{
	return m_pDownloadTransfer &&
		( m_bDirection == TRI_FALSE || m_nNumber > m_nRemoteNumber );
}

bool CDCClient::CanUpload() const
{
	return ! m_pDownloadTransfer ||
		( m_bDirection == TRI_TRUE && m_nNumber < m_nRemoteNumber );
}

bool CDCClient::Connect()
{
	m_tRequest	= uv_hrtime();

	DCClients.Add( this );

	std::unique_lock< decltype(Network.m_pSection) > oLock( Network.m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	CDCNeighbour* pDCNeighbour = nullptr;

	// Get existing hub by address
	if ( CNeighbour* pNeighbour = Neighbours.Get( m_pServer.sin_addr ) )
	{
		if ( pNeighbour->m_nProtocol == PROTOCOL_DC )
		{
			pDCNeighbour = static_cast< CDCNeighbour* >( pNeighbour );
		}
		else
		{
			// Multi-protocol hub?
			return false;
		}
	}

	// Get existing hub by user name
	if ( ! pDCNeighbour )
		pDCNeighbour = DCClients.GetHub( m_sRemoteNick );

	if ( pDCNeighbour )
	{
		return pDCNeighbour->ConnectToMe( m_sRemoteNick );
	}

	// Connect to new hub
	pDCNeighbour = new CDCNeighbour();
	if ( pDCNeighbour )
	{
		if ( pDCNeighbour->ConnectTo( &m_pServer.sin_addr, ntohs( m_pServer.sin_port ), false ) )
		{
			return false;
		}

		// Can't connect
		delete pDCNeighbour;
	}

	return false;
}

bool CDCClient::ConnectTo(const in_addr* pAddress, uint16_t nPort)
{
	std::wstring sHost = WideFromAscii( inet_ntoa( *pAddress ) );

	if ( CTransfer::ConnectTo( pAddress, nPort ) )
	{
		UVWakeup.Watch( m_hSocket, &Network, UV_READABLE | UV_WRITABLE );

	}
	else
	{
		return false;
	}

	DCClients.Add( this );

	return true;
}

void CDCClient::AttachTo(CConnection* pConnection)
{
	CTransfer::AttachTo( pConnection );

	m_tConnected = uv_hrtime();

	DCClients.Add( this );
}

void CDCClient::Close(const wchar_t* pszReason)
{
	m_bLogin = false;

	m_mInput.pLimit = nullptr;
	m_mOutput.pLimit = nullptr;

	CTransfer::Close( pszReason );
}

void CDCClient::Remove()
{
	Close();

	DetachUpload();
	DetachDownload();

	delete this;
}

bool CDCClient::IsOnline() const
{
	return m_bConnected && m_bLogin;
}

bool CDCClient::IsDownloading() const
{
	return m_pDownloadTransfer &&
		( m_pDownloadTransfer->m_nState == dtsDownloading ||
		  m_pDownloadTransfer->m_nState == dtsTiger );
}

bool CDCClient::IsUploading() const
{
	return m_pUploadTransfer &&
		m_pUploadTransfer->m_nState >= upsUploading;
}

bool CDCClient::IsIdle() const
{
	return ( ! m_pDownloadTransfer || m_pDownloadTransfer->IsIdle() ) &&
		   ( ! m_pUploadTransfer   || m_pUploadTransfer->IsIdle() );
}

bool CDCClient::OnPush()
{
	return Network.OnPush( m_oGUID, this );
}

bool CDCClient::OnConnected()
{
	if ( ! CTransfer::OnConnected() )
		return false;

	Greetings();

	LogOutgoing();

	return OnWrite();
}

void CDCClient::OnDropped()
{
	bool bTransfer = ( m_pDownloadTransfer || m_pUploadTransfer );

	if ( m_pDownloadTransfer )
	{
		m_pDownloadTransfer->OnDropped();
	}

	if ( m_pUploadTransfer )
	{
		m_pUploadTransfer->OnDropped();
	}

	if ( bTransfer )
	{
		Close();
	}
	else if ( m_nState == nrsConnecting )
	{
		Close( L"Unable to initiate a neighbour connection with %s (refused)." );
	}
	else
	{
		Close( L"Neighbour %s dropped the connection unexpectedly." );
	}
}

bool CDCClient::OnRun()
{
	if ( ! CTransfer::OnRun() )
		return false;

	if ( m_pDownloadTransfer )
	{
		if ( ! m_pDownloadTransfer->OnRun() )
			return false;
	}

	if ( m_pUploadTransfer )
	{
		if ( ! m_pUploadTransfer->OnRun() )
			return false;
	}

	if ( ! m_pDownloadTransfer && ! m_pUploadTransfer && ! IsValid() )
	{
		if ( uv_hrtime() > m_tRequest + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull )
		{
			// Delete unused client
			Remove();
			return false;
		}
	}

	return true;
}

bool CDCClient::OnRead()
{
	if ( ! CTransfer::OnRead() )
		return false;

	for ( ;; )
	{
		// Download mode
		if ( IsDownloading() )
		{
			return m_pDownloadTransfer->OnRead();
		}

		// Command mode
		std::string strLine;
		if ( ! ReadCommand( strLine ) )
			break;

		std::string strCommand, strParams;
		std::string::size_type nPos = strLine.find( ' ' );
		if ( nPos != std::string::npos )
		{
			strCommand = strLine.substr( 0, nPos );
			strParams = strLine.substr( nPos + 1 );
		}
		else
			strCommand = strLine;

		if ( ! OnCommand( strCommand, strParams ) )
			return false;
	}

	return true;
}

bool CDCClient::ReadCommand(std::string& strLine)
{
	strLine.clear();

	std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
	CBuffer* pInput = GetInput();

	if ( ! pInput->m_nLength )
		return false;

	uint32_t nLength = 0;
	for ( ; nLength < pInput->m_nLength ; nLength++ )
	{
		if ( pInput->m_pBuffer[ nLength ] == '|' )
			break;
	}

	if ( nLength >= pInput->m_nLength )
		return false;

	strLine.append( (const char*)pInput->m_pBuffer, nLength );

	pInput->Remove( nLength + 1 );

	return true;
}

bool CDCClient::OnWrite()
{
	// Upload mode
	if ( m_pUploadTransfer )
	{
		if ( ! m_pUploadTransfer->OnWrite() )
			return false;
	}

	return CTransfer::OnWrite();
}

bool CDCClient::OnCommand(const std::string& strCommand, const std::string& strParams)
{
	if ( strCommand == "$MyNick" )
	{
		return OnMyNick( strParams );
	}
	else if ( strCommand == "$Lock" )
	{
		return OnLock( strParams );
	}
	else if ( strCommand == "$Supports" )
	{
		return OnSupports( strParams );
	}
	else if ( strCommand == "$Key" )
	{
		return OnKey( strParams );
	}
	else if ( strCommand == "$Direction" )
	{
		return OnDirection( strParams );
	}
	else if ( strCommand == "$ADCGET" )
	{
		return OnADCGet( strParams );
	}
	else if ( strCommand == "$ADCSND" )
	{
		return OnADCSnd( strParams );
	}
	else if ( strCommand == "$Get" )
	{
		return OnGet( strParams );
	}
	else if ( strCommand == "$Send" )
	{
		return OnSend( strParams );
	}
	else if ( strCommand == "$MaxedOut" )
	{
		return OnMaxedOut( strParams );
	}
	else if ( strCommand == "$Error" )
	{
		return OnError( strParams );
	}
	else if (
		strCommand == "$GetZBlock" ||
		strCommand == "$UGetBlock" ||
		strCommand == "$UGetZBlock" ||
		strCommand == "$GetListLen" )
	{
		Write( "$Error Command not supported. Use ADCGET/ADCSND instead|" );
	}
	else
	{
		Write( "$Error Unknown command|" );
	}

	LogOutgoing();

	return OnWrite();
}

bool CDCClient::OnMyNick(const std::string& strParams)
{
	// $MyNick RemoteNick|

	m_sRemoteNick = UTF8Decode( strParams.c_str() );
	DCClients.CreateGUID( m_sRemoteNick, m_oGUID );

	return ! DCClients.Merge( this );
}

bool CDCClient::OnLock(const std::string& strParams)
{
	// $Lock [EXTENDEDPROTOCOL]Challenge Pk=Vendor[Version][Ref=URL]|

	if ( m_sRemoteNick.empty() )
		// $Lock without $MyNick
		return false;

	m_bExtended = ( strParams.substr( 0, 16 ) == "EXTENDEDPROTOCOL" );

	// Reset direction number
	m_bNumberSent = false;
	m_nNumber = GenerateNumber();

	std::string strLock;
	std::string::size_type nPos = strParams.find( " Pk=" );
	if ( nPos != std::string::npos )
	{
		// Good way
		strLock = strParams.substr( 0, nPos );
		//std::string strUserAgent = strParams.substr( nPos + 4 );
	}
	else
	{
		// Bad way
		nPos = strParams.find( ' ' );
		if ( nPos != std::string::npos )
			strLock = strParams.substr( 0, nPos );
		else
			// Very bad way
			strLock = strParams;
	}

	m_bLogin = true;
	m_strKey = DCClients.MakeKey( strLock );

	if ( ! m_bInitiated )
	{
		if ( m_pDownloadTransfer )
		{
			if ( StartDownload() )
				return true;
		}

		if ( Network.OnPush( m_oGUID, this ) )
			return true;

		return Handshake();
	}

	return true;
}

bool CDCClient::OnSupports(const std::string& strParams)
{
	// $Supports [option1]...[optionN]

	m_bExtended = true;

	m_oFeatures.clear();
	std::wstring strFeatures = WideFromAscii( strParams.c_str() );
	for ( ; ! strFeatures.empty(); )
	{
		size_t nSpaceEnd = strFeatures.find( L' ' );
		std::wstring strFeature = ( nSpaceEnd == std::wstring::npos ) ? strFeatures : strFeatures.substr( 0, nSpaceEnd );
		strFeatures = strFeatures.substr( std::min( size_t(  strFeature.length() + 1  ), strFeatures.size() ) );
		if ( strFeature.empty() )
			continue;
		for ( auto& ch : strFeature ) ch = RazaToLower16( ch );
		if ( std::find( m_oFeatures.begin(), m_oFeatures.end(), strFeature ) == m_oFeatures.end() )
		{
			m_oFeatures.push_back( strFeature );
		}				
	}

	return true;
}

bool CDCClient::OnKey(const std::string& strParams)
{
	// $Key key

	std::string sKey = DCClients.MakeKey( GenerateLock() );
	if ( sKey != strParams )
		// Wrong key
		return false;

	// Right key
	m_bKey = true;

	if ( m_bInitiated )
		return Handshake();

	return StartDownload();
}

bool CDCClient::StartDownload()
{
	if ( ! m_bKey )
		// Need a key
		return Handshake();

	if ( CanDownload() )
	{
		// Start download
		DetachUpload();
		return m_pDownloadTransfer->OnConnected();
	}

	// Can't download
	Close();

	return true;
}

bool CDCClient::OnDirection(const std::string& strParams)
{
	// $Direction (Download|Upload) Number

	std::string::size_type nPos = strParams.find( ' ' );
	if ( nPos == std::string::npos )
		// Invalid command
		return false;
	std::string strDirection = strParams.substr( 0, nPos );
	if ( strDirection == "Download" )
		m_bDirection = TRI_TRUE;
	else if ( strDirection == "Upload" )
		m_bDirection = TRI_FALSE;
	else
		// Invalid command
		return false;

	m_nRemoteNumber = atoi( strParams.substr( nPos + 1 ).c_str() );
	if ( m_nRemoteNumber < 0 || m_nRemoteNumber > 0x7FFF )
	{
		// Invalid number
		return false;
	}

	if ( m_bNumberSent )
	{
		if ( m_nRemoteNumber == m_nNumber )
			// Same numbers
			return false;
	}
	else
	{
		// Change number until its differ from remote one
		while ( m_nRemoteNumber == m_nNumber )
		{
			m_nNumber = GenerateNumber();
		}
	}

	return true;
}

static bool ParseADCParams(const std::string& strParams,
	std::string& strType, std::string& strFilename,
	uint64_t& nOffset, uint64_t& nLength, std::string& strOptions)
{
	std::string::size_type nPos1 = strParams.find( ' ' );
	if ( nPos1 == std::string::npos ) return false;
	strType = strParams.substr( 0, nPos1 );
	std::string::size_type nPos2 = strParams.find( ' ', nPos1 + 1 );
	if ( nPos2 == std::string::npos ) return false;
	strFilename = strParams.substr( nPos1 + 1, nPos2 - nPos1 - 1 );
	std::string::size_type nPos3 = strParams.find( ' ', nPos2 + 1 );
	if ( nPos3 == std::string::npos ) return false;
	std::string strOffset = strParams.substr( nPos2 + 1, nPos3 - nPos2 - 1 );
	std::string::size_type nPos4 = strParams.find( ' ', nPos3 + 1 );
	std::string strLength;
	if ( nPos4 == std::string::npos )
		strLength = strParams.substr( nPos3 + 1 );
	else
	{
		strLength = strParams.substr( nPos3 + 1, nPos4 - nPos3 - 1 );
		strOptions = strParams.substr( nPos4 + 1 );
	}
	if ( std::sscanf( strOffset.c_str(), "%" SCNu64, &nOffset ) != 1 ) return false;
	if ( std::sscanf( strLength.c_str(), "%" SCNu64, &nLength ) != 1 ) return false;
	return true;
}

bool CDCClient::OnADCGet(const std::string& strParams)
{
	// $ADCGET (list|file|tthl) Filename Offset Length [ZL1]

	std::string strType, strFilename, strOptions;
	uint64_t nOffset, nLength;
	if ( ! ParseADCParams( strParams, strType, strFilename, nOffset, nLength, strOptions ) )
		return false;
	if ( CanUpload() )
	{
		// Start uploading...
		DetachDownload();

		if ( ! m_pUploadTransfer )
			m_pUploadTransfer = new CUploadTransferDC( this );
		if ( ! m_pUploadTransfer )
			// Out of memory
			return false;

		m_pUploadTransfer->m_sRemoteNick = m_sRemoteNick;

		// Start upload
		return m_pUploadTransfer->OnUpload( strType, strFilename, nOffset, nLength, strOptions );
	}

	// Unexpected request
	DetachUpload();

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Got $ADCGET but can't uplod!\n" );
	#else
	;
	#endif

	return false;
}

bool CDCClient::OnADCSnd(const std::string& strParams)
{
	// $ADCSND (list|file|tthl) Filename Offset Length [ZL1]

	std::string strType, strFilename, strOptions;
	uint64_t nOffset, nLength;
	if ( ! ParseADCParams( strParams, strType, strFilename, nOffset, nLength, strOptions ) )
		return false;
	if ( CanDownload() )
	{
		// Start downloading...
		return m_pDownloadTransfer->OnDownload( strType, strFilename, nOffset, nLength, strOptions );
	}

	// Unexpected request
	DetachDownload();

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Got $ADCSND but can't download!\n" );
	#else
	;
	#endif

	return false;
}

bool CDCClient::OnGet(const std::string& strParams)
{
	// $Get Filename$Offset|
	// Offset counted from 1.

	std::string::size_type nPos1 = strParams.find( '$' );
	if ( nPos1 == std::string::npos )
		// Invalid command
		return false;
	std::string strFilename = strParams.substr( 0, nPos1 );
	std::string strOffset = strParams.substr( nPos1 + 1 );

	uint64_t nOffset;
	if ( std::sscanf( strOffset.c_str(), "%" SCNu64, &nOffset ) != 1 || nOffset < 1 )
		// Invalid command
		return false;
	nOffset--;

	if ( CanUpload() )
	{
		// Start uploading...
		DetachDownload();

		if ( ! m_pUploadTransfer )
			m_pUploadTransfer = new CUploadTransferDC( this );
		if ( ! m_pUploadTransfer )
			// Out of memory
			return false;

		m_pUploadTransfer->m_sRemoteNick = m_sRemoteNick;

		// Start upload
		return m_pUploadTransfer->OnUpload( "get", strFilename, nOffset, SIZE_UNKNOWN, "" );
	}

	// Unexpected request
	DetachUpload();

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Got $Get but can't uplod!\n" );
	#else
	;
	#endif

	return false;
}

bool CDCClient::OnSend(const std::string& strParams)
{
	// $Send|

	if ( ! m_pUploadTransfer || ! strParams.empty() )
		return false;

	// Start upload
	return m_pUploadTransfer->OnUpload( "send", "", SIZE_UNKNOWN, SIZE_UNKNOWN, "" );
}

bool CDCClient::OnMaxedOut(const std::string& strParams)
{
	// No free upload slots
	// $MaxedOut[ QueuePosition]|

	if ( m_pDownloadTransfer )
	{
		if ( strParams.empty() )
			return m_pDownloadTransfer->OnBusy();

		return m_pDownloadTransfer->OnQueue( atoi( strParams.c_str() ) );
	}

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Got $MaxedOut but have no downloads!\n" );
	#else
	;
	#endif

	return true;
}

bool CDCClient::OnError(const std::string& strParams)
{
	// $Error Error message|

	if ( m_pDownloadTransfer )
	{
		if ( ! m_pDownloadTransfer->OnError() )
			return false;
	}

	#ifndef NDEBUG
	fprintf( stderr, "[DC++] Got $Error: \"%s\"\n", strParams.c_str() );
	#else
	;
	#endif
	strParams;

	return true;
}

bool CDCClient::Greetings()
{
	assert( IsValid() );
	assert( ! m_sNick.empty() );

	Write( "$MyNick " );
	Write( m_sNick );
	Write( "|" );

	std::string sLock = GenerateLock();

	Write( "$Lock " );
	Write( sLock.c_str(), sLock.size() );
	Write( " Pk=Shareaza/" );
	Write( theApp.m_sVersion );
	Write( "|" );

	return true;
}

void CDCClient::AttachDownload(CDownloadTransferDC* pTransfer)
{
	m_pDownloadTransfer = pTransfer;

	pTransfer->m_tConnected = m_tConnected;

	// Get nick from connected hub
	std::unique_lock< decltype(Network.m_pSection) > oLock( Network.m_pSection, std::defer_lock );
	if ( oLock.try_lock_for( std::chrono::milliseconds(250) ) )
	{
		if ( CDownloadSource* pSource = pTransfer->GetSource() )
		{
			CNeighbour* pNeighbour = Neighbours.Get( pSource->m_pServerAddress );
			if ( pNeighbour &&
				 pNeighbour->m_nProtocol == m_nProtocol &&
				 pNeighbour->m_nState == nrsConnected )
			{
				m_sNick = static_cast< CDCNeighbour* >( pNeighbour )->m_sNick;
			}
		}
	}
	m_sNick = DCClients.CreateNick( m_sNick.c_str() );

	StartDownload();
}

void CDCClient::OnDownloadClose()
{
	bool bDownloading = IsDownloading();
	bool bIdle = IsIdle();

	m_pDownloadTransfer = nullptr;

	m_mInput.pLimit = &Settings.Bandwidth.Request;

	if ( bDownloading )
	{
		// Bad close
		Close();
	}
	else if ( bIdle )
	{
		// Grace close - lets start next download if any
		Network.OnPush( m_oGUID, this );
	}
}

void CDCClient::OnUploadClose()
{
	bool bUploading = IsUploading();

	m_pUploadTransfer = nullptr;

	m_mOutput.pLimit = &Settings.Bandwidth.Request;

	if ( bUploading )
	{
		Close();
	}
}

void CDCClient::DetachDownload()
{
	if ( m_pDownloadTransfer != nullptr )
	{
		m_pDownloadTransfer->Close( TRI_UNKNOWN );
		assert( m_pDownloadTransfer == nullptr );
	}
}

void CDCClient::DetachUpload()
{
	if ( m_pUploadTransfer != nullptr )
	{
		m_pUploadTransfer->Close();
		assert( m_pUploadTransfer == nullptr );
	}
}

bool CDCClient::Handshake()
{
	if ( ! m_bInitiated )
	{
		Greetings();
	}

	Write( DC_CLIENT_SUPPORTS );

	std::wstring strDirection;
	strDirection = std::format( L"$Direction {} {}|", 
		( m_pDownloadTransfer ? L"Download" : L"Upload" ), 
		 m_nNumber  );
	Write( strDirection );

	m_bNumberSent = true;

	if ( ! m_strKey.empty() )
	{
		Write( "$Key " );
		Write( m_strKey.c_str(), m_strKey.size() );
		Write( "|" );
	}

	LogOutgoing();

	return OnWrite();
}

bool CDCClient::SendCommand(const std::wstring& strSend)
{
	Write( strSend );

	LogOutgoing();

	return OnWrite();
}

