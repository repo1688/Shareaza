#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BENode.h"
#include "BTPacket.h"
#include "BTTrackerRequest.h"
#include "Datagrams.h"
#include "Download.h"
#include "Downloads.h"
#include "HttpRequest.h"
#include "Network.h"
#include "Transfers.h"



static const wchar_t* szEvents[] =
{
	NULL,									// BTE_TRACKER_UPDATE
	L"completed",						// BTE_TRACKER_COMPLETED
	L"started",							// BTE_TRACKER_STARTED
	L"stopped"							// BTE_TRACKER_STOPPED
};

static const wchar_t* szEventInfo[] =
{
	L"update tracker announce",			// BTE_TRACKER_UPDATE
	L"completed tracker announce",		// BTE_TRACKER_COMPLETED
	L"initial tracker announce",			// BTE_TRACKER_STARTED
	L"final tracker announce",			// BTE_TRACKER_STOPPED
	L"tracker scrape"					// BTE_TRACKER_SCRAPE
};

static const uint32_t nMinResponseSize[] =
{
	sizeof( bt_udp_connecting_response_t ),	// BTA_TRACKER_CONNECT
	sizeof( bt_udp_announcing_response_t ),	// BTA_TRACKER_ANNOUNCE
	sizeof( bt_udp_scraping_request_t ),	// BTA_TRACKER_SCRAPE
	sizeof( bt_udp_error_response_t )		// BTA_TRACKER_ERROR
};

CBTTrackerPacket::CBTTrackerPacketPool CBTTrackerPacket::POOL;

CBTTrackerRequests TrackerRequests;


//////////////////////////////////////////////////////////////////////
// CBTTrackerPacket construction

CBTTrackerPacket::CBTTrackerPacket()
	: CPacket			( PROTOCOL_BT )		// TODO: Make new one
	, m_nAction			( 0 )
	, m_nTransactionID	( 0 )
	, m_nConnectionID	( 0 )
{
}

CBTTrackerPacket::~CBTTrackerPacket()
{
}

void CBTTrackerPacket::Reset()
{
	CPacket::Reset();

	m_nAction			= 0;
	m_nTransactionID	= 0;
	m_nConnectionID		= 0;
}

CBTTrackerPacket* CBTTrackerPacket::New(uint32_t nAction, uint32_t nTransactionID, QWORD nConnectionID, const uint8_t* pBuffer, uint32_t nLength)
{
	CBTTrackerPacket* pPacket = (CBTTrackerPacket*)POOL.New();
	if ( pPacket )
	{
		pPacket->m_nAction = nAction;
		pPacket->m_nTransactionID = nTransactionID;
		pPacket->m_nConnectionID = nConnectionID;

		if ( pBuffer && nLength )
		{
			if ( ! pPacket->Write( pBuffer, nLength ) )
			{
				pPacket->Release();
				return NULL;
			}
		}
	}
	return pPacket;
}

CBTTrackerPacket* CBTTrackerPacket::New(const uint8_t* pBuffer, uint32_t nLength)
{
	assert( pBuffer && nLength );

	uint32_t nAction = ntohl( ((uint32_t*)pBuffer)[ 0 ] );
	if ( nAction > BTA_TRACKER_ERROR || nLength < nMinResponseSize[ nAction ] )
	{
		// Unknown or too short packet
		return NULL;
	}

	uint32_t nTransactionID = ntohl( ((uint32_t*)pBuffer)[ 1 ] );
	if ( ! TrackerRequests.Check( nTransactionID ) )
	{
		// Unknown transaction ID
		return NULL;
	}

	CBTTrackerPacket* pPacket = (CBTTrackerPacket*)POOL.New();
	if ( pPacket )
	{
		pPacket->m_nAction = nAction;
		pPacket->m_nTransactionID = nTransactionID;
		if ( pBuffer && nLength )
		{
			if ( ! pPacket->Write( pBuffer + 8, nLength - 8 ) )
			{
				pPacket->Release();
				return NULL;
			}
		}
	}

	return pPacket;
}


//////////////////////////////////////////////////////////////////////
// CBTTrackerPacket serialize

