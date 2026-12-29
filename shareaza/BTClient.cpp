#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BENode.h"
#include "BTClient.h"
#include "BTClients.h"
#include "BTPacket.h"
#include "Buffer.h"
#include "Datagrams.h"
#include "Download.h"
#include "DownloadSource.h"
#include "DownloadTransferBT.h"
#include "Downloads.h"
#include "GProfile.h"
#include "Network.h"
#include "Security.h"
#include "ShareazaURL.h"
#include "Transfers.h"
#include "UploadTransferBT.h"
#include "Uploads.h"
#include "VendorCache.h"


//////////////////////////////////////////////////////////////////////
// CBTClient construction

CBTClient::CBTClient()
	: CTransfer				( PROTOCOL_BT )
	, m_bExtended			( FALSE )
	, m_bDHTPort			( FALSE )
	, m_pUploadTransfer		( NULL )
	, m_bSeeder				( FALSE )
	, m_bPrefersEncryption	( FALSE )
	, m_pDownload			( NULL )
	, m_pDownloadTransfer	( NULL )
	, m_bShake				( FALSE )
	, m_bOnline				( FALSE )
	, m_bClosing			( FALSE )
	, m_tLastKeepAlive		( uv_hrtime() )
	, m_tLastUtPex			( 0 )
	, m_nUtMetadataID		( 0 )	// 0 or BT_EXTENSION_UT_METADATA
	, m_nUtMetadataSize		( 0 )
	, m_nUtPexID			( 0 )	// 0 or BT_EXTENSION_UT_PEX
	, m_nLtTexID			( 0 )	// 0 or BT_EXTENSION_LT_TEX
	, m_nSrcExchangeID		( 0 )	// 0 or BT_HANDSHAKE_SOURCE
	, m_nRequestPipe		( 0 )
	, m_nRequested			( 0 )
{
	m_sUserAgent = protocolNames[ PROTOCOL_BT ];
	m_mInput.pLimit = m_mOutput.pLimit = &Settings.Bandwidth.Request;

	if ( Settings.General.DebugBTSources )
		wprintf( L"Adding BT client to collection: %s\n", m_sAddress.c_str() );

	BTClients.Add( this );
}

CBTClient::~CBTClient()
{
	assert( ! IsValid() );
	assert( m_pDownloadTransfer == NULL );
	assert( m_pDownload == NULL );
	assert( m_pUploadTransfer == NULL );

	if ( Settings.General.DebugBTSources )
		wprintf( L"Removing BT client from collection: %s\n", m_sAddress.c_str() );

	BTClients.Remove( this );
}

//////////////////////////////////////////////////////////////////////
// CBTClient initiate a new connection

