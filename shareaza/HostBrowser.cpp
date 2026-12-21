#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Download.h"
#include "Downloads.h"
#include "EDClient.h"
#include "EDClients.h"
#include "EDPacket.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "GProfile.h"
#include "HostBrowser.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHit.h"
#include "ShareazaURL.h"
#include "SharedFile.h"
#include "Transfers.h"
#include "VendorCache.h"
#include "XML.h"


//////////////////////////////////////////////////////////////////////
// CHostBrowser construction

CHostBrowser::CHostBrowser(PROTOCOLID nProtocol, IN_ADDR* pAddress, uint16_t nPort, BOOL bMustPush, const Hashes::Guid& oClientID, const std::wstring& sNick)
	: m_pProfile	( NULL )
	, m_bNewBrowse	( FALSE )
	, m_nPort		( nPort )
	, m_oClientID	( oClientID )
	, m_bMustPush	( bMustPush )
	, m_bCanPush	( m_oClientID.isValid() )
	, m_tPushed		( 0ul )
	, m_bConnect	( FALSE )
	, m_nHits		( 0 )
	, m_pVendor		( NULL )
	, m_bDeflate	( FALSE )
	, m_nReceived	( 0ul )
	, m_pBuffer		( new CBuffer() )
	, m_pInflate	( NULL )
	, m_sNick		( sNick )
{
	if ( pAddress )
		m_pAddress = *pAddress;
	else
		m_pAddress.s_addr = INADDR_NONE;

	m_nProtocol = nProtocol;
}

CHostBrowser::~CHostBrowser()
{
	Stop();

	delete m_pProfile;
	delete m_pBuffer;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser browse control

BOOL CHostBrowser::Browse()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	m_sAddress = WideFromAscii( inet_ntoa( m_pAddress ) );
	m_sServer = protocolAbbr[ ( ( m_nProtocol == PROTOCOL_ANY ) ? PROTOCOL_NULL : m_nProtocol ) ];
	m_pVendor = VendorCache.Lookup( m_sServer.c_str() );

	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		Settings.Gnutella1.EnableToday = true;
		break;
	case PROTOCOL_G2:
		Settings.Gnutella2.EnableToday = true;
		break;
	case PROTOCOL_ED2K:
		Settings.eDonkey.EnableToday = true;
		break;
	case PROTOCOL_DC:
		Settings.DC.EnableToday = true;
		break;
	default:
		;
	}

	// ED2K Clients have their connection controlled by ED2KClient.
	// (One connection used for many things)
	if ( m_nProtocol == PROTOCOL_ED2K )
	{
		// Lock this object until we are finished with it
		CQuickLock oCEDClientsLock( EDClients.m_pSection );

		SOCKADDR_IN* pServer = NULL; // TODO: Add push connections
		CEDClient* pClient = EDClients.Connect( m_pAddress.s_addr, m_nPort,
			( pServer ? &pServer->sin_addr : NULL ),
			( pServer ? pServer->sin_port : 0 ), m_oClientID );

		if ( pClient && pClient->m_bConnected )
		{
			// Send browse request
			CEDPacket* pPacket = CEDPacket::New( ED2K_C2C_ASKSHAREDDIRS );
			if ( pPacket )
				pClient->Send( pPacket );
		}
		else if ( ! pClient || ! pClient->Connect() )
		{
			wprintf( L"Unable to initiate a connection to %s to browse user.\n", m_sAddress.c_str() );

			return FALSE;
		}
	}
	else if ( m_nProtocol == PROTOCOL_DC )
	{
		CShareazaURL oURL;
		oURL.m_nProtocol		= PROTOCOL_DC;
		oURL.m_nAction			= CShareazaURL::uriDownload;
		oURL.m_pServerAddress	= m_pAddress;
		oURL.m_pIPv6ServerAddress= m_pAddressIPv6;
		oURL.m_nServerPort		= m_nPort;
		oURL.m_sLogin			= m_sNick;
		oURL.m_sName = std::format( L"Files of {}.xml.bz2",  SafeFilename( m_sNick ).c_str()  );
		oURL.m_sURL = std::format( L"dchub://{}@{}:{}/files.xml.bz2",  URLEncode( m_sNick.c_str() ).c_str(),  WideFromAscii( inet_ntoa( m_pAddress  ) ).c_str(),  m_nPort  );

		CDownload *Download = Downloads.Add( oURL );
		if ( Download )
			Download->Rename( oURL.m_sName );

		return ( Download != NULL );
	}
	else
	{
		if ( IsValid() )
			return FALSE;

		if ( m_bMustPush )
		{
			if ( SendPush( FALSE ) )
			{
				wprintf( L"Sent a push request to %s to browse user.\n", m_sAddress.c_str() );
			}
			else
			{
				wprintf( L"Unable to send a push request to %s to browse user.\n", m_sAddress.c_str() );

				return FALSE;
			}
		}
		else
		{
			if ( ConnectTo( &m_pAddress, m_nPort ) )
			{
				wprintf( L"Initiating a connection to %s to browse user...\n", m_sAddress.c_str() );
			}
			else
			{
				wprintf( L"Unable to initiate a connection to %s to browse user.\n", m_sAddress.c_str() );

				return FALSE;
			}
		}
	}

	m_nState	= hbsConnecting;
	m_nHits		= 0;

	delete m_pProfile;
	m_pProfile = NULL;

	return TRUE;
}