void CBTTrackerPacket::ToBuffer(CBuffer* pBuffer, bool /*bTCP*/)
{
	pBuffer->AddReversed( &m_nConnectionID, sizeof( m_nConnectionID ) );
	pBuffer->AddReversed( &m_nAction, sizeof( m_nAction ) );
	pBuffer->AddReversed( &m_nTransactionID, sizeof( m_nTransactionID ) );

	pBuffer->Add( m_pBuffer, m_nLength );
}

//////////////////////////////////////////////////////////////////////
// CBTTrackerPacket un-serialize

CBTTrackerPacket* CBTTrackerPacket::ReadBuffer(CBuffer* pBuffer)
{
	CBTTrackerPacket* pPacket = CBTTrackerPacket::New( pBuffer->m_pBuffer, pBuffer->m_nLength );
	if ( pPacket )
	{
		pBuffer->Clear();
	}
	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CBTTrackerPacket debugging

std::wstring CBTTrackerPacket::GetType() const
{
	std::wstring sType;
	switch ( m_nAction )
	{
	case BTA_TRACKER_CONNECT:
		sType = L"Connect";
		break;

	case BTA_TRACKER_ANNOUNCE:
		sType = L"Announce";
		break;

	case BTA_TRACKER_SCRAPE:
		sType = L"Scrape";
		break;

	case BTA_TRACKER_ERROR:
		sType = L"Error";
		break;

	default:
		sType = std::format( L"{}",  m_nAction  );
	}
	return sType;
}

std::wstring CBTTrackerPacket::ToHex() const
{
	return CPacket::ToHex();
}

std::wstring CBTTrackerPacket::ToASCII() const
{
	std::wstring strHeader;
	if ( m_nConnectionID )
		strHeader = std::format( L"{{tid=0x{:08x} cid=0x{:016x}}} ",  m_nTransactionID,  m_nConnectionID  );
	else
		strHeader = std::format( L"{{tid=0x{:08x}}} ",  m_nTransactionID  );
	return strHeader + CPacket::ToASCII();
}

BOOL CBTTrackerPacket::OnPacket(const SOCKADDR_IN* pHost)
{
	SmartDump( pHost, TRUE, FALSE );

	CBTTrackerRequest* pRequest = TrackerRequests.Lookup( m_nTransactionID );
	if ( pRequest )
	{
		BOOL bResult = FALSE;
		switch ( m_nAction )
		{
		case BTA_TRACKER_CONNECT:
			bResult = pRequest->OnConnect( this );
			break;

		case BTA_TRACKER_ANNOUNCE:
			bResult = pRequest->OnAnnounce( this );
			break;

		case BTA_TRACKER_SCRAPE:
			bResult = pRequest->OnScrape( this );
			break;

		case BTA_TRACKER_ERROR:
			bResult = pRequest->OnError( this );
			break;

		default:
			assert( FALSE );
		}
		pRequest->Release();
		return bResult;
	}

	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// CBTTrackerRequest construction

CBTTrackerRequest::CBTTrackerRequest(CDownload* pDownload, BTTrackerEvent nEvent, uint32_t nNumWant, CTrackerEvent* pOnTrackerEvent)
	: m_dwRef				( 1 )
	, m_bHTTP				( false )
	, m_oBTH				( pDownload->m_oBTH )
	, m_pPeerID				( pDownload->m_pPeerID )
	, m_nTorrentDownloaded	( pDownload->m_nTorrentDownloaded )
	, m_nTorrentUploaded	( pDownload->m_nTorrentUploaded )
	, m_nTorrentLeft		( pDownload->GetVolumeRemaining() )
	, m_pDownload			( pDownload )
	, m_pRequest			( NULL )
	, m_sName				( pDownload->GetDisplayName() )
	, m_sAddress			( pDownload->m_pTorrent.GetTrackerAddress() )
	, m_nEvent				( nEvent )
	, m_nNumWant			( nNumWant )
	, m_nConnectionID		( 0 )
	, m_nTransactionID		( 0 )
	, m_pOnTrackerEvent		( pOnTrackerEvent )
	, m_nComplete			( 0 )
	, m_nDownloaded			( 0 )
	, m_nIncomplete			( 0 )
	, m_nInterval			( 0 )
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( nEvent <= BTE_TRACKER_SCRAPE );
	assert( pDownload && pDownload->IsTorrent() );

	ZeroMemory( &m_pHost, sizeof( m_pHost ) );
	m_pHost.sin_family = AF_INET;

	if ( Settings.BitTorrent.PeerID.length() >= 6 )
	{
		// uTorrent 1.6.1.0
		for ( int32_t i = 0; i < 6; ++i )
			m_pPeerID[ i + 1 ] = (uint8_t)Settings.BitTorrent.PeerID[  i  ];
	}

	if ( StartsWith( m_sAddress, _P(L"http:") ) ||
		 StartsWith( m_sAddress, _P(L"https:") ) )
	{
		// Create the basic URL (http://wiki.theory.org/BitTorrentSpecification#Tracker_HTTP.2FHTTPS_Protocol)

		m_bHTTP = true;

		if ( m_nEvent == BTE_TRACKER_SCRAPE )
		{
			if ( m_sAddress.find( L"/announce" ) != std::wstring::npos )
			{
				m_sAddress.replace( m_sAddress.find( L"/announce" ), 9, L"/scrape" );
				m_sURL = std::format( L"{}{}info_hash={}&peer_id={}", 
					m_sAddress.substr( 0, m_sAddress.find_last_not_of( L'&' ) + 1 ).c_str(), 
					( ( m_sAddress.find(  L'?'  ) != std::wstring::npos ) ? L'&' : L'?' ), 
					Escape( m_oBTH ).c_str(), 
					Escape( m_pPeerID ).c_str()  );
			}
			else
			{
				// Scrape not supported
			}
		}
		else
		{
			m_sURL = std::format( L"{}{}info_hash={}&peer_id={}&port={}&uploaded={}&downloaded={}&left={}&compact=1", 
				m_sAddress.substr( 0, m_sAddress.find_last_not_of( L'&' ) + 1 ).c_str(), 
				( ( m_sAddress.find(  L'?'  ) != std::wstring::npos ) ? L'&' : L'?' ), 
				Escape( m_oBTH ).c_str(), 
				Escape( m_pPeerID ).c_str(), 
				Network.GetPort(), 
				m_nTorrentUploaded, 
				m_nTorrentDownloaded, 
				( m_nTorrentLeft == SIZE_UNKNOWN ) ? 0 : m_nTorrentLeft  );

			// If an event was specified, add it.
			if ( m_nEvent != BTE_TRACKER_UPDATE )
			{
				// Valid events: started, completed, stopped
				m_sURL += L"&event=";
				m_sURL += szEvents[ m_nEvent ];

				// If event is 'started' and the IP is valid, add it.
				if ( m_nEvent == BTE_TRACKER_STARTED )
				{
					IN_ADDR nMyAddress = Network.GetMyAddressFor( &m_pHost.sin_addr );
					if ( nMyAddress.S_un.S_addr )
					{
						// Note: Some trackers ignore this value and take the IP the request came from. (Usually the same)
						m_sURL += L"&ip=";
						const char* pszMyIP = inet_ntoa( nMyAddress );
						m_sURL += std::wstring( pszMyIP, pszMyIP + strlen( pszMyIP ) );
					}
				}
			}

			// Add the # of peers to request
			std::wstring strNumWant;
			strNumWant = std::format( L"&numwant={}",  m_nNumWant  );
			m_sURL += strNumWant;
		}

		// If the TrackerKey is true and we have a valid key, then use it.
		if ( ! m_sURL.empty() && ! pDownload->m_sKey.empty() && Settings.BitTorrent.TrackerKey )
		{
			m_sURL += L"&key=";
			m_sURL += pDownload->m_sKey;
		}

		if ( IN6_IS_ADDR_GLOBAL( &Network.m_pHostIPv6.sin6_addr ) && ! m_sURL.empty() )
		{
			m_sURL += L"&ipv6=";
			m_sURL += IPv6ToString( &Network.m_pHostIPv6.sin6_addr, false );
		}
	}
	else if ( StartsWith( m_sAddress, _P(L"udp:") ) )
	{
		// UDP Tracker Protocol for BitTorrent (http://bittorrent.org/beps/bep_0015.html)

		m_sURL = m_sAddress.substr( std::min( size_t(  4  ), m_sAddress.size() ) ); // Skip 'udp://'
		m_sURL.erase( 0, m_sURL.find_first_not_of( L"/" ) ), m_sURL.erase( m_sURL.find_last_not_of( L"/" ) + 1 );
		int32_t nSlash = m_sURL.find(  L'/'  );
		if ( nSlash != -1 )
		{
			m_sURL = m_sURL.substr( 0,  nSlash  );
		}
	}
	// else Unsupported protocol

	BeginThread( "BT Tracker Request" );
}

CBTTrackerRequest::~CBTTrackerRequest()
{
	assert( m_dwRef == 0 );

	delete m_pRequest;
	TrackerRequests.Remove( m_nTransactionID );
}

ULONG CBTTrackerRequest::AddRef()
{
	return (ULONG)( m_dwRef.fetch_add( 1, std::memory_order_relaxed ) + 1 );
}

ULONG CBTTrackerRequest::Release()
{
	ULONG ref_count = (ULONG)( m_dwRef.fetch_sub( 1, std::memory_order_acq_rel ) - 1 );
	if ( ref_count )
		return ref_count;
	delete this;
	return 0;
}

/////////////////////////////////////////////////////////////////////////////
// CBTTrackerRequest escaper

std::wstring CBTTrackerRequest::Escape(const Hashes::BtHash& oBTH)
{
	static const wchar_t* pszHex = L"0123456789ABCDEF";

	std::wstring str;
    wchar_t* psz = ( str.resize( std::max( size_t( Hashes::BtHash::byteCount * 3 + 1 ), str.size() ) ), &str[0] );

	for ( int32_t nByte = 0 ; nByte < Hashes::BtHash::byteCount ; nByte++ )
	{
		int32_t nValue = oBTH[ nByte ];

		if (	( nValue >= '0' && nValue <= '9' ) ||
				( nValue >= 'a' && nValue <= 'z' ) ||
				( nValue >= 'A' && nValue <= 'Z' ) )
		{
			*psz++ = (wchar_t)nValue;
		}
		else
		{
			*psz++ = '%';
			*psz++ = pszHex[ ( nValue >> 4 ) & 15 ];
			*psz++ = pszHex[ nValue & 15 ];
		}
	}

	*psz = 0;
	str.resize( wcslen( str.c_str() ) );

	return str;
}

std::wstring CBTTrackerRequest::Escape(const Hashes::BtGuid& oGUID)
{
	static const wchar_t* pszHex = L"0123456789ABCDEF";

	std::wstring str;
    wchar_t* psz = ( str.resize( std::max( size_t( Hashes::BtGuid::byteCount * 3 + 1 ), str.size() ) ), &str[0] );

	for ( int32_t nByte = 0 ; nByte < Hashes::BtGuid::byteCount ; nByte++ )
	{
		int32_t nValue = oGUID[ nByte ];

		if (	( nValue >= '0' && nValue <= '9' ) ||
				( nValue >= 'a' && nValue <= 'z' ) ||
				( nValue >= 'A' && nValue <= 'Z' ) )
		{
			*psz++ = (wchar_t)nValue;
		}
		else
		{
			*psz++ = '%';
			*psz++ = pszHex[ ( nValue >> 4 ) & 15 ];
			*psz++ = pszHex[ nValue & 15 ];
		}
	}

	*psz = 0;
	str.resize( wcslen( str.c_str() ) );

	return str;
}

void CBTTrackerRequest::Cancel()
{
	m_pOnTrackerEvent = NULL; // Disable notification

	Exit();

	if ( m_pRequest )
		m_pRequest->Cancel();
}

/////////////////////////////////////////////////////////////////////////////
// CBTTrackerRequest run

void CBTTrackerRequest::OnRun()
{
	if ( ! m_sURL.empty() )
	{
		wprintf( L"[BT] Sending BitTorrent %s for \"%s\": %s\n", szEventInfo[ m_nEvent ], m_sName.c_str(), m_sAddress.c_str() );

		if ( m_bHTTP )
			ProcessHTTP();
		else
			ProcessUDP();
	}
	else
		wprintf( L"[BT] BitTorrent %s for \"%s\" is not supported: %s\n", szEventInfo[ m_nEvent ], m_sName.c_str(), m_sAddress.c_str() );

	Release();
}

void CBTTrackerRequest::OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip)
{
	wprintf( L"%s \"%s\": %s\n", pszReason, m_sName.c_str(), m_sAddress.c_str() );

	if ( m_pOnTrackerEvent )
	{
		CRazaSingleLock oLock( &Transfers.m_pSection, FALSE );
		while ( ! oLock.Lock( 100 ) ) { if ( ! IsThreadEnabled() ) return; }
		if ( ! IsThreadEnabled() || ! Downloads.Check( m_pDownload ) || ! m_pOnTrackerEvent ) return;

		m_pOnTrackerEvent->OnTrackerEvent( bSuccess, pszReason, pszTip, this );
	}
}