BOOL CBTClient::Connect(CDownloadTransferBT* pDownloadTransfer)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_bClosing ) return FALSE;
	assert( ! IsValid() );
	assert( m_pDownload == NULL );

	const CDownloadSource* pSource = pDownloadTransfer->GetSource();

	if ( pSource->IsIPv6Source() )
	{
		if ( ! CTransfer::ConnectToIPv6( &pSource->m_pAddressIPv6, pSource->m_nPort ) ) return FALSE;
	}
	else if ( ! CTransfer::ConnectTo( &pSource->m_pAddress, pSource->m_nPort ) ) return FALSE;

	m_pDownload			= pDownloadTransfer->GetDownload();
	m_pDownloadTransfer	= pDownloadTransfer;

	wprintf( L"Initiating BitTorrent client coupling with %s...\n", m_sAddress.c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient attach to existing connection

void CBTClient::AttachTo(CConnection* pConnection)
{
	if ( m_bClosing ) return;
	assert( ! IsValid() );

	CTransfer::AttachTo( pConnection );
	if ( Settings.General.DebugBTSources )
		wprintf( L"Attaching new BT client connection: %s\n", m_sAddress.c_str() );

	assert( m_mInput.pLimit != NULL );
	m_tConnected = uv_hrtime();
	wprintf( L"Incoming connection from %s is a BitTorrent coupling, negotiating...\n", m_sAddress.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CBTClient close

void CBTClient::Close(const wchar_t* pszReason)
{
	assert( this != NULL );

	m_mInput.pLimit = NULL;
	m_mOutput.pLimit = NULL;

	if ( m_bClosing ) return;
	m_bClosing = TRUE;

	if ( Settings.General.DebugBTSources )
		wprintf( L"Deleting BT client: %s\n", m_sAddress.c_str() );

	if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->Close();
	assert( m_pUploadTransfer == NULL );

	if ( m_pDownloadTransfer != NULL )
	{
		if ( ( m_pDownload == NULL ) || ( m_pDownload->IsCompleted() ) )
			m_pDownloadTransfer->Close( TRI_FALSE );
		else
			m_pDownloadTransfer->Close( TRI_UNKNOWN );
	}
	assert( m_pDownloadTransfer == NULL );

	m_pDownload = NULL;

	CTransfer::Close( pszReason );

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CBTClient send a packet

void CBTClient::Send(CBTPacket* pPacket, BOOL bRelease)
{
	assert( IsValid() );
	assert( m_bOnline );

	if ( pPacket != NULL )
	{
		assert( pPacket->m_nProtocol == PROTOCOL_BT );


		if ( m_pHost.sin_addr.s_addr )
			pPacket->SmartDump( &m_pHost, FALSE, TRUE );
		else
			pPacket->SmartDump( &m_pHostIPv6, FALSE, TRUE );

		Write( pPacket );
		if ( bRelease ) pPacket->Release();
	}

	OnWrite();
}

//////////////////////////////////////////////////////////////////////
// CBTClient run event

BOOL CBTClient::OnRun()
{
	CTransfer::OnRun();

	uint64_t tNow = uv_hrtime();

	if ( ! m_bConnected )
	{
		if ( tNow - m_tConnected > (uint64_t)Settings.Connection.TimeoutConnect * 1000000ull )
		{
			Close( L"Timed out connecting to BitTorrent client %s." );
			return FALSE;
		}
	}
	else if ( ! m_bOnline )
	{
		if ( tNow - m_tConnected > (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			Close( L"Timed out handshaking with BitTorrent client %s." );
			return FALSE;
		}
	}
	else
	{
		if ( tNow - m_mInput.tLast > (uint64_t)Settings.BitTorrent.LinkTimeout * 2 * 1000000ull )
		{
			Close( L"Closing BitTorrent coupling with %s due to lack of traffic." );
			return FALSE;
		}
		else if ( tNow - m_tLastKeepAlive > (uint64_t)Settings.BitTorrent.LinkPing * 1000000ull )
		{
			Send( CBTPacket::New( BT_PACKET_KEEPALIVE ) );
			m_tLastKeepAlive = tNow;
		}

		assert( m_pUploadTransfer != NULL );
		if ( tNow > m_tLastUtPex + (uint64_t)Settings.BitTorrent.UtPexPeriod * 1000000ull )
		{
			SendUtPex( m_tLastUtPex );
			m_tLastUtPex = tNow;
		}

		if ( m_pDownloadTransfer != NULL && ! m_pDownloadTransfer->OnRun() ) return FALSE;
		if ( m_pUploadTransfer == NULL || ! m_pUploadTransfer->OnRun() ) return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient connection establishment event

BOOL CBTClient::OnConnected()
{
	wprintf( L"Established BitTorrent coupling with %s, handshaking...\n", m_sAddress.c_str() );
	SendHandshake( TRUE, TRUE );
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient connection loss event

void CBTClient::OnDropped()
{
	if ( ! m_bConnected )
		Close( L"BitTorrent connection to %s was dropped." );
	else if ( ! m_bOnline )
		Close( L"BitTorrent handshake with %s was dropped." );
	else
		Close( L"BitTorrent coupling with %s was dropped." );
}

//////////////////////////////////////////////////////////////////////
// CBTClient write event

BOOL CBTClient::OnWrite()
{
	if ( m_bClosing )
		return FALSE;

	CTransfer::OnWrite();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient read event

BOOL CBTClient::OnRead()
{
	if ( m_bClosing )
		return FALSE;

	if ( ! CTransfer::OnRead() )
		return FALSE;

	CLockedBuffer pInput( GetInput() );

	BOOL bSuccess = TRUE;
	if ( m_bOnline )
	{
		while ( CBTPacket* pPacket = CBTPacket::ReadBuffer( pInput ) )
		{
			try
			{
				bSuccess = OnPacket( pPacket );
			}
			catch ( const CRazaException& )
			{
				if ( ! m_bOnline )
					bSuccess = FALSE;
			}

			pPacket->Release();

			if ( ! bSuccess )
				break;

			if ( m_bClosing )
				return FALSE;
		}
	}
	else
	{
        if ( ! m_bShake && pInput->m_nLength >= BT_PROTOCOL_HEADER_LEN + 8 + Hashes::Sha1Hash::byteCount )
		{
			bSuccess = OnHandshake1();
		}

		if ( bSuccess && m_bShake && pInput->m_nLength >= Hashes::Sha1Hash::byteCount )
		{
			bSuccess = OnHandshake2();
		}
	}

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CBTClient handshaking

void CBTClient::SendHandshake(BOOL bPart1, BOOL bPart2)
{
	if ( m_bClosing )
		return;

	assert( m_pDownload != NULL );

	if ( bPart1 )
	{
		const QWORD nFlags = BT_FLAG_EXTENSION | BT_FLAG_DHT_PORT;
		Write( BT_PROTOCOL_HEADER );
		Write( &nFlags, 8 );
		Write( m_pDownload->m_oBTH );
	}

	if ( bPart2 )
	{
		if ( ! m_pDownload->m_pPeerID )
			m_pDownload->GenerateTorrentDownloadID();

        Write( m_pDownload->m_pPeerID );
	}

	OnWrite();
}

BOOL CBTClient::OnHandshake1()
{
	// First part of the handshake
	assert( ! m_bOnline );
	assert( ! m_bShake );

	// Read in the BT protocol header
	if ( ! StartsWith( BT_PROTOCOL_HEADER, BT_PROTOCOL_HEADER_LEN ) )
	{
		Close( L"Handshake with %s failed due to invalid data on the wire." );
		return FALSE;
	}
	RemoveFromInput( BT_PROTOCOL_HEADER_LEN );

	QWORD nFlags = 0;
	Read( &nFlags, 8 );
	m_bExtended = ( nFlags & BT_FLAG_EXTENSION ) != 0;
	m_bDHTPort = ( nFlags & BT_FLAG_DHT_PORT ) != 0;

	// Read in the file ID
	Hashes::BtHash oFileHash;
	Read( &oFileHash[ 0 ], oFileHash.byteCount );
	oFileHash.validate();

	wprintf( L"BitTorrent coupling with %s requested file: %s\n", m_sAddress.c_str(), oFileHash.toString().c_str() );

	if ( m_pDownload != NULL )	// If we initiated download (download has associated, which means we initiated download)
	{
		assert( m_pDownloadTransfer != NULL );

		if ( validAndUnequal( oFileHash, m_pDownload->m_oBTH ) )
		{	//Display an error and exit
			Close( L"BitTorrent coupling with %s responded with the wrong file." );
			return FALSE;
		}
		else if ( ! m_pDownload->IsTrying() && ! m_pDownload->IsSeeding() )
		{	//Display an error and exit
			Close( L"BitTorrent coupling with %s requested an inactive file." );
			return FALSE;
		}
	}
	else	// otherwise download has initiated from other side (no download has associated, which means connection initiated by G2 PUSH)
	{
		assert( m_pDownloadTransfer == NULL );

		// Find the requested file
		m_pDownload = Downloads.FindByBTH( oFileHash, TRUE );

		if ( m_pDownload == NULL )				// If we can't find the file
		{	//Display an error and exit
			Close( L"BitTorrent coupling with %s requested an unknown file." );
			return FALSE;
		}
		else if ( ! m_pDownload->IsTrying() && ! m_pDownload->IsSeeding() )	// If the file isn't active
		{	//Display an error and exit
			m_pDownload = NULL;
			Close( L"BitTorrent coupling with %s requested an inactive file." );
			return FALSE;
		}
		else if ( m_pHost.sin_addr.s_addr ? m_pDownload->UploadExists( &m_pHost.sin_addr ) : m_pDownload->UploadExists( &m_pHostIPv6.sin6_addr ) )	// If there is already an upload of this file to this client
		{
			// Display an error and exit
			m_pDownload = NULL;
			Close( L"BitTorrent coupling with %s not accepted, a connection to this client already exists." );
			return FALSE;
		}
		// The file isn't verified yet, close the connection
		else if ( m_pDownload->m_bVerify != TRI_TRUE
			&& ( m_pDownload->IsMoving() ||  m_pDownload->IsCompleted() ) )
		{
			Close( L"BitTorrent coupling with %s requested an inactive file." );
			return FALSE;
		}


		// Check we don't have too many active torrent connections
		// (Prevent routers overloading for very popular torrents)
		if ( ( m_pDownload->GetTransferCount( dtsCountTorrentAndActive ) ) > ( Settings.BitTorrent.DownloadConnections * 1.25 ) )
		{
			Close( L"BitTorrent coupling with %s not accepted, maximum connections reached." );
			return FALSE;
		}

	}

	// Verify a download and hash
	assert( m_pDownload != NULL );
	assert( validAndEqual( m_pDownload->m_oBTH, oFileHash ) );

	// If we didn't start the connection, then send a handshake
	if ( ! m_bInitiated )
		SendHandshake( TRUE, TRUE );
	m_bShake = TRUE;

	return TRUE;
}

BOOL CBTClient::OnHandshake2()
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	// Second part of the handshake - Peer ID
	Read( m_oGUID );
	m_oGUID.validate();

	DetermineUserAgent( m_oGUID );

	if ( Security.IsClientBanned( m_sUserAgent ) )
	{
		Close( L"Client %s has a prohibited user agent \"%s\", banning." );
		return FALSE;
	}

	assert( m_pDownload != NULL );

	if ( CDownloadSource* pSource = GetSource() )	// Transfer exist, so must be initiated from this side
	{
		pSource->m_oGUID = transformGuid( m_oGUID );

		








	}
	else	// no transfer exist, so must be initiated from other side.
	{
		if ( m_pDownload->UploadExists( m_oGUID ) )
		{
			Close( L"BitTorrent coupling with %s not accepted, a connection to this client already exists." );
			return FALSE;
		}

		if ( ! m_pDownload->IsMoving() && ! m_pDownload->IsPaused() )
		{
			assert( m_pDownloadTransfer == NULL );

			// Download from uploaders, unless the user has turned off downloading for this torrent
			if ( m_pDownload->m_pTorrent.m_nStartDownloads != CBTInfo::dtNever )
			{
				// This seems to be set to null sometimes... DownloadwithTorrent: if ( pSource->m_pTransfer != NULL )
				// May just be clients sending duplicate connection requests, though...
				m_pDownloadTransfer = m_pDownload->CreateTorrentTransfer( this );

				if ( m_pDownloadTransfer == NULL )
				{
					m_pDownload = NULL;
					Close( L"BitTorrent coupling with %s requested an unknown file." );
					return FALSE;
				}
			}
		}
	}

	assert( m_pUploadTransfer == NULL );
	if ( Settings.General.DebugBTSources )
		wprintf( L"Creating new BT upload: %s\n", m_sAddress.c_str() );
	m_pUploadTransfer = new CUploadTransferBT( this, m_pDownload );

	// Settings.Bandwidth.Request (4096 B/s by default) is meant to throttle
	// control traffic during handshake, not incoming BT "request" messages on
	// an upload-only/seeding connection. Leaving it active caps incoming
	// requests at ~240/s, which caps the upload at ~3.7 MB/s regardless of
	// OutSpeed. Downloading connections get their input limit from
	// CDownloadTransferBT instead.
	if ( m_pDownloadTransfer == NULL )
		m_mInput.pLimit = NULL;

	m_bOnline = TRUE;

	wprintf( L"BitTorrent coupling with %s established for \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );

	if ( ! m_pDownload->IsTorrent() ) // perhaps we just finished download; investigate this!
	{
		m_pDownload = NULL;
		Close( L"BitTorrent coupling with %s requested an unknown file." );
		return FALSE;
	}

	if ( m_bExtended )
		SendExtendedHandshake();

	if ( m_bDHTPort )
		SendDHTPort();

	if ( m_bClientExtended )
		SendBeHandshake();

	if ( CBTPacket* pBitfield = m_pDownload->CreateBitfieldPacket() )
		Send( pBitfield );

	if ( m_pDownloadTransfer != NULL && ! m_pDownloadTransfer->OnConnected() )
		return FALSE;

	if ( ! m_pUploadTransfer->OnConnected() )
		return FALSE;

	if ( Uploads.GetTorrentUploadCount() < Settings.BitTorrent.UploadCount )
	{
		m_pUploadTransfer->m_bChoked = FALSE;
		UnChoke();
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient online handler

int32_t charint( uint8_t ch )
{
	if ( '0' <= ch && ch <= '9' )
		return ch - '0';
	if ( 'A' <= ch && ch <= 'Z' )
		return 10 + ch - 'A';
	if ( 'a' <= ch && ch <= 'z' )
		return 36 + ch - 'a';
	return 0;
}

int32_t strint( LPCBYTE pch, int32_t span )
{
	char tmp[ 64 ];
	memcpy( tmp, pch, span );
	tmp[ span ] = '\0';
	return (int32_t)strtol( tmp, NULL, 0 );
}

const wchar_t* getMnemonicEnd( uint8_t ch )
{
	switch ( ch )
	{
	case 'b':
	case 'B':
	return L" (Beta)";
	case 'd':
	return L" (Debug)";
	case 'x':
	case 'X':
	case 'Z':
	return L" (Dev)";
	default:
	return L"";
	}
}

enum
{
	STYLE_2_DIGITS,	// 2 digits
	STYLE_3_DIGITS,	// 3 digits
	STYLE_4_DIGITS,	// 4 digits
	STYLE_2_INTS  ,	// 2 digits (2 chars each)
	STYLE_AZUREUS ,	// Azureus/Vuze style (same as 4 digits)
	STYLE_BUDDY   ,	// BitBuddy style
	STYLE_CTORRENT,	// CTorrent style
	STYLE_ROCKET  ,	// BitRocket style
	STYLE_UTORRENT,	// uTorrent style
	STYLE_XTORRENT,	// xTorrent style
	STYLE_NO_VERS	// no version
};

// Azureus style "-SSVVVV-" http://bittorrent.org/beps/bep_0020.html
std::wstring CBTClient::GetAzureusStyleUserAgent(const uint8_t* pVendor, size_t nVendor)
{
	struct azureusStyleEntry
	{
		int32_t style;
		uint8_t signature[ 2 ];
		const wchar_t* client;
	};
	static const azureusStyleEntry azureusStyleClients[] =
	{
		{ STYLE_3_DIGITS, 'A', 'G', L"Ares" },
		{ STYLE_4_DIGITS, 'A', 'R', L"Arctic" },
		{ STYLE_4_DIGITS, 'A', 'T', L"Artemis" },
		{ STYLE_4_DIGITS, 'A', 'V', L"Avicora" },
		{ STYLE_2_INTS  , 'A', 'X', L"BitPump" },
		{ STYLE_AZUREUS , 'A', 'Z', L"Azureus" },	// Vuze
		{ STYLE_3_DIGITS, 'A', '~', L"Ares" },
		{ STYLE_BUDDY   , 'B', 'B', L"BitBuddy" },
		{ STYLE_2_INTS  , 'B', 'C', L"BitComet" },
		{ STYLE_4_DIGITS, 'B', 'E', L"BitTorrent SDK" },
		{ STYLE_NO_VERS , 'B', 'F', L"Bitflu" },
		{ STYLE_4_DIGITS, 'B', 'G', L"BTGetit" },
		{ STYLE_4_DIGITS, 'B', 'H', L"BitZilla" },
		{ STYLE_4_DIGITS, 'b', 'k', L"BitKitten" },
		{ STYLE_4_DIGITS, 'B', 'M', L"BitMagnet" },
		{ STYLE_4_DIGITS, 'B', 'O', L"Bits on Wheels" },
		{ STYLE_4_DIGITS, 'B', 'P', L"BitTorrent Pro (Azureus + Spyware)" },
		{ STYLE_ROCKET  , 'B', 'R', L"BitRocket" },
		{ STYLE_4_DIGITS, 'B', 'S', L"BitSlave" },
		{ STYLE_UTORRENT, 'B', 'T', L"BitTorrent" },
		{ STYLE_4_DIGITS, 'B', 'W', L"BitWombat" },
		{ STYLE_4_DIGITS, 'B', 'X', L"BitTorrent X" },
		{ STYLE_4_DIGITS, 'C', 'B', L"ShareazaPlus" },		// RazaCB Core
		{ STYLE_2_INTS  , 'C', 'D', L"Enhanced CTorrent" },
		{ STYLE_CTORRENT, 'C', 'T', L"CTorrent" },
		{ STYLE_4_DIGITS, 'D', 'E', L"DelugeTorrent" },
		{ STYLE_4_DIGITS, 'D', 'P', L"Propogate Data Client" },
		{ STYLE_4_DIGITS, 'E', 'B', L"EBit" },
		{ STYLE_4_DIGITS, 'E', 'N', L"Envy" },
		{ STYLE_4_DIGITS, 'E', 'V', L"Envy" },
		{ STYLE_3_DIGITS, 'E', 'S', L"Electric Sheep" },
		{ STYLE_4_DIGITS, 'F', 'C', L"FileCroc" },
		{ STYLE_4_DIGITS, 'F', 'T', L"FoxTorrent/RedSwoosh" },
		{ STYLE_4_DIGITS, 'G', 'R', L"GetRight" },
		{ STYLE_4_DIGITS, 'G', 'S', L"GSTorrent" },
		{ STYLE_4_DIGITS, 'H', 'K', L"Hekate" },
		{ STYLE_3_DIGITS, 'H', 'L', L"Halite" },
		{ STYLE_4_DIGITS, 'H', 'N', L"Hydranode" },
		{ STYLE_4_DIGITS, 'K', 'G', L"KGet" },
		{ STYLE_3_DIGITS, 'K', 'T', L"KTorrent" },
		{ STYLE_4_DIGITS, 'L', 'C', L"LeechCraft" },
		{ STYLE_4_DIGITS, 'L', 'H', L"LH-ABC" },
		{ STYLE_4_DIGITS, 'L', 'K', L"Linkage" },
		{ STYLE_2_INTS  , 'L', 'P', L"Lphant" },
		{ STYLE_3_DIGITS, 'L', 'T', L"libtorrent" },
		{ STYLE_3_DIGITS, 'l', 't', L"rTorrent" },
		{ STYLE_NO_VERS , 'L', 'W', L"LimeWire" },
		{ STYLE_2_DIGITS, 'M', 'G', L"MediaGet" },
		{ STYLE_4_DIGITS, 'M', 'K', L"Meerkat" },
		{ STYLE_4_DIGITS, 'M', 'O', L"MonoTorrent" },
		{ STYLE_3_DIGITS, 'M', 'P', L"MooPolice" },
		{ STYLE_4_DIGITS, 'M', 'R', L"Miro" },
		{ STYLE_4_DIGITS, 'M', 'T', L"MoonlightTorrent" },
		{ STYLE_4_DIGITS, 'N', 'X', L"Net Transport" },
		{ STYLE_4_DIGITS, 'O', 'S', L"OneSwarm" },
		{ STYLE_4_DIGITS, 'O', 'T', L"OmegaTorrent" },
		{ STYLE_3_DIGITS, 'p', 'b', L"pbTorrent" },
		{ STYLE_4_DIGITS, 'P', 'C', L"CacheLogic" },
		{ STYLE_4_DIGITS, 'P', 'D', L"Pando" },
		{ STYLE_4_DIGITS, 'P', 'E', L"PeerProject" },
		{ STYLE_4_DIGITS, 'p', 'X', L"pHoeniX" },
		{ STYLE_3_DIGITS, 'q', 'B', L"qBittorrent" },
		{ STYLE_4_DIGITS, 'Q', 'D', L"QQDownload" },
		{ STYLE_4_DIGITS, 'Q', 'T', L"QT4" },
		{ STYLE_4_DIGITS, 'R', 'S', L"Rufus" },
		{ STYLE_4_DIGITS, 'R', 'T', L"Retriever" },
		{ STYLE_4_DIGITS, 'R', 'Z', L"RezTorrent" },
		{ STYLE_4_DIGITS, 'S', 'B', L"SwiftBit" },
		{ STYLE_4_DIGITS, 'S', 'D', L"Thunder" },
		{ STYLE_4_DIGITS, 'S', 'M', L"SoMud" },
		{ STYLE_4_DIGITS, 'S', 'N', L"ShareNet" },
		{ STYLE_4_DIGITS, 'S', 'S', L"SwarmScope" },
		{ STYLE_4_DIGITS, 's', 't', L"SharkTorrent" },
		{ STYLE_4_DIGITS, 'S', 'T', L"SymTorrent" },
		{ STYLE_4_DIGITS, 'S', 'Z', L"Shareaza" },
		{ STYLE_4_DIGITS, 'S', '~', L"Shareaza (Beta)" },
		{ STYLE_4_DIGITS, 'T', 'N', L"Torrent.NET" },
		{ STYLE_4_DIGITS, 'T', 'R', L"Transmission" },
		{ STYLE_4_DIGITS, 'T', 'S', L"TorrentStorm" },
		{ STYLE_3_DIGITS, 'T', 'T', L"TuoTu" },
		{ STYLE_UTORRENT, 'U', 'E', L"\x00b5Torrent Embedded" },
		{ STYLE_4_DIGITS, 'U', 'L', L"uLeecher!" },
		{ STYLE_UTORRENT, 'U', 'M', L"\x00b5Torrent Mac" },
		{ STYLE_UTORRENT, 'U', 'T', L"\x00b5Torrent" },
		{ STYLE_4_DIGITS, 'V', 'G', L"Vagaa" },
		{ STYLE_4_DIGITS, 'W', 'T', L"BitLet" },
		{ STYLE_4_DIGITS, 'W', 'Y', L"FireTorrent" },
		{ STYLE_XTORRENT, 'X', 'C', L"xTorrent" },
		{ STYLE_4_DIGITS, 'X', 'L', L"Xunlei" },
		{ STYLE_4_DIGITS, 'X', 'S', L"XSwifter" },
		{ STYLE_4_DIGITS, 'X', 'T', L"XanTorrent" },
		{ STYLE_XTORRENT, 'X', 'X', L"xTorrent" },
		{ STYLE_4_DIGITS, 'Z', 'O', L"Zona" },
		{ STYLE_4_DIGITS, 'Z', 'T', L"ZipTorrent" }
	};

	std::wstring sUserAgent;
	if ( pVendor )
	{
		for ( size_t i = 0; i < std::size( azureusStyleClients ); ++i )
		{
			if ( pVendor[ 0 ] == azureusStyleClients[ i ].signature[ 0 ] &&
				 pVendor[ 1 ] == azureusStyleClients[ i ].signature[ 1 ] )
			{
				sUserAgent = azureusStyleClients[ i ].client;
				



 if ( nVendor == 6 )
				{
					sUserAgent += L" ";
					switch ( azureusStyleClients[ i ].style )
					{
					case STYLE_AZUREUS:
						if ( pVendor[ 2 ] > '3' || ( pVendor[ 2 ] == '3' && pVendor[ 3 ] >= '1' ) )
							// Vuze starts at version 3.1.0.0
							sUserAgent = L"Vuze";
						// and use STYLE_4_DIGITS
					case STYLE_4_DIGITS:
						sUserAgent += std::format( L"{}.{}.{}.{}", charint( pVendor[ 2 ] ), charint( pVendor[ 3 ] ), charint( pVendor[ 4 ] ), charint( pVendor[ 5 ] ) );
						break;
					case STYLE_3_DIGITS:
						sUserAgent += std::format( L"{}.{}.{}", charint( pVendor[ 2 ] ), charint( pVendor[ 3 ] ), charint( pVendor[ 4 ] ) );
						break;
					case STYLE_UTORRENT:
						sUserAgent += std::format( L"{}.{}.{}{}", strint( &pVendor[ 2 ], 1 ), strint( &pVendor[ 3 ], 1 ), strint( &pVendor[ 4 ], 1 ), std::wstring_view( getMnemonicEnd( pVendor[ 5 ] ) ) );
						break;
					case STYLE_2_DIGITS:
						sUserAgent += std::format( L"{}.{:02}", charint( pVendor[ 2 ] ), charint( pVendor[ 3 ] ) );
						break;
					case STYLE_2_INTS:
						sUserAgent += std::format( L"{}.{:02}", strint( &pVendor[ 2 ], 2 ), strint( &pVendor[ 4 ], 2 ) );
						break;
					case STYLE_BUDDY:
						sUserAgent += std::format( L"{}.{}{}{}", (wchar_t)pVendor[ 2 ], (wchar_t)pVendor[ 3 ], (wchar_t)pVendor[ 4 ], (wchar_t)pVendor[ 5 ] );
						break;
					case STYLE_ROCKET:
						sUserAgent += std::format( L"{}.{} ({}{})", (wchar_t)pVendor[ 2 ], (wchar_t)pVendor[ 3 ], (wchar_t)pVendor[ 4 ], (wchar_t)pVendor[ 5 ] );
						break;
					case STYLE_CTORRENT:
						sUserAgent += std::format( L"{}.{}.{:02}", charint( pVendor[ 2 ] ), charint( pVendor[ 3 ] ), strint( &pVendor[ 4 ], 2 ) );
						break;
					case STYLE_XTORRENT:
						sUserAgent += std::format( L"{}.{} ({})", charint( pVendor[ 2 ] ), charint( pVendor[ 3 ] ), strint( &pVendor[ 4 ], 2 ) );
						break;
					case STYLE_NO_VERS:
						break;
					}
				}
				break;
			}
		}
		if ( sUserAgent.empty() )
			// If we don't want the version, etc.
			sUserAgent = std::format( L"BitTorrent ({}{})",  (wchar_t)pVendor[ 1 ],  (wchar_t)pVendor[ 2 ]  );
	}
	return sUserAgent;
}

void CBTClient::DetermineUserAgent( const Hashes::BtGuid& oGUID )
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	int32_t nNickStart = 0, nNickEnd = 13;
	std::wstring sNick, sUserAgent;

	BOOL bClientExtended = isExtendedBtGuid( oGUID );

	if ( oGUID[ 0 ] == '-' && ( oGUID[ 6 ] == '-' || oGUID[ 7 ] == '-' ) )
	{	// Azureus-style
		sUserAgent = GetAzureusStyleUserAgent( &(oGUID[ 1 ]), 6 );
	}
	else if ( oGUID[4] == '-' && oGUID[5] == '-' && oGUID[6] == '-' && oGUID[7] == '-' )
	{	// Shadow style
		switch ( oGUID[0] )
		{
		case 'A':
			sUserAgent = L"ABC";
			break;
		case 'O':
			sUserAgent = L"Osprey";
			break;
		case 'R':
			sUserAgent = L"Tribler";
			break;
		case 'S':
			sUserAgent = L"Shadow";
			break;
		case 'T':
			sUserAgent = L"BitTornado";
			break;
		case 'U':
			sUserAgent = L"UPnP NAT BT";
			break;
		default: // Unknown client using this naming.
			sUserAgent = std::format( L"{}",  oGUID[0] );
		}

		sUserAgent += std::format( L" {}.{}.{}", charint( oGUID[1] ), charint( oGUID[2] ), charint( oGUID[3] ) );
	}
	else if  ( oGUID[0] == 'M' && oGUID[2] == '-' && oGUID[4] == '-' && oGUID[6] == '-' )
	{	// BitTorrent (Standard client, newer version)
		sUserAgent = std::format( L"BitTorrent {}.{}.{}",  charint( oGUID[1] ) ,  charint( oGUID[3] ),  charint( oGUID[5] )  );
	}
	else if  ( oGUID[0] == 'P' && oGUID[1] == 'l' && oGUID[2] == 'u' && oGUID[3] == 's' )
	{	// BitTorrent Plus
		sUserAgent = std::format( L"BitTorrent Plus {}.{}{}{}",  charint( oGUID[4] ),  charint( oGUID[5] ),  charint( oGUID[6] ),  oGUID[7]  );
	}
	else if  ( oGUID[0] == 'e' && oGUID[1] == 'x' && oGUID[2] == 'b' && oGUID[3] == 'c' )
	{
		// BitLord
		if  ( oGUID[6] == 'L' && oGUID[7] == 'O' && oGUID[8] == 'R' && oGUID[9] == 'D' )
			sUserAgent = std::format( L"BitLord {}.{:02}",  oGUID[4],  oGUID[5]  );
		// Old BitComet
		else
			sUserAgent = std::format( L"BitComet {}.{:02}",  oGUID[4],  oGUID[5]  );
	}
	else if  ( ( oGUID[0] == 'B' && oGUID[1] == 'S' ) || ( oGUID[2] == 'B' && oGUID[3] == 'S' ) )
	{	// BitSpirit
		sUserAgent = L"BitSpirit";
	}
	else if  ( oGUID[0] == 'B' && oGUID[1] == 'T' && oGUID[2] == 'M' )
	{	// BTuga Revolution
		sUserAgent = std::format( L"BTuga Rv {}.{}",  charint( oGUID[3] ),  charint( oGUID[4] )  );
		nNickStart = 5;
	}
	else if  ( ( oGUID[0] == 'b' && oGUID[1] == 't' && oGUID[2] == 'u' && oGUID[3] == 'g' && oGUID[4] == 'a' ) ||
		       ( oGUID[0] == 'o' && oGUID[1] == 'e' && oGUID[2] == 'r' && oGUID[3] == 'n' && oGUID[4] == 'u' ) )
	{	// BTugaXP
		sUserAgent = L"BTugaXP";
	}
	else if  ( oGUID[0] == 'M' && oGUID[1] == 'b' && oGUID[2] == 'r' && oGUID[3] == 's' && oGUID[4] == 't' )
	{	// Burst
		sUserAgent = std::format( L"Burst {}.{}.{}",  charint( oGUID[5] ),  charint( oGUID[7] ),  charint( oGUID[9] )  );
	}
	else if  ( oGUID[0] == 'e' && oGUID[1] == 'X' )
	{	// eXeem
		sUserAgent = L"eXeem";
		nNickStart = 2;
	}
	else if ( oGUID[0] == '-' && oGUID[1] == 'F' && oGUID[2] == 'G' )
	{
		sUserAgent = std::format( L"FlashGet {}.{}{}",  ( charint( oGUID[3] ) * 10 + charint( oGUID[4] ) ),  charint( oGUID[5] ),  charint( oGUID[6] )  );
	}
	else if  ( oGUID[0] == '-' && oGUID[1] == 'G' && oGUID[2] == '3' )
	{	// G3 Torrent
		sUserAgent = L"G3 Torrent";
		nNickStart = 3;
		nNickEnd = 11;
	}
	else if ( oGUID[0] == '1' && oGUID[1] == '0' && oGUID[2] == '-' && oGUID[3] == '-' && oGUID[4] == '-' && oGUID[5] == '-' && oGUID[6] == '-' && oGUID[7] == '-' && oGUID[8] == '-' )
	{
		sUserAgent = L"JVTorrent";
	}
	else if ( oGUID[0] == 'L' && oGUID[1] == 'I' && oGUID[2] == 'M' && oGUID[3] == 'E' )
	{
		sUserAgent = L"Limewire";
	}
	else if  ( oGUID[2] == 'R' && oGUID[3] == 'S' )
	{	// Rufus
		// The first two bits are version numbers. e.g. 0.6.5 = (0)(6+5) = char(0)char(11)
		// The same with BitMagnet
		sUserAgent = L"Rufus";
		nNickStart = 4;
		nNickEnd = 12;
	}
	else if  ( oGUID[2] == 'B' && oGUID[3] == 'M' )
	{	// BitMagnet, the former Rufus
		sUserAgent = L"BitMagnet";
		nNickStart = 4;
		nNickEnd = 12;
	}
	else if  ( oGUID[0] == '-' && oGUID[1] == 'M' && oGUID[2] == 'L' )
	{	// MLdonkey
		sUserAgent = std::format( L"MLdonkey {}.{}.{}",  charint( oGUID[3] ) ,  charint( oGUID[5] ) ,  charint( oGUID[7] )  );
	}
	else if  ( oGUID[0] == 'O' && oGUID[1] == 'P' )
	{	// Opera
		sUserAgent = std::format( L"Opera {}{}{}{}",  oGUID[2] - '0',  oGUID[3] - '0',  oGUID[4] - '0',  oGUID[5] - '0'  );
	}
	else if  ( ( oGUID[0] == 'a' && oGUID[1] == '0' && oGUID[2] == '0' && oGUID[3] == '-' && oGUID[4] == '-' && oGUID[5] == '-' && oGUID[6] == '0' ) || ( oGUID[0] == 'a' && oGUID[1] == '0' && oGUID[2] == '2' && oGUID[3] == '-' && oGUID[4] == '-' && oGUID[5] == '-' && oGUID[6] == '0' ) )
	{	// Swarmy
		sUserAgent = L"Swarmy";
	}
	else if ( oGUID[0] == '3' && oGUID[1] == '4' && oGUID[2] == '6' && oGUID[3] == '-' )
	{
		sUserAgent = L"TorrentTopia";
	}
	else if  ( oGUID[0] == 'X' && oGUID[1] == 'B' && oGUID[2] == 'T' )
	{	// XBT
		sUserAgent = std::format( L"XBT {}.{}.{}",  charint( oGUID[3] ),  charint( oGUID[4] ),  charint( oGUID[5] )  );
	}
	else if  ( !oGUID[0] && !oGUID[1] && !oGUID[2] && !oGUID[3] && !oGUID[4] && !oGUID[5] && !oGUID[6] && !oGUID[7] && oGUID[8] && oGUID[9] && oGUID[10] && oGUID[11] && oGUID[12] && oGUID[13] && oGUID[14] && oGUID[15] && oGUID[16] == 'U' && oGUID[17] == 'D' && oGUID[18] == 'P' && oGUID[19] == '0' )
	{	// BitSpirit	(Spoofed Client ID)	// GUID 0 - 7: 0	GUID 8 - 15: !0	GUID 16 -19: UDP0	// ToDO: Check that other clients don't use this method
		sUserAgent = L"BitSpirit";
	}

	if ( ! bClientExtended )
	{
		bClientExtended = VendorCache.IsExtended( sUserAgent.c_str() );
	}

	if ( sUserAgent.empty() )
	{	// Unknown peer ID string
		sUserAgent = bClientExtended ? L"Shareaza" : protocolNames[ PROTOCOL_BT ];
		wprintf( L"[BT] Unknown client: %.20hs\n", (const char*)&oGUID[0] );
	}

	if ( nNickStart > 0 )
		for ( int32_t i = nNickStart; i <= nNickEnd; i++ )	// Extract nick from oGUID
		{
			if ( oGUID[i] == NULL ) break;

			sNick += std::format( L"{}", (wchar_t)oGUID[i] );
		}

	SetUserAgent( sUserAgent, bClientExtended, sNick );
}

void CBTClient::SetUserAgent(const std::wstring& sUserAgent, BOOL bClientExtended, const std::wstring& sNick)
{
	m_sUserAgent = sUserAgent;
	/* Replace */ for ( size_t rpos = 0; ( rpos = m_sUserAgent.find(  L'\x03bc', rpos ) ) != std::wstring::npos; ) { m_sUserAgent.replace( rpos, 1, 1, L'\x00b5' ); rpos += 1; }; // "mu" (Alt + 0181)

	if ( bClientExtended )
		m_bClientExtended = TRUE;

	if ( m_pDownloadTransfer )
	{
		m_pDownloadTransfer->m_sUserAgent = m_sUserAgent;
		m_pDownloadTransfer->m_bClientExtended = m_bClientExtended;
		if ( CDownloadSource* pSource = GetSource() )
		{
			pSource->m_sServer = m_sUserAgent;
			if ( sNick.length() ) pSource->m_sNick = sNick;
			pSource->m_bClientExtended = ( m_bClientExtended && ! pSource->m_bPushOnly );
		}
	}

	if ( m_pUploadTransfer )
	{
		m_pUploadTransfer->m_sUserAgent = m_sUserAgent;
		if ( sNick.length() ) m_pUploadTransfer->m_sRemoteNick = sNick;
		m_pUploadTransfer->m_bClientExtended = m_bClientExtended;
	}
}

CDownloadSource* CBTClient::GetSource() const
{
	return m_pDownloadTransfer ? m_pDownloadTransfer->GetSource() : NULL;
}

//////////////////////////////////////////////////////////////////////
// CBTClient packet switch

BOOL CBTClient::OnPacket(CBTPacket* pPacket)
{

	if ( m_pHost.sin_addr.s_addr )
		pPacket->SmartDump( &m_pHost, FALSE, FALSE );
	else
		pPacket->SmartDump( &m_pHostIPv6, FALSE, FALSE );

	switch ( pPacket->m_nType )
	{
	case BT_PACKET_KEEPALIVE:
		break;

	case BT_PACKET_CHOKE:
		if ( m_pDownloadTransfer != NULL && ! m_pDownloadTransfer->OnChoked( pPacket ) ) return FALSE;
		m_pDownload->ChokeTorrent();
		break;

	case BT_PACKET_UNCHOKE:
		if ( m_pDownloadTransfer != NULL && ! m_pDownloadTransfer->OnUnchoked( pPacket ) ) return FALSE;
		m_pDownload->ChokeTorrent();
		break;

	case BT_PACKET_INTERESTED:
		if ( ! m_pUploadTransfer->OnInterested( pPacket ) ) return FALSE;
		m_pDownload->ChokeTorrent();
		break;

	case BT_PACKET_NOT_INTERESTED:
		if ( ! m_pUploadTransfer->OnUninterested( pPacket ) ) return FALSE;
		m_pDownload->ChokeTorrent();
		break;

	case BT_PACKET_HAVE:
		return m_pDownloadTransfer == NULL || m_pDownloadTransfer->OnHave( pPacket );

	case BT_PACKET_BITFIELD:
		return m_pDownloadTransfer == NULL || m_pDownloadTransfer->OnBitfield( pPacket );

	case BT_PACKET_REQUEST:
		return m_pUploadTransfer->OnRequest( pPacket );

	case BT_PACKET_PIECE:
		if ( m_nRequested > 0 ) m_nRequested--;
		return m_pDownloadTransfer == NULL || m_pDownloadTransfer->OnPiece( pPacket );

	case BT_PACKET_CANCEL:
		return m_pUploadTransfer->OnCancel( pPacket );

	case BT_PACKET_DHT_PORT:
		return OnDHTPort( pPacket );

	case BT_PACKET_EXTENSION:
		// BEP 10 extension IDs are negotiated per connection. Use the IDs the peer
		// advertised in its extended handshake, falling back to Shareaza's defaults.
		if ( pPacket->m_nExtension == BT_EXTENSION_HANDSHAKE )
			return OnExtendedHandshake( pPacket );
		if ( ( m_nUtMetadataID && pPacket->m_nExtension == m_nUtMetadataID ) ||
			 ( ! m_nUtMetadataID && pPacket->m_nExtension == BT_EXTENSION_UT_METADATA ) )
			return OnMetadataRequest( pPacket );
		if ( ( m_nUtPexID && pPacket->m_nExtension == m_nUtPexID ) ||
			 ( ! m_nUtPexID && pPacket->m_nExtension == BT_EXTENSION_UT_PEX ) )
			return OnUtPex( pPacket );
		if ( ( m_nLtTexID && pPacket->m_nExtension == m_nLtTexID ) ||
			 ( ! m_nLtTexID && pPacket->m_nExtension == BT_EXTENSION_LT_TEX ) )
			return OnLtTex( pPacket );
		break;

	case BT_PACKET_HANDSHAKE:
		return OnBeHandshake( pPacket );

	case BT_PACKET_SOURCE_REQUEST:
		return OnSourceRequest( pPacket );

	case BT_PACKET_SOURCE_RESPONSE:
		return m_pDownloadTransfer == NULL || m_pDownloadTransfer->OnSourceResponse( pPacket );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient advanced handshake

void CBTClient::SendBeHandshake()
{
	// Send extended handshake (for G2 capable clients)
	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_HANDSHAKE );
	CBENode* pRoot = pPacket->m_pNode;
	assert( pRoot );

	std::wstring strNick = MyProfile.GetNick().substr( 0,  255  ); // Truncate to 255 characters
	if ( strNick.length() )
		pRoot->Add( BT_DICT_NICKNAME )->SetString( strNick );

	pRoot->Add( BT_DICT_SRC_EXCHANGE )->SetInt( BT_HANDSHAKE_SOURCE );
	pRoot->Add( BT_DICT_USER_AGENT )->SetString( Settings.SmartAgent() );

	Send( pPacket );
}

BOOL CBTClient::OnBeHandshake(CBTPacket* pPacket)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	const CBENode* pRoot = pPacket->m_pNode;
	assert( pRoot );

	if ( const CBENode* pAgent = pRoot->GetNode( BT_DICT_USER_AGENT ) )
	{
		if ( pAgent->IsType( CBENode::beString ) )
		{
			std::wstring sUserAgent = pAgent->GetString();
			sUserAgent.erase( 0, sUserAgent.find_first_not_of( L" \t\r\n" ) ), sUserAgent.erase( sUserAgent.find_last_not_of( L" \t\r\n" ) + 1 );

			SetUserAgent( sUserAgent, TRUE );

			if ( Security.IsClientBanned( m_sUserAgent ) )
			{
				Close( L"Client %s has a prohibited user agent \"%s\", banning." );
				return FALSE;
			}
		}
	}

	if ( const CBENode* pNick = pRoot->GetNode( BT_DICT_NICKNAME ) )
	{
		if ( pNick->IsType( CBENode::beString ) )
		{
			if ( CDownloadSource* pSource = GetSource() )
			{
				pSource->m_sNick = pNick->GetString();
			}
		}
	}

	if ( const CBENode* pExchange = pRoot->GetNode( BT_DICT_SRC_EXCHANGE ) )
	{
		m_nSrcExchangeID = (uint8_t)pExchange->GetInt();
	}

	wprintf( L"BitTorrent coupling with %s is extended protocol, identified \"%s\".\n", m_sAddress.c_str(), m_sUserAgent.c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient source request

void CBTClient::SendSourceRequest()
{
	if ( m_nSrcExchangeID && m_pDownloadTransfer )
	{
		Send( CBTPacket::New( BT_PACKET_SOURCE_REQUEST ) );
	}
}

BOOL CBTClient::OnSourceRequest(CBTPacket* /*pPacket*/)
{
	if ( ! m_pDownload )
		return TRUE;

	CBTPacket* pResponse = CBTPacket::New( BT_PACKET_SOURCE_RESPONSE );
	CBENode* pRoot = pResponse->m_pNode;
	assert( pRoot );

	CBENode* pPeers = pRoot->Add( BT_DICT_PEERS );
	for ( auto posSource = m_pDownload->GetList().begin(); posSource != m_pDownload->GetList().end(); )
	{
		CDownloadSource* pSource = *posSource++;

		if ( ! pSource->IsConnected() )
			continue;

		if ( pSource->m_nProtocol == PROTOCOL_BT )
		{
			CBENode* pPeer = pPeers->Add();
			CShareazaURL oURL;

			if ( oURL.Parse( pSource->m_sURL.c_str() ) && oURL.m_oBTC )
				pPeer->Add( BT_DICT_PEER_ID )->SetString( &*oURL.m_oBTC.begin(), oURL.m_oBTC.byteCount );

			const char* pszIP = inet_ntoa( pSource->m_pAddress );
			pPeer->Add( BT_DICT_PEER_IP )->SetString( std::wstring( pszIP, pszIP + strlen( pszIP ) ) );
			pPeer->Add( BT_DICT_PEER_PORT )->SetInt( pSource->m_nPort );
		}
		else if (	pSource->m_nProtocol == PROTOCOL_HTTP &&
					pSource->m_bReadContent == TRUE &&
					pSource->m_bPushOnly == FALSE )
		{
			CBENode* pPeer = pPeers->Add();
			pPeer->Add( BT_DICT_PEER_URL )->SetString( pSource->m_sURL );
		}
	}

	if ( pPeers->GetCount() == 0 )
	{
		pResponse->Release();
		return TRUE;
	}

	Send( pResponse );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient DHT

void CBTClient::SendDHTPort()
{
	if ( CBTPacket* pResponse = CBTPacket::New( BT_PACKET_DHT_PORT ) )
	{
		pResponse->WriteShortBE( Network.GetPort() );

		Send( pResponse );
	}
}

BOOL CBTClient::OnDHTPort(CBTPacket* pPacket)
{
	if ( pPacket && pPacket->GetRemaining() == 2 )
	{
		// Test this node via UDP
		if ( m_pHost.sin_addr.s_addr )
			DHT.Ping( &m_pHost.sin_addr, pPacket->ReadShortBE() );
		else
			DHT.Ping( &m_pHostIPv6.sin6_addr, pPacket->ReadShortBE() );
	}
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTClient Extension

void CBTClient::SendExtendedHandshake()
{
	if ( CBTPacket* pResponse = CBTPacket::New( BT_PACKET_EXTENSION, BT_EXTENSION_HANDSHAKE ) )
	{
		if ( CBENode* pRoot = pResponse->m_pNode )
		{
			if ( CBENode* pM = pRoot->Add( BT_DICT_EXT_MSG ) )
			{
				pM->Add( BT_DICT_UT_PEX )->SetInt( BT_EXTENSION_UT_PEX );

				if (  m_pDownload->IsTorrent() &&
					! m_pDownload->m_pTorrent.m_bPrivate )
				{
					pM->Add( BT_DICT_UT_METADATA )->SetInt( BT_EXTENSION_UT_METADATA );
					if ( m_pDownload->m_pTorrent.GetInfoSize() )
					{
						pRoot->Add( BT_DICT_METADATA_SIZE )->SetInt( m_pDownload->m_pTorrent.GetInfoSize() );
					}
				}

				if (  m_pDownload->IsTorrent() &&
					! m_pDownload->m_pTorrent.m_bPrivate )
				{
					pM->Add( BT_DICT_LT_TEX )->SetInt( BT_EXTENSION_LT_TEX );
					pRoot->Add( BT_DICT_TRACKERS )->SetString( m_pDownload->m_pTorrent.GetTrackerHash() );
				}

				pRoot->Add( BT_DICT_PORT )->SetInt( Network.GetPort() );
				pRoot->Add( BT_DICT_VENDOR )->SetString( Settings.SmartAgent() );

				if ( IsIPv6Host() )
					pRoot->Add( BT_DICT_YOURIP )->SetString( &m_pHostIPv6.sin6_addr, 16 );
				else
					pRoot->Add( BT_DICT_YOURIP )->SetString( &m_pHost.sin_addr, 4 );

				IN6_ADDR nMyAddressIPv6 = Network.GetMyAddressFor( &m_pHostIPv6.sin6_addr );
				if ( !IN6_IS_ADDR_UNSPECIFIED( &nMyAddressIPv6 ) )
						pRoot->Add( BT_DICT_IPV6 )->SetString( &nMyAddressIPv6, 16 );

				IN_ADDR nMyAddress = Network.GetMyAddressFor( &m_pHost.sin_addr );
				if ( nMyAddress.s_addr != 0 )
					pRoot->Add( BT_DICT_IPV4 )->SetString( &nMyAddress, 4 );

				pRoot->Add( BT_DICT_REQQ )->SetInt( Settings.BitTorrent.RequestLimit );

				Send( pResponse, FALSE );
			}
			// else Out of Memory
		}
		// else Out of Memory

		pResponse->Release();
	}
	// else Out of Memory
}

BOOL CBTClient::OnExtendedHandshake(CBTPacket* pPacket)
{
	const CBENode* pRoot = pPacket->m_pNode;

	const CBENode* pVendor = pRoot->GetNode( BT_DICT_VENDOR );
	if ( pVendor && pVendor->IsType( CBENode::beString ) )
	{
		std::wstring sUserAgent = pVendor->GetString();
		sUserAgent.erase( 0, sUserAgent.find_first_not_of( L" \t\r\n" ) ), sUserAgent.erase( sUserAgent.find_last_not_of( L" \t\r\n" ) + 1 );

		// Is this a good vendor string?
		uint32_t nDots = 0, nNumbers = 0, nAlphas = 0;
		for ( const wchar_t* ch = sUserAgent.c_str(); *ch; ++ch )
		{
			if ( ( *ch >= L'a' && *ch <= L'z' ) || ( *ch >= L'A' && *ch <= L'Z' ) )
				++nAlphas;
			else if ( *ch >= L'0' && *ch <= L'9' )
				++nNumbers;
			else if ( *ch == L'.' )
				++nDots;
		}
		if ( nDots > 0 && nNumbers > 0 && nAlphas > 3 )
		{
			SetUserAgent( sUserAgent );

			if ( Security.IsClientBanned( m_sUserAgent ) )
			{
				Close( L"Client %s has a prohibited user agent \"%s\", banning." );
				return FALSE;
			}
		}
	}

	const CBENode* pYourIP = pRoot->GetNode( BT_DICT_YOURIP );
	if ( pYourIP && pYourIP->IsType( CBENode::beString ) )
	{
		if ( IsIPv6Host() )
		{
			if ( pYourIP->m_nValue == 16 )
				// IPv6
				Network.AcquireLocalAddress( *(const IN6_ADDR*)pYourIP->m_pValue, 0, &m_pHostIPv6.sin6_addr);
			
		}
		else
		{
			if ( pYourIP->m_nValue == 4 )
				// IPv4
				Network.AcquireLocalAddress( *(const IN_ADDR*)pYourIP->m_pValue, 0, &m_pHost.sin_addr );
		}
	}

	if ( const CBENode* pRequestPipe = pRoot->GetNode( BT_DICT_REQQ ) )
		m_nRequestPipe = pRequestPipe->GetInt();

	if ( m_pDownload )
	{
		uint16_t nPort = 0;

		if ( const CBENode* pPort = pRoot->GetNode( BT_DICT_PORT ) )
			nPort = pPort->GetInt();

		if ( IsIPv6Host() )
		{
			if ( nPort == 0 )
			{
				if ( m_bInitiated )
					nPort = ntohs( m_pHostIPv6.sin6_port );
			}
			else if ( nPort != ntohs( m_pHostIPv6.sin6_port ) )
				m_pDownload->AddSourceBT( Hashes::BtGuid(), &m_pHostIPv6.sin6_addr, nPort );
			
			if ( nPort )
				if ( const CBENode* pIPv4 = pRoot->GetNode( BT_DICT_IPV4 ) )
				{
					if ( pIPv4->m_nValue == 4 )
					{
						IN_ADDR nAddress = * ( IN_ADDR * ) pIPv4->m_pValue;
						m_pDownload->AddSourceBT( Hashes::BtGuid(), &nAddress, nPort );
					}
				}
		}
		else
		{
			if ( nPort == 0 )
			{
				if ( m_bInitiated )
					nPort = ntohs( m_pHost.sin_port );
			}
			else if ( nPort != ntohs( m_pHost.sin_port ) )
				m_pDownload->AddSourceBT( Hashes::BtGuid(), &m_pHost.sin_addr, nPort );

			if ( nPort )
				if ( const CBENode* pIPv6 = pRoot->GetNode( BT_DICT_IPV6 ) )
				{
					if ( pIPv6->m_nValue == 16 )
					{
						IN6_ADDR nAddress = * ( IN6_ADDR * ) pIPv6->m_pValue;
						m_pDownload->AddSourceBT( Hashes::BtGuid(), &nAddress, nPort );
					}
				}
		}
	}


	if ( const CBENode* pMetadata = pRoot->GetNode( BT_DICT_EXT_MSG ) )
	{
		if ( const CBENode* pUtMetadata = pMetadata->GetNode( BT_DICT_UT_METADATA ) )
		{
			m_nUtMetadataID = (uint8_t)pUtMetadata->GetInt();
			if ( m_nUtMetadataID && ! m_pDownload->m_pTorrent.m_pBlockBTH ) // Send first info request
			{
				int32_t nNextPiece = m_pDownload->m_pTorrent.NextInfoPiece();
				if ( nNextPiece >= 0 )
					SendInfoRequest( nNextPiece );
			}
		}
		if ( const CBENode* pUtMetadataSize = pRoot->GetNode( BT_DICT_METADATA_SIZE ) )
		{
			m_nUtMetadataSize = (QWORD)pUtMetadataSize->GetInt();
		}

		if ( const CBENode* pUtPex = pMetadata->GetNode( BT_DICT_UT_PEX ) )
		{
			uint8_t nOldUtPexID = m_nUtPexID;
			m_nUtPexID = (uint8_t)pUtPex->GetInt();
			if ( ! nOldUtPexID && m_nUtPexID )
			{
				SendUtPex();
				m_tLastUtPex = uv_hrtime();
			}
		}

		if ( const CBENode* pLtTex = pMetadata->GetNode( BT_DICT_LT_TEX ) )
		{
			m_nLtTexID = (uint8_t)pLtTex->GetInt();
		}
		if ( const CBENode* pLtTexTrackers = pRoot->GetNode( BT_DICT_TRACKERS ) )
		{
			std::wstring sRemoteHash = pLtTexTrackers->GetString();
			std::wstring sLocalHash = m_pDownload->m_pTorrent.GetTrackerHash();
			if ( sRemoteHash != sLocalHash && m_nLtTexID )
			{
				SendLtTex();
			}
		}
	}

	return TRUE;
}

void CBTClient::SendMetadataRequest(QWORD nPiece)
{
	assert( m_nUtMetadataID );

	CBTPacket* pResponse = CBTPacket::New( BT_PACKET_EXTENSION, m_nUtMetadataID );
	CBENode* pRoot = pResponse->m_pNode;
	assert( pRoot );

	pRoot->Add( BT_DICT_PIECE )->SetInt( nPiece );

	CBuffer pOutput;

	uint8_t* pInfoPiece = NULL;
	uint32_t InfoLen = m_pDownload->m_pTorrent.GetInfoPiece( (uint32_t)nPiece, &pInfoPiece );
	if ( InfoLen == 0 || m_pDownload->m_pTorrent.m_bPrivate )
	{
		pRoot->Add( BT_DICT_MSG_TYPE )->SetInt( UT_METADATA_REJECT );
	}
	else
	{
		pRoot->Add( BT_DICT_MSG_TYPE )->SetInt( UT_METADATA_DATA );
		pRoot->Add( BT_DICT_TOTAL_SIZE )->SetInt( m_pDownload->m_pTorrent.GetInfoSize() );

		pResponse->Write( pInfoPiece, InfoLen );
	}

	Send( pResponse );
}

void CBTClient::SendInfoRequest(QWORD nPiece)
{
	uint8_t nUtMetadataID = m_nUtMetadataID ? m_nUtMetadataID : BT_EXTENSION_UT_METADATA;

	CBTPacket* pResponse = CBTPacket::New( BT_PACKET_EXTENSION, nUtMetadataID );
	CBENode* pRoot = pResponse->m_pNode;

	pRoot->Add( BT_DICT_MSG_TYPE )->SetInt( UT_METADATA_REQUEST ); //Request
	pRoot->Add( BT_DICT_PIECE )->SetInt( nPiece );

	Send( pResponse );
}

BOOL CBTClient::OnMetadataRequest(CBTPacket* pPacket)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	const CBENode* pRoot = pPacket->m_pNode;

	if ( CBENode* pMsgType = pRoot->GetNode( BT_DICT_MSG_TYPE ) )
	{
		if ( CBENode* pPiece = pRoot->GetNode( BT_DICT_PIECE ) )
		{
			QWORD nMsgType	= (QWORD)pMsgType->GetInt();
			QWORD nPiece	= (QWORD)pPiece->GetInt();

			if ( nMsgType == UT_METADATA_REQUEST )
			{
				if ( m_nUtMetadataID )
					SendMetadataRequest( nPiece );
			}
			else if ( nMsgType == UT_METADATA_DATA )
			{
				if ( CBENode* pTotalSize = pRoot->GetNode( BT_DICT_TOTAL_SIZE ) )
				{
					QWORD nTotalSize = (QWORD)pTotalSize->GetInt();
					assert( ! ( m_nUtMetadataSize && m_nUtMetadataSize != nTotalSize ) );
					if ( ! m_nUtMetadataSize )
						m_nUtMetadataSize = nTotalSize;
				}

				if ( m_nUtMetadataSize && ! m_pDownload->m_pTorrent.m_pBlockBTH )
				{
					if ( m_pDownload->m_pTorrent.LoadInfoPiece( pPacket->m_pBuffer, (uint32_t)pPacket->m_nLength, (uint32_t)m_nUtMetadataSize, (uint32_t)nPiece ) ) // If full info loaded
					{
						 m_pDownload->SetTorrent();
					}
					else
					{
						int32_t nNextPiece = m_pDownload->m_pTorrent.NextInfoPiece();
						assert( nNextPiece > nPiece );
						if ( nNextPiece >= 0 && m_nUtMetadataID )
							SendInfoRequest( nNextPiece );
					}
				}
			}
		}
	}

	return TRUE;
}


void CBTClient::SendUtPex(uint64_t tAfter)
{
	if ( m_nUtPexID == 0 )
		// Unsupported
		return;

	CBuffer pAddedBuffer;
	CBuffer pAddedFalgsBuffer;
	CBuffer pDroppedBuffer;

	CBuffer pAddedBufferIPv6;
	CBuffer pAddedFalgsBufferIPv6;
	CBuffer pDroppedBufferIPv6;

	// http://bittorrent.org/beps/bep_0011.html
	// The extension message itself consists of the bittorrent/extension message header 
	// and the following bencoded payload:

	// {
	//   added: <one or more contacts in IPv4 compact format (string)>
	//   added.f: <optional, bit-flags, 1 byte per added IPv4 peer (string)>
	//   added6: <one or more contacts IPv6 compact format (string)>,
	//   added6.f: <optional, bit-flags, 1 byte per added IPv6 peer (string)>,
	//   dropped: <one or more contacts in IPv6 compact format (string)>,
	//   dropped6: <one or more contacts in IPv6 compact format (string)>
	// }

	for ( auto posSource = m_pDownload->GetList().begin(); posSource != m_pDownload->GetList().end(); )
	{
		CDownloadSource* pSource = *posSource++;

		if ( pSource->m_nProtocol != PROTOCOL_BT )
			 continue;

		const CDownloadTransfer* pTransfer = pSource->GetTransfer();

		uint16_t nPort = htons( pSource->m_nPort );

		if ( ! pTransfer ||								 // Not connected
			 pTransfer->m_nState <= dtsConnecting ) 	 // Not connected
		{
			if ( pSource->m_tDropped > 0 && pSource->m_tDropped > tAfter )
			{
				if ( pSource->IsIPv6Source() )
				{
					pDroppedBufferIPv6.Add( &pSource->m_pAddressIPv6, sizeof( IN6_ADDR ) );
					pDroppedBufferIPv6.Add( &nPort, 2 );
				}
				else
				{
					pDroppedBuffer.Add( &pSource->m_pAddress, 4 );
					pDroppedBuffer.Add( &nPort, 2 );
				}
			}
		
			continue;
		}

		if ( pTransfer->m_tConnected < tAfter ) // Not new
			continue;
		
		const CDownloadTransferBT* pBTDownload =
			static_cast< const CDownloadTransferBT* >( pTransfer );

		// 0x01 	prefers encryption, as indicated by e field in extension handshake
		// 0x02 	seed/upload_only
		// 0x04 	supports uTP
		// 0x08 	peer indicated ut_holepunch support in extension handshake
		// 0x10 	outgoing connection, peer is reachable

		uint8_t nFlag = ( pBTDownload->m_pClient->m_bPrefersEncryption ? 1 : 0 ) |
					 ( pBTDownload->m_pClient->m_bSeeder ? 2 : 0 ) |
					 ( pBTDownload->m_pClient->m_bInitiated ? 0x10 : 0 );

		if ( pSource->IsIPv6Source() )
		{
			pAddedBufferIPv6.Add( &pSource->m_pAddressIPv6, sizeof( IN6_ADDR ) );
			pAddedBufferIPv6.Add( &nPort, 2 );

			pAddedFalgsBufferIPv6.Add ( &nFlag, 1 );
		}
		else
		{
			pAddedBuffer.Add( &pSource->m_pAddress, 4 );
			pAddedBuffer.Add( &nPort, 2 );

			pAddedFalgsBuffer.Add ( &nFlag, 1 );
		}

	}

	if ( pAddedBuffer.m_nLength )
	{
		CBTPacket* pResponse = CBTPacket::New( BT_PACKET_EXTENSION, m_nUtPexID );
		CBENode* pRoot = pResponse->m_pNode;

		pRoot->Add( BT_DICT_ADDED )->SetString( pAddedBuffer.GetData(), pAddedBuffer.GetCount() );
		pRoot->Add( BT_DICT_ADDED_F )->SetString( pAddedFalgsBuffer.GetData(), pAddedFalgsBuffer.GetCount() );
		
		pRoot->Add( BT_DICT_ADDED6 )->SetString( pAddedBufferIPv6.GetData(), pAddedBufferIPv6.GetCount() );
		pRoot->Add( BT_DICT_ADDED6_F )->SetString( pAddedFalgsBufferIPv6.GetData(), pAddedFalgsBufferIPv6.GetCount() );

		pRoot->Add( BT_DICT_DROPPED )->SetString( pDroppedBuffer.GetData(), pDroppedBuffer.GetCount() );
		pRoot->Add( BT_DICT_DROPPED6 )->SetString( pDroppedBufferIPv6.GetData(), pDroppedBufferIPv6.GetCount() );

		Send( pResponse );
	}
}

BOOL CBTClient::OnUtPex(CBTPacket* pPacket)
{
	const CBENode* pRoot = pPacket->m_pNode;

	CBENode* pPeersAdd = pRoot->GetNode( BT_DICT_ADDED );
    QWORD	 nPeersAddCount = 0;
	if ( pPeersAdd && pPeersAdd->m_nValue && 0 == ( pPeersAdd->m_nValue % 6 ) )
		nPeersAddCount = pPeersAdd->m_nValue / 6;

	CBENode* pPeersAddIPv6 = pRoot->GetNode( BT_DICT_ADDED6 );
	QWORD	 nPeersAddIPv6Count = 0;
	if ( pPeersAddIPv6 && pPeersAddIPv6->m_nValue && 0 == ( pPeersAddIPv6->m_nValue % 18 )  )
		nPeersAddIPv6Count = pPeersAddIPv6->m_nValue / 18;

	CBENode* pPeersDrop = pRoot->GetNode( BT_DICT_DROPPED );
    QWORD	 nPeersDropCount = 0;
	if ( pPeersDrop && pPeersDrop->m_nValue )
		nPeersDropCount = pPeersDrop->m_nValue / 6;

	CBENode* pPeersDropIPv6 = pRoot->GetNode( BT_DICT_DROPPED6 );
	QWORD	 nPeersDropIPv6Count = 0;
	if ( pPeersDropIPv6 && pPeersDropIPv6->m_nValue && 0 == ( pPeersDropIPv6->m_nValue % 18 )  )
		nPeersDropIPv6Count = pPeersDropIPv6->m_nValue / 18;


	for ( auto posSource = m_pDownload->GetList().begin();
		  posSource != m_pDownload->GetList().end() && ( nPeersAddCount > 0
		  || nPeersAddIPv6Count > 0
		  ||  nPeersDropCount > 0
		  || nPeersDropIPv6Count > 0 ) ; )
	{
		CDownloadSource* pSource = *posSource++;

		if ( pSource->m_nProtocol != PROTOCOL_BT )
			continue;

		if ( pSource->IsIPv6Source() )
		{
			if ( nPeersAddIPv6Count > 0 ) // IPv6 + Port
			{
				uint16_t nPort = htons( pSource->m_nPort );
				uint8_t* pPointer = (uint8_t*)pPeersAddIPv6->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeersAddIPv6->m_nValue / 18 ; nPeer > 0 ; nPeer --, pPointer += 18 )
				{
					if ( memcmp( &pSource->m_pAddressIPv6, pPointer, 16 ) == 0
						 && memcmp( &nPort, (pPointer + 16), 2 ) == 0 )
					{
						nPeersAddIPv6Count--;
						memset( (void*) pPointer, 0, 18 );
						break;
					}
				}
			}
		}
		else
		{
			if ( nPeersAddCount  > 0 ) // IPv4 + Port
			{
				uint16_t nPort = htons( pSource->m_nPort );
				uint8_t* pPointer = (uint8_t*)pPeersAdd->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeersAdd->m_nValue / 6 ; nPeer > 0 ; nPeer --, pPointer += 6 )
				{
					if ( memcmp( &pSource->m_pAddress, pPointer, 4 ) == 0
						 && memcmp( &nPort, (pPointer + 4), 2 ) == 0 )
					{
						nPeersAddCount--;
						memset( (void *)pPointer, 0, 6 );
						break;
					}
				}
			}
		}

		if ( pSource->IsIPv6Source() )
		{
			if ( nPeersDropIPv6Count > 0 ) // IPv6 + Port
			{
				uint16_t nPort = htons( pSource->m_nPort );
				const uint8_t* pPointer = (const uint8_t*)pPeersDropIPv6->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeersDropIPv6->m_nValue / 18 ; nPeer > 0 ; nPeer --, pPointer += 18 )
				{
					if ( memcmp( &pSource->m_pAddressIPv6, pPointer, 16 ) == 0
						 && memcmp( &nPort, (pPointer + 16), 2 ) == 0 )
					{
						nPeersDropIPv6Count--;
						if ( !pSource->IsConnected() )
							pSource->m_tAttempt = pSource->CalcFailureDelay();
						break;
					}
				}
			}
		}
		else
		{
			if ( nPeersDropCount  > 0 ) // IPv4 + Port
			{
				uint16_t nPort = htons( pSource->m_nPort );
				const uint8_t* pPointer = (const uint8_t*)pPeersDrop->m_pValue;

				for ( int32_t nPeer = (int32_t)pPeersDrop->m_nValue / 6 ; nPeer > 0 ; nPeer --, pPointer += 6 )
				{
					if ( memcmp( &pSource->m_pAddress, pPointer, 4 ) == 0
						 && memcmp( &nPort, (pPointer + 4), 2 ) == 0 )
					{
						nPeersDropCount--;
						if ( !pSource->IsConnected() )
							pSource->m_tAttempt = pSource->CalcFailureDelay();
						break;
					}
				}
			}
		}
	}
	
	if ( nPeersAddCount ) // IPv4
	{
		const uint8_t* pPointer = (const uint8_t*)pPeersAdd->m_pValue;

		for ( int32_t nPeer = (int32_t)pPeersAdd->m_nValue / 6 ; nPeer > 0; nPeer --, pPointer += 6 )
		{
			const IN_ADDR* pAddress = (const IN_ADDR*)pPointer;
			uint16_t nPort = *(const uint16_t*)( pPointer + 4 );
			m_pDownload->AddSourceBT( Hashes::BtGuid(), pAddress, ntohs( nPort ) );
		}
	}

	if ( nPeersAddIPv6Count ) // IPv6
	{
		const uint8_t* pPointer = (const uint8_t*)pPeersAddIPv6->m_pValue;

		for ( int32_t nPeer = (int32_t)pPeersAddIPv6->m_nValue / 18 ; nPeer > 0; nPeer --, pPointer += 18 )
		{
			const IN6_ADDR* pAddress = (const IN6_ADDR*)pPointer;
			uint16_t nPort = *(const uint16_t*)( pPointer + 16 );
			m_pDownload->AddSourceBT( Hashes::BtGuid(), pAddress, ntohs( nPort ) );
		}
	}

	return TRUE;
}

void CBTClient::SendLtTex()
{
	if ( m_nLtTexID == 0 )
		// Unsupported
		return;

	if ( m_pDownload->m_pTorrent.m_bPrivate )
		// Don't send private tracker URLs
		return;

	int32_t nCount = m_pDownload->m_pTorrent.GetTrackerCount();
	if ( nCount == 0 )
		return;

	CBTPacket* pResponse = CBTPacket::New( BT_PACKET_EXTENSION, m_nLtTexID );
	CBENode* pRoot = pResponse->m_pNode;

	CBENode* pList = pRoot->Add( BT_DICT_ADDED )->Add();
	for ( int32_t i = 0; i < nCount; i++ )
	{
		pList->Add()->SetString(
			m_pDownload->m_pTorrent.GetTrackerAddress( i ) );
	}

	Send( pResponse );
}

BOOL CBTClient::OnLtTex(CBTPacket* pPacket)
{
	const CBENode* pRoot = pPacket->m_pNode;

	if ( CBENode* pTrackerList = pRoot->GetNode( BT_DICT_ADDED ) )
	{
		int32_t nCount = pTrackerList->GetCount();
		for ( int32_t i = 0; i < nCount; ++i )
		{
			if ( CBENode* pTracker = pTrackerList->GetNode( i ) )
			{
				m_pDownload->m_pTorrent.AddTracker(
					CBTInfo::CBTTracker( pTracker->GetString().c_str() ) );
			}
		}
	}

	return TRUE;
}

void CBTClient::Choke()
{
	Send( CBTPacket::New( BT_PACKET_CHOKE ) );
}

void CBTClient::UnChoke()
{
	Send( CBTPacket::New( BT_PACKET_UNCHOKE ) );
}

void CBTClient::Interested()
{
	Send( CBTPacket::New( BT_PACKET_INTERESTED ) );
}

void CBTClient::NotInterested()
{
	Send( CBTPacket::New( BT_PACKET_NOT_INTERESTED ) );
}

void CBTClient::Request(uint32_t nBlock, uint32_t nOffset, uint32_t nLength)
{
	m_nRequested++;
	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_REQUEST );
	pPacket->WriteLongBE( nBlock );
	pPacket->WriteLongBE( nOffset );
	pPacket->WriteLongBE( nLength );
	Send( pPacket );
}

void CBTClient::Cancel(uint32_t nBlock, uint32_t nOffset, uint32_t nLength)
{
	if ( m_nRequested > 0 ) m_nRequested--;
	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_CANCEL );
	pPacket->WriteLongBE( nBlock );
	pPacket->WriteLongBE( nOffset );
	pPacket->WriteLongBE( nLength );
	Send( pPacket );
}

void CBTClient::Have(uint32_t nBlock)
{
	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_HAVE );
	pPacket->WriteLongBE( nBlock );
	Send( pPacket );
}

void CBTClient::Piece(uint32_t nIndex, uint32_t nOffset, uint32_t nLength, LPCVOID pBuffer)
{
	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_PIECE );
	pPacket->WriteLongBE( nIndex );
	pPacket->WriteLongBE( nOffset );
	pPacket->Write( pBuffer, nLength );
	Send( pPacket );
}