void CHostBrowser::Stop(BOOL bCompleted)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( bCompleted )
	{
		wprintf( L"Finished browsing user %s, %i files found.\n", m_sAddress.c_str(), m_nHits );
	}
	else if ( IsValid() )
	{
		wprintf( L"Closing browse user connection to %s.\n", m_sAddress.c_str() );
	}

	m_nState	= hbsNull;
	m_tPushed	= 0;

	if ( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC )
	{
		CTransfer::Close();
	}

	RazaCompression::InflateStreamCleanup( m_pInflate );
}

BOOL CHostBrowser::IsBrowsing() const
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	return m_nState != hbsNull;
}

float CHostBrowser::GetProgress() const
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nState != hbsContent || m_nLength == 0 || m_nLength == SIZE_UNKNOWN ) return 0.0f;

	return (float)( (double)m_nReceived / (double)m_nLength );
}

void CHostBrowser::OnQueryHits(CQueryHit* pHits)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	m_bCanPush	= TRUE;
	m_oClientID	= pHits->m_oClientID;

	for ( CQueryHit* pCount = pHits ; pCount ; pCount = pCount->m_pNext )
		m_nHits++;

	Network.OnQueryHits( pHits );
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser event handling

BOOL CHostBrowser::OnConnected()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	CTransfer::OnConnected();

	SendRequest();

	return TRUE;
}

BOOL CHostBrowser::OnRead()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	// ED2K connections aren't handled here- they are in ED2KClient
	if ( m_nProtocol == PROTOCOL_ED2K || m_nProtocol == PROTOCOL_DC ) return TRUE;

	if ( ! IsInputExist() || ! IsOutputExist() ) return TRUE;

	CTransfer::OnRead();

	switch ( m_nState )
	{
	case hbsRequesting:
		if ( ! ReadResponseLine() ) return FALSE;
		if ( m_nState != hbsHeaders ) break;

	case hbsHeaders:
		if ( ! ReadHeaders() ) return FALSE;
		if ( m_nState != hbsContent ) break;

	case hbsContent:
		return ReadContent();

	}

	return TRUE;
}

void CHostBrowser::OnDropped()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC )
	{
		if ( ! IsValid() ) return;

		if ( m_nState == hbsConnecting )
		{
			wprintf( L"Unable to initiate a connection to %s to browse user.\n", m_sAddress.c_str() );

			if ( ! m_tPushed && SendPush( TRUE ) )
				return;
		}
		else
		{
			if ( m_nLength == SIZE_UNKNOWN )
			{
				m_nLength = GetInputLength();
				ReadContent();
				return;
			}

			wprintf( L"Browse user connection to %s was dropped.\n", m_sAddress.c_str() );
		}
	}

	Stop();
}