void CBTTrackerRequest::ProcessHTTP()
{
	delete m_pRequest;
	m_pRequest = new CHttpRequest;
	if ( ! m_pRequest )
		// Out of memory
		return;

	if ( ! m_pRequest->SetURL( m_sURL.c_str() ) )
		// Bad URL or pending request
		return;

	m_pRequest->AddHeader( L"Accept-Encoding", L"deflate, gzip" );
	m_pRequest->EnableCookie( false );

	bool bSuccess = m_pRequest->Execute( false );

	// Check if the request return needs to be parsed
	if ( m_nEvent == BTE_TRACKER_STOPPED )
		return;

	if ( ! bSuccess )
	{
		OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
		return;
	}

	if ( ! m_pRequest->InflateResponse() )
	{
		OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
		return;
	}

	const CBuffer* pBuffer = m_pRequest->GetResponseBuffer();

	if ( pBuffer == NULL )
	{
		OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
		return;
	}

	if ( pBuffer->m_pBuffer == NULL )
	{
		OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
		return;
	}

	CBENode* pRoot = CBENode::Decode( pBuffer );

	if ( pRoot && pRoot->IsType( CBENode::beDict ) )
	{
		Process( pRoot );
	}
	else if ( pRoot && pRoot->IsType( CBENode::beString ) )
	{
		std::wstring strError;
		strError = std::format( L"Error from BitTorrent tracker for \"{{}}\" : \"{{}}\".", m_sName.c_str(), pRoot->GetString().c_str() );
		OnTrackerEvent( false, strError.c_str(), pRoot->GetString().c_str() );
	}
	else
	{
		std::wstring strData( (const char*)pBuffer->m_pBuffer, (const char*)pBuffer->m_pBuffer + pBuffer->m_nLength );
		strData.erase( 0, strData.find_first_not_of( L" \t\r\n" ) );
		strData.erase( strData.find_last_not_of( L" \t\r\n" ) + 1 );
		wprintf( L"[BT] Recieved bad BitTorrent tracker response: %s\n", strData.c_str() );

		OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
	}
	delete pRoot;
}

void CBTTrackerRequest::Process(const CBENode* pRoot)
{
	wprintf( L"[BT] Recieved BitTorrent tracker response: %s\n", pRoot->Encode().c_str() );

	// Check for failure
	if ( const CBENode* pError = pRoot->GetNode( BT_DICT_FAILURE ) )
	{
		std::wstring strError;
		strError = std::format( L"Error from BitTorrent tracker for \"{{}}\" : \"{{}}\".", m_sName.c_str(), pError->GetString().c_str() );
		OnTrackerEvent( false, strError.c_str(), pError->GetString().c_str() );
		return;
	}

	if ( m_nEvent == BTE_TRACKER_SCRAPE )
	{
		if ( ! pRoot->IsType( CBENode::beDict ) )
		{
			OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
			return;
		}

		const CBENode* pFiles = pRoot->GetNode( BT_DICT_FILES );
		if ( ! pFiles || ! pFiles->IsType( CBENode::beDict ) )
		{
			OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
			return;
		}

		const LPBYTE nKey = &m_oBTH[ 0 ];

		const CBENode* pFile = pFiles->GetNode( nKey, Hashes::BtHash::byteCount );
		if ( ! pFile || ! pFile->IsType( CBENode::beDict ) )
		{
			OnTrackerEvent( false, LoadString( IDS_BT_TRACK_PARSE_ERROR ).c_str() );
			return;
		}

		// Since we read QWORDs, make sure we won't get negative values;
		// Some buggy trackers send very huge numbers, so let's leave them as
		// the max int.

		const CBENode* pComplete = pFile->GetNode( BT_DICT_COMPLETE );
		if ( pComplete && pComplete->IsType( CBENode::beInt ) )
		{
			m_nComplete = (uint32_t)( pComplete->GetInt() & ~0xFFFF0000 );
		}

		const CBENode* pIncomplete = pFile->GetNode( BT_DICT_INCOMPLETE );
		if ( pIncomplete && pIncomplete->IsType( CBENode::beInt ) )
		{
			m_nIncomplete = (uint32_t)( pIncomplete->GetInt() & ~0xFFFF0000 );
		}

		const CBENode* pDownloaded = pFile->GetNode( BT_DICT_DOWNLOADED );
		if ( pDownloaded && pDownloaded->IsType( CBENode::beInt ) )
		{
			m_nDownloaded = (uint32_t)( pDownloaded->GetInt() & ~0xFFFF0000 );
		}
	}
	else
	{
		SOCKADDR_IN saPeer = { AF_INET };
		SOCKADDR_IN6 saPeerIPv6 = { AF_INET6 };

		// Get the interval (next tracker contact)
		m_nInterval = 0;
		const CBENode* pInterval = pRoot->GetNode( BT_DICT_INTERVAL );
		if ( pInterval && pInterval->IsType( CBENode::beInt ) )
		{
			m_nInterval = (uint32_t)pInterval->GetInt();
		}

		// Get list of peers
		const CBENode* pPeers = pRoot->GetNode( BT_DICT_PEERS );

		if ( pPeers && pPeers->IsType( CBENode::beList ) )
		{
			for ( int32_t nPeer = 0 ; nPeer < pPeers->GetCount() ; nPeer++ )
			{
				const CBENode* pPeer = pPeers->GetNode( nPeer );
				if ( ! pPeer || ! pPeer->IsType( CBENode::beDict ) )
					continue;

				const CBENode* pID = pPeer->GetNode( BT_DICT_PEER_ID );

				const CBENode* pIP = pPeer->GetNode( BT_DICT_PEER_IP );
				if ( ! pIP || ! pIP->IsType( CBENode::beString ) )
					continue;

				const CBENode* pPort = pPeer->GetNode( BT_DICT_PEER_PORT );
				if ( ! pPort || ! pPort->IsType( CBENode::beInt ) )
					continue;

				if ( ! IPv6FromString( pIP->GetString(), &saPeerIPv6 ) &&
					 ! Network.Resolve( pIP->GetString().c_str(), (int32_t)pPort->GetInt(), &saPeer ) )
					continue;

				if ( pID && pID->IsType( CBENode::beString ) && pID->m_nValue == Hashes::BtGuid::byteCount )
				{
					Hashes::BtGuid tmp( *static_cast< const Hashes::BtGuid::RawStorage* >( pID->m_pValue ) );
					if ( validAndUnequal( tmp, m_pPeerID ) )
						m_pSources.push_back( CBTTrackerSource( tmp, saPeer ) );
				}
				else
				{
					m_pSources.push_back( CBTTrackerSource( Hashes::BtGuid(), saPeer ) );
				}
			}
		}
		else if ( pPeers && pPeers->IsType( CBENode::beString ) )
		{
			if ( 0 == ( pPeers->m_nValue % 6 ) )
			{
				const uint8_t* pPointer = (const uint8_t*)pPeers->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeers->m_nValue / 6 ; nPeer > 0 ; nPeer --, pPointer += 6 )
				{
					saPeer.sin_addr = *(const IN_ADDR*)pPointer;
					saPeer.sin_port = *(const uint16_t*)( pPointer + 4 );
					m_pSources.push_back( CBTTrackerSource( Hashes::BtGuid(), saPeer ) );
				}
			}
		}
		
		if ( const CBENode* pPeers = pRoot->GetNode( BT_DICT_PEERS6 ) )
		{
			if ( 0 == ( pPeers->m_nValue % 18 ) )
			{
				const uint8_t* pPointer = (const uint8_t*)pPeers->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeers->m_nValue / 18 ; nPeer > 0 ; nPeer --, pPointer += 18 )
				{
					saPeerIPv6.sin6_addr = *(const IN6_ADDR*)pPointer;
					saPeerIPv6.sin6_port = *(const uint16_t*)( pPointer + 16 );
					m_pSources.push_back( CBTTrackerSource( Hashes::BtGuid(), saPeerIPv6 ) );
				}
			}
		}
	}

	std::wstring strError;
	strError = std::format( L"Received BitTorrent tracker response for \"{{}}\", {{}} new sources.", m_sName.c_str(), m_pSources.size() );
	OnTrackerEvent( true, strError.c_str() );
}