BOOL CHostBrowser::OnRun()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	CTransfer::OnRun();

	uint32_t nNow = GetTickCount();

	switch ( m_nState )
	{
	case hbsConnecting:
		if ( nNow - m_tConnected > Settings.Connection.TimeoutConnect * 2 )
		{
			OnDropped();
			return FALSE;
		}
		break;
	case hbsRequesting:
	case hbsHeaders:
		if ( nNow - m_tConnected > Settings.Connection.TimeoutHandshake * 3 )
		{
			wprintf( L"Closing browse user connection %s due to lack of traffic.\n", m_sAddress.c_str() );
			Stop();
			return FALSE;
		}
		break;
	case hbsContent:
		if ( nNow - m_mInput.tLast > Settings.Connection.TimeoutTraffic )
		{
			wprintf( L"Closing browse user connection %s due to lack of traffic.\n", m_sAddress.c_str() );
			Stop();
			return FALSE;
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser push handling

BOOL CHostBrowser::SendPush(BOOL bMessage)
{
	// ED2K connections aren't handled here- they are in ED2KClient
	if ( m_nProtocol == PROTOCOL_ED2K || m_nProtocol == PROTOCOL_DC )
		 return FALSE;

	if ( ! m_bCanPush ) return FALSE;

	if ( Network.SendPush( m_oClientID, 0 ) )
	{
		CTransfer::Close();
		m_tPushed = GetTickCount();

		if ( bMessage )
			wprintf( L"Sent a push request to %s to browse user.\n", m_sAddress.c_str() );

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

BOOL CHostBrowser::OnPush(const Hashes::Guid& oClientID, CConnection* pConnection)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nProtocol == PROTOCOL_ED2K ||
		 m_nProtocol == PROTOCOL_DC ||
		 m_tPushed == 0 ||
		 IsValid() ||
		 ! pConnection->IsValid() ||
		 ! validAndEqual( m_oClientID, oClientID ) )
		 return FALSE;

	AttachTo( pConnection );

	m_pAddress	= m_pHost.sin_addr;
	m_pAddressIPv6 =  m_pHostIPv6.sin6_addr;
	m_nPort		= htons( m_pHost.sin_port );

	SendRequest();

	return TRUE;
}

BOOL CHostBrowser::OnNewFile(const CLibraryFile* pFile)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nProtocol == PROTOCOL_DC && ! m_sNick.empty() )
	{
		std::wstring sName;
		sName = std::format( L"Files of {}.xml.bz2",  SafeFilename( m_sNick ).c_str()  );
		if ( sName == pFile->m_sName )
		{
			CQueryHit* pHits = NULL;

			if ( LoadDC( pFile->GetPath().c_str(), pHits ) )
			{
				if ( pHits != NULL )
				{
					OnQueryHits( pHits );
				}

				DeleteFileEx( pFile->GetPath().c_str(), TRUE, TRUE, TRUE );
			}

			return TRUE;
		}
	}
	return FALSE;
}

BOOL CHostBrowser::LoadDC(const wchar_t* pszFile, CQueryHit*& pHits)
{
	CRazaFile pFile;
	if ( ! pFile.Open( pszFile, CRazaFile::modeRead | CRazaFile::shareDenyWrite ) )
		// File open error
		return FALSE;

	UINT nInSize = (UINT)pFile.GetLength();
	if ( ! nInSize )
		// Empty file
		return FALSE;

	CBuffer pBuffer;
	if ( ! pBuffer.EnsureBuffer( nInSize ) )
		// Out of memory
		return FALSE;

	if ( pFile.Read( pBuffer.GetData(), nInSize ) != nInSize )
		// File read error
		return FALSE;
	pBuffer.m_nLength = nInSize;

	if ( ! RazaCompression::UnBZip( pBuffer ) )
		// Decompression error
		return FALSE;

	auto_ptr< CXMLElement > pXML ( CXMLElement::FromString( pBuffer.ReadString( pBuffer.m_nLength, CP_UTF8 ).c_str(), TRUE ) );
	if ( ! pXML.get() )
		// XML decoding error
		return FALSE;

	// <FileListing Version="1" CID="SKCB4ZF4PZUDF7RKQ5LX6SVAARQER7QEVELZ2TY" Base="/" Generator="DC++ 0.762">

	if ( ! pXML->IsNamed( L"FileListing" ) )
		// Invalid XML file format
		return FALSE;

//	CString sTitle = pXML->GetAttributeValue( _T("CID") );

	return LoadDCDirectory( pXML.get(), pHits );
}