void CBTTrackerRequest::ProcessUDP()
{
	if ( ! Network.Resolve( m_sURL.c_str(), INTERNET_DEFAULT_HTTP_PORT, &m_pHost, TRUE ) )
	{
		// Bad tracker name
		OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
		return;
	}

	// Send connect UDP-packet to tracker
	bool bSuccess = false;
	if ( Datagrams.Send( &m_pHost, CBTTrackerPacket::New( BTA_TRACKER_CONNECT, m_nTransactionID, bt_connection_magic ) ) )
	{
		// Wait for UDP response from tracker
		bSuccess = ! IsThreadEnabled( Settings.Connection.TimeoutConnect ); // Success if Cancel() was called
	}

	if ( ! bSuccess )
	{
		// Time-out
		OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
	}
}

BOOL CBTTrackerRequest::OnConnect(CBTTrackerPacket* pPacket)
{
	// Assume UDP is stable
	Datagrams.SetStable();

	m_nConnectionID = pPacket->m_nConnectionID = pPacket->ReadInt64();

	if ( CBTTrackerPacket* pResponse = CBTTrackerPacket::New(
		( ( m_nEvent == BTE_TRACKER_SCRAPE ) ? BTA_TRACKER_SCRAPE : BTA_TRACKER_ANNOUNCE ), m_nTransactionID, m_nConnectionID ) )
	{
		if ( m_nEvent == BTE_TRACKER_SCRAPE )
		{
			pResponse->Write( m_oBTH );
		}
		else
		{
			pResponse->Write( m_oBTH );
			pResponse->Write( m_pPeerID );
			pResponse->WriteInt64( m_nTorrentDownloaded );
			pResponse->WriteInt64( ( m_nTorrentLeft == SIZE_UNKNOWN ) ? 0 : m_nTorrentLeft );
			pResponse->WriteInt64( m_nTorrentUploaded );
			pResponse->WriteLongBE( m_nEvent );		// update = 0; completed = 1; started = 2; stopped = 3
			pResponse->WriteLongBE( 0 );			// Own IP (same)
			pResponse->WriteLongBE( 0 );			// Key
			pResponse->WriteLongBE( m_nNumWant ? m_nNumWant : (uint32_t)-1 );
			pResponse->WriteShortBE( Network.GetPort() );
			pResponse->WriteShortBE( 0 );			// Extensions
		}

		if ( Datagrams.Send( &m_pHost, pResponse ) )
		{
			// Ok
			if ( m_nEvent == BTE_TRACKER_STOPPED )
			{
				Cancel();
			}
		}
		else
		{
			// Network error
			OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
			Cancel();
		}
	}
	else
	{
		// Out of memory
		OnTrackerEvent( false, LoadString( IDS_BT_TRACKER_DOWN ).c_str() );
		Cancel();
	}

	return TRUE;
}

BOOL CBTTrackerRequest::OnAnnounce(CBTTrackerPacket* pPacket)
{
	m_nInterval = pPacket->ReadLongBE();
	m_nIncomplete = pPacket->ReadLongBE();
	m_nComplete = pPacket->ReadLongBE();

	SOCKADDR_IN saPeer = { AF_INET };
	while ( pPacket->GetRemaining() >= sizeof( bt_peer_t ) )
	{
		saPeer.sin_addr.s_addr = pPacket->ReadLongLE();
		saPeer.sin_port = pPacket->ReadShortLE();
		m_pSources.push_back( CBTTrackerSource( Hashes::BtGuid(), saPeer ) );
	}

	std::wstring strError;
	strError = std::format( L"Received BitTorrent tracker response for \"{{}}\", {{}} new sources.", m_sName.c_str(), m_pSources.size() );
	OnTrackerEvent( true, strError.c_str() );
	Cancel();

	return TRUE;
}

BOOL CBTTrackerRequest::OnScrape(CBTTrackerPacket* pPacket)
{
	// Assume only one scrape
	if ( pPacket->GetRemaining() >= sizeof( bt_scrape_t ) )
	{
		m_nComplete = pPacket->ReadLongBE();
		m_nDownloaded = pPacket->ReadLongBE();
		m_nIncomplete = pPacket->ReadLongBE();
	}

	std::wstring strError;
	strError = std::format( L"Received BitTorrent tracker response for \"{{}}\", {{}} new sources.", m_sName.c_str(), 0 );
	OnTrackerEvent( true, strError.c_str() );
	Cancel();

	return TRUE;
}