BOOL CHostBrowser::LoadDCDirectory(CXMLElement* pRoot, CQueryHit*& pHits)
{
	for ( POSITION pos = pRoot->GetElementIterator() ; pos ; )
	{
		CXMLElement* pElement = pRoot->GetNextElement( pos );
		if ( pElement->IsNamed( L"Directory" ) )
		{
			// <Directory Name="Downloads">

			if ( ! LoadDCDirectory( pElement, pHits ) )
				return FALSE;
		}
		else if ( pElement->IsNamed( L"File" ) )
		{
			// <File Name="music.mp3" Size="100000" TTH="3A6D6T2NDRLU6BGSTSJNW3R3QWTV6A44M6AGXMA"/>

			std::wstring sName = pElement->GetAttributeValue( L"Name" );
			QWORD nSize;
			if ( _stscanf( pElement->GetAttributeValue( L"Size" ).c_str(), L"%I64u", &nSize ) != 1 )
				nSize = SIZE_UNKNOWN;
			std::wstring sTiger = pElement->GetAttributeValue( L"TTH" );

			if ( sName.empty() || nSize == SIZE_UNKNOWN )
				return FALSE;

			if ( CQueryHit* pHit = new CQueryHit( PROTOCOL_DC ) )
			{
				pHit->m_sName		= sName;
				pHit->m_nSize		= nSize;
				pHit->m_bSize		= TRUE;
				pHit->m_oTiger.fromString( sTiger.c_str() );
				pHit->m_bBrowseHost	= TRUE;
				pHit->m_sNick		= m_sNick;
				pHit->m_bBusy		= TRI_FALSE;
				pHit->m_bPush		= TRI_TRUE;
				pHit->m_pAddress	= m_pAddress;
				pHit->m_pAddressIPv6= m_pAddressIPv6;
				pHit->m_nPort		= m_nPort;
				pHit->m_pVendor		= m_pVendor ? m_pVendor : VendorCache.m_pNull;

				pHit->Resolve();

				pHit->m_pNext = pHits;
				pHits = pHit;
			}
		}
	}
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser send request

void CHostBrowser::SendRequest()
{
	if ( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC )
	{
		if ( ! IsValid() ) return;

		if ( m_bNewBrowse )
		{
			Write( _P("GET /gnutella/browse/v1 HTTP/1.1\r\n") );
		}
		else
		{
			if ( Settings.Downloads.RequestHTTP11 )
				Write( _P("GET / HTTP/1.1\r\n") );
			else
				Write( _P("GET / HTTP/1.0\r\n") );
		}

		std::wstring strHeader = Settings.SmartAgent();

		if ( strHeader.length() )
		{
			Write( _P("User-Agent: ") );
			Write( strHeader );
			Write( _P("\r\n") );
		}

		Write( _P("Accept: text/html, application/x-gnutella-packets, application/x-gnutella2\r\n") );

		Write( _P("Accept-Encoding: deflate\r\n") );

		Write( _P("Connection: close\r\n") );

		strHeader = std::format( L"Host: {}:{}\r\n\r\n",  m_sAddress.c_str(), 
			htons( m_pHost.sin_port )  );
		Write( strHeader );

		LogOutgoing();

		OnWrite();

		m_nProtocol	= PROTOCOL_ANY;
	}

	m_nState	= hbsRequesting;
	m_bDeflate	= FALSE;
	m_nLength	= SIZE_UNKNOWN;
	m_bConnect	= TRUE;

	m_mInput.pLimit = m_mOutput.pLimit = &Settings.Bandwidth.Downloads;

	wprintf( L"Sent browse user request to %s...\n", m_sAddress.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser read response line

BOOL CHostBrowser::ReadResponseLine()
{
	assert( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC );

	std::wstring strLine, strCode, strMessage;

	if ( ! Read( strLine ) ) return TRUE;
	if ( strLine.empty() ) return TRUE;

	wprintf( L"%s >> %s\n", m_sAddress.c_str(), strLine.c_str() );

	if ( strLine.length() > HTTP_HEADER_MAX_LINE ) strLine = L"#LINE_TOO_LONG#";

	if ( strLine.length() >= 12 && strLine.substr( 0,  9  ) == L"HTTP/1.1 " )
	{
		strCode		= strLine.substr( (std::min)( size_t(  9 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( (std::min)( size_t(  12  ), strLine.size() ) );
	}
	else if ( strLine.length() >= 12 && strLine.substr( 0,  9  ) == L"HTTP/1.0 " )
	{
		strCode		= strLine.substr( (std::min)( size_t(  9 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( (std::min)( size_t(  12  ), strLine.size() ) );
	}
	else if ( strLine.length() >= 8 && strLine.substr( 0,  4  ) == L"HTTP" )
	{
		strCode		= strLine.substr( (std::min)( size_t(  5 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( (std::min)( size_t(  8  ), strLine.size() ) );
	}
	else
	{
		wprintf( L"UNKNOWN BROWSE RESPONSE: %s: %s\n", m_sAddress.c_str(), strLine.c_str() );
		wprintf( L"Browse host %s responded with an invalid HTTP response.\n", m_sAddress.c_str() );
		Stop();
		return FALSE;
	}

	if ( strCode == L"200" || strCode == L"206" )
	{
		m_nState = hbsHeaders;
	}
	else
	{
		strMessage.erase( 0, strMessage.find_first_not_of( L" \t\r\n" ) );
		if ( strMessage.length() > 256 ) strMessage = L"No Message";

		wprintf( L"Browse host %s responded with code %s (%s).\n", m_sAddress.c_str(), strCode.c_str(), strMessage.c_str() );

		Stop();
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser read headers

BOOL CHostBrowser::OnHeaderLine(std::wstring& strHeader, std::wstring& strValue)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	assert( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC );

	if ( ! CTransfer::OnHeaderLine( strHeader, strValue ) )
		return FALSE;

	if ( _wcsicmp( strHeader.c_str(), L"Server" ) == 0 )
	{
		m_pVendor = VendorCache.LookupByName( strValue.c_str() );
		m_sServer = strValue;
		if ( m_sServer.length() > 64 ) m_sServer = m_sServer.substr( 0,  64  );
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Content-Type" ) == 0 )
	{
		if ( _wcsicmp( strValue.c_str(), L"application/x-gnutella-packets" ) == 0 )
			m_nProtocol = PROTOCOL_G1;
		else if ( _wcsicmp( strValue.c_str(), L"application/x-gnutella2" ) == 0 )
			m_nProtocol = PROTOCOL_G2;
		else if ( _wcsicmp( strValue.c_str(), L"application/x-shareaza" ) == 0 )
			m_nProtocol = PROTOCOL_G2;
		else if ( _wcsicmp( strValue.c_str(), L"text/html" ) == 0 )
			m_nProtocol = PROTOCOL_NULL;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Content-Encoding" ) == 0 )
	{
		m_bDeflate = _wcsicmp( strValue.c_str(), L"deflate" ) == 0;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Content-Length" ) == 0 )
	{
		_stscanf( strValue.c_str(), L"%I64u", &m_nLength );
	}

	return TRUE;
}

BOOL CHostBrowser::OnHeadersComplete()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nState == hbsContent )
		return TRUE;

	if ( m_nProtocol == PROTOCOL_ANY || m_nLength == 0 )
	{
		wprintf( L"Browse host %s responded with an unrecognised response, and may not support user/host browsing.\n", m_sAddress.c_str() );
		Stop();
		return FALSE;
	}

	m_nState		= hbsContent;
	m_nReceived		= 0ul;
	m_pBuffer->Clear();
	m_mInput.tLast	= GetTickCount();

	wprintf( L"Receiving content from browse host %s (%s)\n", m_sAddress.c_str(), protocolNames[ m_nProtocol == PROTOCOL_NULL ? PROTOCOL_HTTP : m_nProtocol ] );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser read content

BOOL CHostBrowser::ReadContent()
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	if ( m_nProtocol != PROTOCOL_ED2K && m_nProtocol != PROTOCOL_DC )
	{
		if ( m_nReceived < m_nLength )
		{
			CLockedBuffer pInput( GetInput() );

			uint32_t nVolume = min( m_nLength - m_nReceived, pInput->m_nLength );
			m_nReceived += nVolume;

			if ( m_bDeflate )
			{
				// Try to decompress the stream
				if( !RazaCompression::InflateStreamTo( *pInput, *m_pBuffer, m_pInflate ) )
				{
					Stop();			// Clean up
					return FALSE;	// Report failure
				}
			}
			else
			{
				m_pBuffer->AddBuffer( pInput, nVolume );
			}
		}
	}

	switch ( m_nProtocol )
	{
	case PROTOCOL_NULL:
		if ( ! StreamHTML() ) return FALSE;
		break;
	case PROTOCOL_G1:
		if ( ! StreamPacketsG1() ) return FALSE;
		break;
	case PROTOCOL_G2:
		if ( ! StreamPacketsG2() ) return FALSE;
		break;
	case PROTOCOL_ED2K:
		// Skip
		break;
	case PROTOCOL_DC:
		// Skip
		break;
	default:
		;
	}

	if ( m_nReceived < m_nLength ) return TRUE;

	Stop( TRUE );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser packet streaming

BOOL CHostBrowser::StreamPacketsG1()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_nProtocol == PROTOCOL_G1 );

	BOOL bSuccess = TRUE;
	for ( ; bSuccess ; )
	{
		GNUTELLAPACKET* pPacket = (GNUTELLAPACKET*)m_pBuffer->m_pBuffer;
		if ( m_pBuffer->m_nLength < sizeof(*pPacket) ) break;

		uint32_t nLength = sizeof(*pPacket) + pPacket->m_nLength;

		if ( pPacket->m_nLength < 0 || nLength >= (uint32_t)Settings.Gnutella.MaximumPacket * 8 )
		{
			wprintf( L"Error decoding Gnutella packets from browse host %s.\n", m_sAddress.c_str() );
			Stop();
			return FALSE;
		}

		if ( m_pBuffer->m_nLength < nLength ) break;

		CG1Packet* pPacketObject = CG1Packet::New( pPacket );

		try
		{
			bSuccess = OnPacket( pPacketObject );
		}
		catch ( const CRazaException& )
		{
			// Ignore parse errors (malformed data)
		}

		pPacketObject->Release();

		m_pBuffer->Remove( nLength );
	}

	if ( ! bSuccess ) Stop();

	return bSuccess;
}

BOOL CHostBrowser::StreamPacketsG2()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_nProtocol == PROTOCOL_G2 );

	while ( CG2Packet* pPacket = CG2Packet::ReadBuffer( m_pBuffer ) )
	{
		BOOL bSuccess = FALSE;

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
		{
			Stop();
			return FALSE;
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser packet interpreter

BOOL CHostBrowser::OnPacket(CG1Packet* pPacket)
{
	if ( pPacket->m_nType != G1_PACKET_HIT || pPacket->m_nLength <= 27 )
		return TRUE;

	CQueryHit* pHits = CQueryHit::FromG1Packet( pPacket );

	if ( pHits == NULL )
	{
		wprintf( L"Error decoding Gnutella packets from browse host %s.\n", m_sAddress.c_str() );
		return FALSE;
	}

	OnQueryHits( pHits );

	return TRUE;
}

BOOL CHostBrowser::OnPacket(CG2Packet* pPacket)
{
	switch( pPacket->m_nType )
	{
	case G2_PACKET_HIT:
		if ( CQueryHit* pHits = CQueryHit::FromG2Packet( pPacket ) )
			OnQueryHits( pHits );
		else
		{
			wprintf( L"Error decoding Gnutella packets from browse host %s.\n", m_sAddress.c_str() );
			return FALSE;
		}
		break;

	case G2_PACKET_PHYSICAL_FOLDER:
		break;

	case G2_PACKET_VIRTUAL_FOLDER:
		break;

	case G2_PACKET_PROFILE_DELIVERY:
		OnProfilePacket( pPacket );
		break;

	case G2_PACKET_PROFILE_AVATAR:
		break;

#ifdef _DEBUG
	default:
		std::wstring tmp;
		tmp = std::format( L"Unknown Browse packet from {}:{}.", 
			WideFromAscii( inet_ntoa( m_pHost.sin_addr  ) ).c_str(), 
			htons( m_pHost.sin_port )  );
		pPacket->Debug( tmp.c_str() );
#endif // _DEBUG
	}

	return TRUE;
}

void CHostBrowser::OnProfilePacket(CG2Packet* pPacket)
{
	G2_PACKET nType;
	uint32_t nLength;

	while ( pPacket->ReadPacket( nType, nLength ) )
	{
		uint32_t nOffset = pPacket->m_nPosition + nLength;

		if ( nType == G2_PACKET_XML )
		{
			CXMLElement* pXML = CXMLElement::FromString( pPacket->ReadString( nLength ).c_str(), TRUE );

			if ( pXML != NULL )
			{
				if ( m_pProfile == NULL ) m_pProfile = new CGProfile();
				if ( m_pProfile && ! m_pProfile->FromXML( pXML ) ) delete pXML;
				if ( m_pProfile && ! m_pProfile->IsValid() )
				{
					delete m_pProfile;
					m_pProfile = NULL;
				}
			}
		}

		pPacket->m_nPosition = nOffset;
	}
}

//////////////////////////////////////////////////////////////////////
// CHostBrowser HTML streaming

BOOL CHostBrowser::StreamHTML()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_nProtocol == PROTOCOL_NULL );

	std::wstring strLine;

	CQueryHit* pHits = NULL;

	while ( m_pBuffer->ReadLine( strLine ) )
	{
		int32_t nPosHTTP = strLine.find(  L"http://"  );

		while ( nPosHTTP >= 0 && strLine.find(  L"/get/"  ) > nPosHTTP )
		{
			std::wstring strURITmp = strLine.substr( (std::min)( size_t(  nPosHTTP  ), strLine.size() ) );
			size_t nStopURI = strURITmp.find_first_of( L"?&\"'<>" );
			std::wstring strURI = ( nStopURI == std::wstring::npos ) ? strURITmp : strURITmp.substr( 0, nStopURI );
			std::wstring strName;
			uint32_t nSize = 0;

			int32_t nPosSize = strLine.find(  L"<TD NOWRAP>"  );

			if ( nPosSize >= 0 && nPosSize < nPosHTTP )
			{
				std::wstring strSizeTmp = strLine.substr( (std::min)( size_t(  nPosSize + 11  ), strLine.size() ) );
				size_t nStopSize = strSizeTmp.find_first_of( L"</" );
				std::wstring strSize = ( nStopSize == std::wstring::npos ) ? strSizeTmp : strSizeTmp.substr( 0, nStopSize );
				float nFloat = 0;

				if ( _stscanf( strSize.c_str(), L"%f", &nFloat ) == 1 && nFloat > 0 )
				{
					if ( strSize.find(  L" GB"  ) != std::wstring::npos )
						nFloat *= 1024*1024*1024;
					else if ( strSize.find(  L" MB"  ) != std::wstring::npos )
						nFloat *= 1024*1024;
					else if ( strSize.find(  L" KB"  ) != std::wstring::npos )
						nFloat *= 1024;

					nSize = (uint32_t)ceil( nFloat );
				}
			}

			strLine = strLine.substr( (std::min)( size_t(  nPosHTTP + strURI.length()  ), strLine.size() ) );

			int32_t nPosName = strLine.find(  L">"  );

			if ( nPosName >= 0 )
			{
				std::wstring strNameTmp = strLine.substr( (std::min)( size_t(  nPosName + 1  ), strLine.size() ) );
				size_t nStopName = strNameTmp.find_first_of( L"<>" );
				strName = ( nStopName == std::wstring::npos ) ? strNameTmp : strNameTmp.substr( 0, nStopName );
			}

			if ( strName.empty() && ( nPosName = strURI.rfind(  '/'  ) ) > 0 )
			{
				strName = URLDecode( strURI.substr( (std::min)( size_t(  nPosName + 1  ), strURI.size() ) ).c_str() );
			}

			CQueryHit* pHit = new CQueryHit( PROTOCOL_NULL );

			pHit->m_pAddress	= m_pHost.sin_addr;
			pHit->m_pAddressIPv6= m_pHostIPv6.sin6_addr;
			pHit->m_nPort		= htons( m_pHost.sin_port );
			pHit->m_pVendor		= m_pVendor ? m_pVendor : VendorCache.m_pNull;
			pHit->m_bPush		= ( m_tPushed ) ? TRI_TRUE : TRI_FALSE;
			pHit->m_bBrowseHost	= TRUE;
			pHit->m_nSize		= nSize;
			pHit->m_bSize		= TRUE;
			pHit->m_sName		= strName;
			pHit->m_sURL		= strURI;

			if ( m_bCanPush ) pHit->m_oClientID = m_oClientID;

			pHit->Resolve();

			pHit->m_pNext = pHits;
			pHits = pHit;

			nPosHTTP = strLine.find(  L"http://"  );
		}
	}

	if ( pHits != NULL )
	{
		OnQueryHits( pHits );
	}

	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CHostBrowser serialize