BOOL CBTTrackerRequest::OnError(CBTTrackerPacket* pPacket)
{
	std::wstring strErrorMsg = pPacket->ReadStringUTF8();

	std::wstring strError;
	strError = std::format( L"Error from BitTorrent tracker for \"{{}}\" : \"{{}}\".", m_sName.c_str(), strErrorMsg.c_str() );
	OnTrackerEvent( false, strError.c_str(), strErrorMsg.c_str() );
	Cancel();

	return TRUE;
}


//////////////////////////////////////////////////////////////////////
// CBTTrackerRequests construction

CBTTrackerRequests::CBTTrackerRequests()
{
}

CBTTrackerRequests::~CBTTrackerRequests()
{
	Clear();
}

void CBTTrackerRequests::Clear()
{
	for ( ;; )
	{
		CBTTrackerRequest* pRequest = GetFirst();
		if ( ! pRequest )
			break;

		pRequest->Cancel();

		pRequest->CloseThread();
		pRequest->Release();
	}
}

uint32_t CBTTrackerRequests::Request(CDownload* pDownload, BTTrackerEvent nEvent, uint32_t nNumWant, CTrackerEvent* pOnTrackerEvent)
{
	CQuickLock oLock( m_pSection );

	CBTTrackerRequest* pRequest = new CBTTrackerRequest( pDownload, nEvent, nNumWant, pOnTrackerEvent );
	if ( ! pRequest )
		// Out of memory
		return 0;

	for (;;)
	{
		uint32_t nTransactionID = GetRandomNum( 1u, _UI32_MAX );
		if ( m_pTrackerRequests.find( nTransactionID ) == m_pTrackerRequests.end() )
		{
			pRequest->m_nTransactionID = nTransactionID;
			m_pTrackerRequests[ nTransactionID ] = pRequest;
			return nTransactionID;
		}
	}
}

void CBTTrackerRequests::Remove(uint32_t nTransactionID)
{
	CQuickLock oLock( m_pSection );

	m_pTrackerRequests.erase( nTransactionID );
}

CBTTrackerRequest* CBTTrackerRequests::Lookup(uint32_t nTransactionID) const
{
	CQuickLock oLock( m_pSection );

	CBTTrackerRequest* pRequest = NULL;
	auto itTR = m_pTrackerRequests.find( nTransactionID );
	if ( itTR != m_pTrackerRequests.end() )
	{
		pRequest = itTR->second;
		pRequest->AddRef();
	}

	return pRequest;
}

CBTTrackerRequest* CBTTrackerRequests::GetFirst() const
{
	CQuickLock oLock( m_pSection );

	// Phase 3: GetStartPosition/GetNextAssoc → unordered_map iterator
	CBTTrackerRequest* pRequest = NULL;
	auto itFirst = m_pTrackerRequests.begin();
	if ( itFirst != m_pTrackerRequests.end() )
	{
		pRequest = itFirst->second;
		pRequest->AddRef();
	}

	return pRequest;
}

BOOL CBTTrackerRequests::Check(uint32_t nTransactionID) const
{
	CQuickLock oLock( m_pSection );

	return ( m_pTrackerRequests.find( nTransactionID ) != m_pTrackerRequests.end() );
}

void CBTTrackerRequests::Cancel(uint32_t nTransactionID)
{
	CBTTrackerRequest* pRequest = Lookup( nTransactionID );
	if ( pRequest )
	{
		pRequest->Cancel();
		pRequest->Release();
	}
}
