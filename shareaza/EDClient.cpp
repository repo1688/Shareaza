#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Network.h"
#include "Neighbours.h"
#include "EDNeighbour.h"
#include "EDClient.h"
#include "EDClients.h"
#include "EDPacket.h"
#include "GProfile.h"
#include "HostCache.h"

#include "Library.h"
#include "LibraryFolders.h"
#include "SharedFile.h"
#include "SharedFolder.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransferED2K.h"
#include "UploadTransferED2K.h"

#include "VendorCache.h"
#include "QueryHit.h"
#include "Security.h"
#include "UploadQueues.h"
#include "Schema.h"
#include "XML.h"


//////////////////////////////////////////////////////////////////////
// CEDClient construction

CEDClient::CEDClient()
:	CTransfer				( PROTOCOL_ED2K )
,	m_pEdPrev				( NULL )
,	m_pEdNext				( NULL )
,	m_nClientID				( 0ul )
,	m_nUDP					( 0u )
,	m_nVersion				( 0 )
,	m_bEmule				( FALSE )
,	m_nEmVersion			( 0 )
,	m_nEmCompatible			( 0 )
,	m_nSoftwareVersion		( 0ul )

,	m_bEmAICH				( FALSE )
,	m_bEmUnicode			( FALSE )
,	m_bEmUDPVersion			( FALSE )
,	m_bEmDeflate			( FALSE )
,	m_bEmSecureID			( FALSE )
,	m_bEmSources			( FALSE )
,	m_bEmRequest			( FALSE )
,	m_bEmComments			( FALSE )
,	m_bEmPeerCache			( FALSE )
,	m_bEmBrowse				( FALSE )
,	m_bEmMultiPacket		( FALSE )

,	m_bEmSupportsCaptcha	( FALSE )
,	m_bEmSupportsSourceEx2	( FALSE )
,	m_bEmRequiresCryptLayer	( FALSE )
,	m_bEmRequestsCryptLayer	( FALSE )
,	m_bEmSupportsCryptLayer	( FALSE )
,	m_bEmExtMultiPacket		( FALSE )
,	m_bEmLargeFile			( FALSE )
,	m_nEmKadVersion			( FALSE )

,	m_bLogin				( FALSE )
,	m_nUpSize				( 0ull )
,	m_pDownloadTransfer		( NULL )
,	m_pUploadTransfer		( NULL )
,	m_bCallbackRequested	( false )
,	m_bSeeking				( FALSE )
,	m_nRunExCookie			( 0ull )
,	m_bCommentSent			( FALSE )
,	m_nDirsWaiting			( 0ul )
{
	m_mInput.pLimit		= &Settings.Bandwidth.Request;
	m_mOutput.pLimit	= &Settings.Bandwidth.Request;

	EDClients.Add( this );
}

CEDClient::~CEDClient()
{
	assert( ! IsValid() );
	assert( m_pUploadTransfer == NULL );
	assert( m_pDownloadTransfer == NULL );

	EDClients.Remove( this );
}

uint32_t CEDClient::GetID() const
{
	return CEDPacket::IsLowID( m_nClientID ) ? m_nClientID :
		( Network.IsConnected() ? Network.m_pHost.sin_addr.s_addr : 0 );
}

//////////////////////////////////////////////////////////////////////
// CEDClient outbound connection

BOOL CEDClient::ConnectTo(uint32_t nClientID, uint16_t nClientPort, IN_ADDR* pServerAddress, uint16_t nServerPort, const Hashes::Guid& oGUID)
{
	assert( m_nClientID == 0 );

	m_nClientID = nClientID;
	m_oGUID = oGUID;

	m_pHost.sin_family		= AF_INET;
	m_pHost.sin_addr		= (IN_ADDR&)nClientID;
	m_pHost.sin_port		= htons( nClientPort );

	if ( pServerAddress != NULL && nServerPort != 0 )
	{
		m_pServer.sin_family	= AF_INET;
		m_pServer.sin_addr		= *pServerAddress;
		m_pServer.sin_port		= htons( nServerPort );
	}
	else
	{
		ZeroMemory( &m_pServer, sizeof(m_pServer) );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient equality

BOOL CEDClient::Equals(CEDClient* pClient)
{
	assert( this != NULL );
	assert( pClient != NULL );

	if ( m_oGUID && pClient->m_oGUID ) return m_oGUID == pClient->m_oGUID;

	if ( CEDPacket::IsLowID( m_nClientID ) &&
		 CEDPacket::IsLowID( pClient->m_nClientID ) )
	{
		return	( m_pServer.sin_addr.S_un.S_addr == pClient->m_pServer.sin_addr.S_un.S_addr ) &&
				( m_nClientID == pClient->m_nClientID );
	}

	return m_pHost.sin_addr.S_un.S_addr == pClient->m_pHost.sin_addr.S_un.S_addr;
}

//////////////////////////////////////////////////////////////////////
// CEDClient connect

BOOL CEDClient::Connect()
{
	if ( IsValid() )
		return FALSE;

	if ( EDClients.IsFull( this ) )
	{
		// If this download isn't queued, don't try to start it.
		if ( !m_pDownloadTransfer || m_pDownloadTransfer->m_nState != dtsQueued )
			return FALSE;

		// If we're really overloaded, we may have to drop some queued downloads
		if ( EDClients.IsOverloaded() )
		{
			wprintf( L"ED2K Queued download was dropped due to connection overloading\n" );
			return FALSE;
		}
	}

	if ( CEDPacket::IsLowID( m_nClientID ) )
	{
		if ( !Neighbours.PushDonkey( m_nClientID, m_pServer.sin_addr, htons( m_pServer.sin_port ) ) )
			return FALSE;

		m_tConnected = GetTickCount();
	}
	else
	{
		if ( !CConnection::ConnectTo( &m_pHost ) )
			return FALSE;

		wprintf( L"Initiating eDonkey client connection to %s...\n", m_sAddress.c_str() );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient remove

void CEDClient::Remove()
{
	assert( this != NULL );

	Close();

	DetachUpload();
	DetachDownload();

	Close();

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CEDClient merge

void CEDClient::Merge(CEDClient* pClient)
{
	assert( pClient != NULL );

	if ( pClient->m_pDownloadTransfer != NULL )
	{
		DetachDownload();
		m_pDownloadTransfer = pClient->m_pDownloadTransfer;
		m_pDownloadTransfer->m_pClient = this;

		m_mInput.pLimit = &m_pDownloadTransfer->m_nBandwidth;
		pClient->m_pDownloadTransfer = NULL;
	}

	if ( pClient->m_pUploadTransfer != NULL )
	{
		DetachUpload();
		m_pUploadTransfer = pClient->m_pUploadTransfer;
		m_pUploadTransfer->m_pClient = this;
		m_mOutput.pLimit = &m_pUploadTransfer->m_nBandwidth;
		pClient->m_pUploadTransfer = NULL;
	}

	// Make sure comments values are carried over
	if ( ! m_bCommentSent )		m_bCommentSent = pClient->m_bCommentSent;

	CopyCapabilities( pClient );
}

void CEDClient::CopyCapabilities(CEDClient* pClient)
{
	assert( pClient != NULL );

	// Copy client capabilities. (This should not be necessary)
	if ( ! m_nEmVersion )		m_nEmVersion = pClient->m_nEmVersion;
	if ( ! m_nEmCompatible )	m_nEmCompatible = pClient->m_nEmCompatible;
	if ( ! m_nSoftwareVersion )	m_nSoftwareVersion = pClient->m_nSoftwareVersion;

	if ( ! m_bEmAICH )			m_bEmAICH = pClient->m_bEmAICH;
	if ( ! m_bEmUnicode )		m_bEmUnicode = pClient->m_bEmUnicode;
	if ( ! m_bEmUDPVersion )	m_bEmUDPVersion = pClient->m_bEmUDPVersion;
	if ( ! m_bEmDeflate )		m_bEmDeflate = pClient->m_bEmDeflate;
	if ( ! m_bEmSecureID )		m_bEmSecureID = pClient->m_bEmSecureID;
	if ( ! m_bEmSources )		m_bEmSources = pClient->m_bEmSources;
	if ( ! m_bEmRequest )		m_bEmRequest = pClient->m_bEmRequest;
	if ( ! m_bEmComments )		m_bEmComments = pClient->m_bEmComments;
	if ( ! m_bEmPeerCache )		m_bEmPeerCache = pClient->m_bEmPeerCache;
	if ( ! m_bEmBrowse )		m_bEmBrowse = pClient->m_bEmBrowse;
	if ( ! m_bEmMultiPacket )	m_bEmMultiPacket = pClient->m_bEmMultiPacket;

	if ( ! m_bEmSupportsCaptcha )	m_bEmSupportsCaptcha = pClient->m_bEmSupportsCaptcha;
	if ( ! m_bEmSupportsSourceEx2 )	m_bEmSupportsSourceEx2 = pClient->m_bEmSupportsSourceEx2;
	if ( ! m_bEmRequiresCryptLayer )m_bEmRequiresCryptLayer = pClient->m_bEmRequiresCryptLayer;
	if ( ! m_bEmRequestsCryptLayer )m_bEmRequestsCryptLayer = pClient->m_bEmRequestsCryptLayer;
	if ( ! m_bEmSupportsCryptLayer )m_bEmSupportsCryptLayer = pClient->m_bEmSupportsCryptLayer;
	if ( ! m_bEmExtMultiPacket )	m_bEmExtMultiPacket = pClient->m_bEmExtMultiPacket;
	if ( ! m_bEmLargeFile )			m_bEmLargeFile = pClient->m_bEmLargeFile;
	if ( ! m_nEmKadVersion )		m_nEmKadVersion = pClient->m_nEmKadVersion;
}

//////////////////////////////////////////////////////////////////////
// CEDClient send a packet

void CEDClient::Send(CPacket* pPacket, BOOL bRelease)
{
	if ( pPacket != NULL )
	{
		if ( IsValid() )
		{
			pPacket->SmartDump( &m_pHost, FALSE, TRUE );

			Write( pPacket );
			QueueRun();
		}

		if ( bRelease ) pPacket->Release();
	}
	else if ( IsValid() )
	{
		QueueRun();
	}
}

//////////////////////////////////////////////////////////////////////
// CEDClient attach to existing connection

void CEDClient::AttachTo(CConnection* pConnection)
{
	assert( ! IsValid() );
	CTransfer::AttachTo( pConnection );
	wprintf( L"Incoming connection from %s is an eDonkey client link.\n", m_sAddress.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CEDClient close

void CEDClient::Close(UINT nError)
{
	assert( this != NULL );
	CTransfer::Close( nError );
	m_bConnected = m_bLogin = FALSE;

	if ( ( m_pDownloadTransfer ) && ( m_pDownloadTransfer->m_nState == dtsDownloading ) )
	{
		wprintf( L"Warning: CEDClient::Close() called for downloading client %s\n", m_sAddress.c_str() );
		m_pDownloadTransfer->SetState( dtsNull );
	}
	// if ( ! m_bGUID ) Remove();
}

//////////////////////////////////////////////////////////////////////
// CEDClient transfer coupling

BOOL CEDClient::AttachDownload(CDownloadTransferED2K* pDownload)
{
	if ( m_pDownloadTransfer != NULL ) return FALSE;
	m_pDownloadTransfer = pDownload;

	if ( m_bLogin )
		return m_pDownloadTransfer->OnConnected();
	else if ( ! IsValid() )
		Connect();

	return TRUE;
}

void CEDClient::OnDownloadClose()
{
	CDownloadSource* pExcept = GetSource();
	m_pDownloadTransfer = NULL;
	m_mInput.pLimit = &Settings.Bandwidth.Request;
	SeekNewDownload( pExcept );
}

BOOL CEDClient::SeekNewDownload(CDownloadSource* /*pExcept*/)
{
	// Removed for a while
	return FALSE;

//	if ( m_pDownload != NULL ) return FALSE;
//	if ( m_bSeeking ) return FALSE;
//	m_bSeeking = TRUE;
//	BOOL bSeek = Downloads.OnDonkeyCallback( this, pExcept );
//	m_bSeeking = FALSE;
//	return bSeek;
}

void CEDClient::DetachDownload()
{
	m_bSeeking = TRUE;
	if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->Close( TRI_UNKNOWN );
	assert( m_pDownloadTransfer == NULL );
	m_bSeeking = FALSE;
}

void CEDClient::OnUploadClose()
{
	m_pUploadTransfer = NULL;
	m_mOutput.pLimit = &Settings.Bandwidth.Request;
}

void CEDClient::DetachUpload()
{
	if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->Close();
	assert( m_pUploadTransfer == NULL );
}

//////////////////////////////////////////////////////////////////////
// CEDClient run event

BOOL CEDClient::OnRun()
{
	ASSUME_LOCK( Transfers.m_pSection );

	// CTransfer::OnRun();

	uint32_t tNow = GetTickCount();

	if ( ! m_bConnected )
	{
		if ( tNow - m_tConnected > Settings.Connection.TimeoutConnect )
		{
			wprintf( L"Timed out connecting to eDonkey client %s.\n", m_sAddress.c_str() );
			NotifyDropped();
			Close();
			return FALSE;
		}
	}
	else if ( ! m_bLogin )
	{
		if ( tNow - m_tConnected > Settings.Connection.TimeoutHandshake )
		{
			// Handshake timeout
			wprintf( L"Timed out handshaking with eDonkey client %s.\n", m_sAddress.c_str() );
			NotifyDropped();
			Close();
			return FALSE;
		}
	}
	else
	{
		if ( tNow - m_mInput.tLast > Settings.Connection.TimeoutTraffic &&
			 tNow - m_mOutput.tLast > Settings.Connection.TimeoutTraffic )
		{
			// Don't time out downloading clients.
			if ( ( m_pDownloadTransfer ) && ( m_pDownloadTransfer->m_nState == dtsDownloading ) )
				return TRUE;
			// Connection closed (Inactive)
			wprintf( L"eDonkey client connection to %s was idle, closed.\n", m_sAddress.c_str() );
			Close();
			return FALSE;
		}
	}

	return TRUE;
}

void CEDClient::OnRunEx(uint32_t tNow)
{
	// Already downloading or uploading
	if ( m_pDownloadTransfer || m_pUploadTransfer )
	{
		if ( m_pDownloadTransfer )
			m_pDownloadTransfer->OnRunEx( tNow );
		if ( m_pUploadTransfer )
			m_pUploadTransfer->OnRunEx( tNow );
	}

	// No connections to this client
	else if ( !IsValid() )
	{
		// A callback was requested
		if ( m_bCallbackRequested )
		{
			// Indicate that callback was handled
			m_bCallbackRequested = false;

			// Return if connection was successful
			if ( Connect() )
				return;
		}

		// This client has no valid connections and should be removed.
		Remove();
	}
}

//////////////////////////////////////////////////////////////////////
// CEDClient connection event

BOOL CEDClient::OnConnected()
{
	SendHello( ED2K_C2C_HELLO );
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient connection loss event

void CEDClient::OnDropped()
{
	wprintf( L"eDonkey client connection to %s was closed.\n", m_sAddress.c_str() );
	NotifyDropped();
	Close();
}

void CEDClient::NotifyDropped()
{
	ASSUME_LOCK( Transfers.m_pSection );

	m_bSeeking = TRUE;
	if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnDropped();
	if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->OnDropped();
	if ( CHostBrowser* pBrowser = GetBrowser() ) pBrowser->OnDropped();
	m_bSeeking = FALSE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient write event

BOOL CEDClient::OnWrite()
{
	CTransfer::OnWrite();
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient read event

BOOL CEDClient::OnRead()
{
	BOOL bSuccess = TRUE;

	CTransfer::OnRead();

	CLockedBuffer pInput( GetInput() );

	while ( CEDPacket* pPacket = CEDPacket::ReadBuffer( pInput ) )
	{
		try
		{
			bSuccess = OnPacket( pPacket );
		}
		catch ( const CRazaException& )
		{
			if ( ! m_oGUID ) bSuccess = FALSE;
		}

		pPacket->Release();
		if ( ! bSuccess ) break;
	}

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CEDClient logged in event

BOOL CEDClient::OnLoggedIn()
{
	m_bLogin = TRUE;

	EDClients.Merge( this );

	if ( m_pDownloadTransfer != NULL )
	{
		m_pDownloadTransfer->OnConnected();
	}
	else
	{
		SeekNewDownload();
	}

	if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->OnConnected();

	if ( CHostBrowser* pBrowser = GetBrowser() )
	{
		pBrowser->OnConnected();

		if ( CEDPacket* pPacket = CEDPacket::New( ED2K_C2C_ASKSHAREDDIRS ) )
		{
			Send( pPacket );
		}
	}

	return TRUE;
}

CHostBrowser* CEDClient::GetBrowser() const
{
	return NULL;
}

CDownloadSource* CEDClient::GetSource() const
{
	return m_pDownloadTransfer ? m_pDownloadTransfer->GetSource() : NULL;
}

//////////////////////////////////////////////////////////////////////
// CEDClient packet switch

BOOL CEDClient::OnPacket(CEDPacket* pPacket)
{
	pPacket->SmartDump( &m_pHost, FALSE, FALSE );

	if ( pPacket->m_nEdProtocol == ED2K_PROTOCOL_EDONKEY )
	{
		switch ( pPacket->m_nType )
		{
		// Handshake

		case ED2K_C2C_HELLO:
			if ( pPacket->GetRemaining() ) pPacket->ReadByte();
			return OnHello( pPacket );
		case ED2K_C2C_HELLOANSWER:
			return OnHello( pPacket );

		// Upload

		case ED2K_C2C_FILEREQUEST:
			return OnFileRequest( pPacket );
		case ED2K_C2C_FILESTATUSREQUEST:
			return OnFileStatusRequest( pPacket );
		case ED2K_C2C_HASHSETREQUEST:
			return OnHashsetRequest( pPacket );
		case ED2K_C2C_QUEUEREQUEST:
			return OnQueueRequest( pPacket );
		case ED2K_C2C_QUEUERELEASE:
			if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->OnQueueRelease( pPacket );
			return TRUE;
		case ED2K_C2C_REQUESTPARTS:
			if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->OnRequestParts( pPacket );
			return TRUE;

		// Download

		case ED2K_C2C_FILEREQANSWER:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnFileReqAnswer( pPacket );
			return TRUE;
		case ED2K_C2C_FILENOTFOUND:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnFileNotFound( pPacket );
			return TRUE;
		case ED2K_C2C_FILESTATUS:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnFileStatus( pPacket );
			return TRUE;
		case ED2K_C2C_HASHSETANSWER:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnHashsetAnswer( pPacket );
			return TRUE;
		case ED2K_C2C_QUEUERANK:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnQueueRank( pPacket );
			return TRUE;
		case ED2K_C2C_STARTUPLOAD:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnStartUpload( pPacket );
			return TRUE;
		case ED2K_C2C_FINISHUPLOAD:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnFinishUpload( pPacket );
			return TRUE;
		case ED2K_C2C_SENDINGPART:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnSendingPart( pPacket );
			return TRUE;

		// Browse us
		case ED2K_C2C_ASKSHAREDDIRS:
			return OnAskSharedDirs( pPacket );
		case ED2K_C2C_VIEWSHAREDDIR:
			return OnViewSharedDir( pPacket );

		// Browse remote host
		case ED2K_C2C_ASKSHAREDDIRSANSWER:
			return OnAskSharedDirsAnswer( pPacket );
		case ED2K_C2C_VIEWSHAREDDIRANSWER:
			return OnViewSharedDirAnswer( pPacket );
		case ED2K_C2C_ASKSHAREDDIRSDENIED:
			return OnAskSharedDirsDenied( pPacket );
		}
	}
	else if ( pPacket->m_nEdProtocol == ED2K_PROTOCOL_EMULE )
	{
		switch ( pPacket->m_nType )
		{
		case ED2K_C2C_EMULEINFO:
			return OnEmuleInfo( pPacket );
		case ED2K_C2C_EMULEINFOANSWER:
			return OnEmuleInfo( pPacket );

		case ED2K_C2C_COMPRESSEDPART:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnCompressedPart( pPacket );
			return TRUE;
		case ED2K_C2C_QUEUERANKING:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnRankingInfo( pPacket );
			return TRUE;
		case ED2K_C2C_FILEDESC:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnFileComment( pPacket );
			return TRUE;

		case ED2K_C2C_REQUESTSOURCES:
			return OnSourceRequest( pPacket );
		case ED2K_C2C_ANSWERSOURCES:
			return OnSourceAnswer( pPacket );


		// Extented Upload (64Bit LargeFile support)
		case ED2K_C2C_REQUESTPARTS_I64:
			if ( m_pUploadTransfer != NULL ) m_pUploadTransfer->OnRequestParts64( pPacket );
			return TRUE;

		// Extented Download (64Bit LargeFile support)
		case ED2K_C2C_SENDINGPART_I64:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnSendingPart64( pPacket );
			return TRUE;
		case ED2K_C2C_COMPRESSEDPART_I64:
			if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->OnCompressedPart64( pPacket );
			return TRUE;
		}
	}

	DEBUG_ONLY( pPacket->Debug( ( L"Unrecognised packet type from " + m_sAddress + L"." ).c_str() ) );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient get comments

BOOL CEDClient::SendCommentsPacket(int32_t nRating, const wchar_t* pszComments)
{
	// If we have not sent comments yet, and this client supports comments
	if ( ( ! m_bCommentSent ) && ( m_bEmComments > 0 ) && ( m_bEmule ) )
	{
		// Remove new lines and excess whitespace
		std::wstring strComments = pszComments;
		/* Replace */ for ( size_t rpos = 0; ( rpos = strComments.find(  L'\n', rpos ) ) != std::wstring::npos; ) { strComments.replace( rpos, 1, 1, L' ' ); rpos += 1; };
		/* Replace */ for ( size_t rpos = 0; ( rpos = strComments.find(  L'\r', rpos ) ) != std::wstring::npos; ) { strComments.replace( rpos, 1, 1, L' ' ); rpos += 1; };
		strComments.erase( 0, strComments.find_first_not_of( L" \t\r\n" ) ), strComments.erase( strComments.find_last_not_of( L" \t\r\n" ) + 1 );

		// If there's comments in the library
		if ( ( nRating > 0 ) || ( strComments.length() ) )
		{
			// Create the comments packet
			CEDPacket* pComment = CEDPacket::New( ED2K_C2C_FILEDESC, ED2K_PROTOCOL_EMULE  );
			pComment->WriteByte( (uint8_t)min( nRating, 5 ) );
			pComment->WriteLongEDString( strComments.substr( 0, ED2K_COMMENT_MAX ).c_str(), m_bEmUnicode );

			// Send comments / rating
			wprintf( L"Sending file comments to %s\n", m_sAddress.c_str() );
			m_bCommentSent = TRUE;
			Send( pComment );

			return TRUE;
		}
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient HELLO packet exchange

void CEDClient::SendHello(uint8_t nType)
{
	CEDPacket* pPacket = CEDPacket::New( nType );

	if ( nType == ED2K_C2C_HELLO )
	{
		// Size of user hash
		pPacket->WriteByte( 0x10 );
	}

	CEDNeighbour* pServer = NULL;
	CRazaSingleLock oNetworkLock( &Network.m_pSection );
	if ( oNetworkLock.Lock( 250 ) )
		pServer = Neighbours.GetDonkeyServer();

	// Write user GUID
	Hashes::Guid oGUID = MyProfile.oGUID;
	oGUID[5] = 14;
	oGUID[14] = 111;
	pPacket->Write( oGUID );

	// Write client ID
	pPacket->WriteLongLE( pServer ? pServer->m_nClientID : Network.m_pHost.sin_addr.s_addr );

	// Write port number
	pPacket->WriteShortLE( htons( Network.m_pHost.sin_port ) );

	// Number of Tags
	pPacket->WriteLongLE( 6 );

	// 1 - Nickname
	CEDTag( ED2K_CT_NAME, MyProfile.GetNick().substr( 0,  255  ).c_str() ).Write( pPacket, TRUE );

	// 2 - ED2K version
	CEDTag( ED2K_CT_VERSION, ED2K_VERSION ).Write( pPacket );

	// 3 - UDP Port
	CEDTag( ED2K_CT_UDPPORTS, htons( Network.m_pHost.sin_port ) ).Write( pPacket );

	// 4 - Feature Versions 1
	uint8_t nExtendedRequests = (uint8_t)min ( Settings.eDonkey.ExtendedRequest, (uint32_t)ED2K_VERSION_EXTENDEDREQUEST );
	uint32_t nOpt1 =  ( ( ED2K_VERSION_AICH << 29 ) |					// AICH
					 ( 1 << 28 ) |									// Unicode
					 ( ED2K_VERSION_UDP << 24 ) |					// UDP version
					 ( ED2K_VERSION_COMPRESSION << 20 ) |			// Compression
					 ( ED2K_VERSION_SECUREID << 16 ) |				// Secure ID
					 ( ED2K_VERSION_SOURCEEXCHANGE << 12 ) |		// Source exchange
					 ( nExtendedRequests << 8 ) |					// Extended requests
					 ( ED2K_VERSION_COMMENTS << 4 ) );				// Comments
	CEDTag( ED2K_CT_FEATUREVERSIONS, nOpt1 ).Write( pPacket );

	// 5 - Feature Versions 2
	uint32_t nOpt2 =  ( ( 1 << 11 ) |									// Captcha supported
				     ( Settings.eDonkey.LargeFileSupport << 4 ) );	// LargeFile supported
	CEDTag( ED2K_CT_MOREFEATUREVERSIONS, nOpt2 ).Write( pPacket );

	// 6 - Software Version
	//		Note we're likely to corrupt the beta number, since there's only 3 bits available,
	//		but it's the least important anyway.
	//		Note: Including this stops the remote client sending the eMuleInfo packet.
	uint32_t nVersion = ( ( ( ED2K_CLIENT_ID & 0xFF ) << 24 ) |
					   ( ( theApp.m_nVersion[0] & 0x7F ) << 17 ) |
					   ( ( theApp.m_nVersion[1] & 0x7F ) << 10 ) |
					   ( ( theApp.m_nVersion[2] & 0x07 ) << 7  ) |
					   ( ( theApp.m_nVersion[3] & 0x7F )       ) );
	CEDTag( ED2K_CT_SOFTWAREVERSION, nVersion ).Write( pPacket );

	if ( pServer )
	{
		pPacket->WriteLongLE( pServer->m_pHost.sin_addr.s_addr );
		pPacket->WriteShortLE( htons( pServer->m_pHost.sin_port ) );
	}
	else
	{
		pPacket->WriteLongLE( 0ul );
		pPacket->WriteShortLE( 0ul );
	}

	Send( pPacket );
}

BOOL CEDClient::OnHello(CEDPacket* pPacket)
{
	if ( m_bLogin ) return TRUE;

	if ( pPacket->GetRemaining() < sizeof(GUID) + 6 + 4 + 6 )
	{
		wprintf( L"Error exchanging handshake with eDonkey client %s.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}

	pPacket->Read( m_oGUID );

	m_nClientID			= pPacket->ReadLongLE();
	m_pHost.sin_port	= htons( pPacket->ReadShortLE() );

	uint32_t nCount = pPacket->ReadLongLE();

	while ( nCount-- > 0 && pPacket->GetRemaining() > 0 )
	{
		CEDTag pTag;
		if ( ! pTag.Read( pPacket, TRUE ) )
		{
			wprintf( L"Error exchanging handshake with eDonkey client %s.\n", m_sAddress.c_str() );
			Close();
			return FALSE;
		}
		switch ( pTag.m_nKey )
		{
		case ED2K_CT_NAME:
			if ( pTag.m_nType == ED2K_TAG_STRING ) m_sNick = pTag.m_sValue;
			break;
		case ED2K_CT_PORT:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_pHost.sin_port = htons( (uint16_t)pTag.m_nValue );
			break;
		case ED2K_CT_VERSION:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_nVersion = (uint32_t)pTag.m_nValue;
			break;
		case ED2K_CT_MODVERSION:
			break;
		case ED2K_CT_UDPPORTS:
			if ( pTag.m_nType == ED2K_TAG_INT )	m_nUDP = (uint16_t)(pTag.m_nValue & 0x0000FFFF);
			break;
		case ED2K_CT_FEATUREVERSIONS:
			if ( pTag.m_nType == ED2K_TAG_INT )
			{
				m_bEmule = TRUE;
				m_bEmAICH		= (pTag.m_nValue >> 29) & 0x07;
				m_bEmUnicode	= (pTag.m_nValue >> 28) & 0x01;
				m_bEmUDPVersion	= (pTag.m_nValue >> 24) & 0x0F;
				m_bEmDeflate	= (pTag.m_nValue >> 20) & 0x0F;
				m_bEmSecureID	= (pTag.m_nValue >> 16) & 0x0F;
				m_bEmSources	= (pTag.m_nValue >> 12) & 0x0F;
				m_bEmRequest	= (pTag.m_nValue >> 8 ) & 0x0F;
				m_bEmComments	= (pTag.m_nValue >> 4 ) & 0x0F;
				m_bEmPeerCache	= (pTag.m_nValue >> 3 ) & 0x01;
				m_bEmBrowse		= ! ( ( pTag.m_nValue >> 2 ) & 0x01 );
				m_bEmMultiPacket= (pTag.m_nValue >> 1 ) & 0x01;
			}
			break;
		case ED2K_CT_SOFTWAREVERSION:
			if ( pTag.m_nType == ED2K_TAG_INT )
			{
				m_bEmule = TRUE;
				m_nSoftwareVersion = pTag.m_nValue & 0x00FFFFFF;
				m_nEmCompatible = (int32_t)( pTag.m_nValue >> 24 );
			}
			break;
		case ED2K_CT_MOREFEATUREVERSIONS:
			// This currently holds the KAD version (We aren't interested in that) and Large File support.
			if ( pTag.m_nType == ED2K_TAG_INT )
			{
				m_bEmule = TRUE;
				m_bEmSupportsCaptcha	= (pTag.m_nValue >> 11) & 0x01;
				m_bEmSupportsSourceEx2	= (pTag.m_nValue >> 10) & 0x01;
				m_bEmRequiresCryptLayer	= (pTag.m_nValue >> 9 ) & 0x01;
				m_bEmRequestsCryptLayer	= (pTag.m_nValue >> 8 ) & 0x01;
				m_bEmSupportsCryptLayer	= (pTag.m_nValue >> 7 ) & 0x01;
				// reserved 1
				m_bEmExtMultiPacket		= (pTag.m_nValue >> 5 ) & 0x01;
				m_bEmLargeFile			= (pTag.m_nValue >> 4 ) & 0x01;
				m_nEmKadVersion			= (pTag.m_nValue) & 0x0f;
			}
			break;
		case ED2K_CT_BUDDYIP:
		case ED2K_CT_BUDDYUDP:
		case ED2K_CT_UNKNOWN3:
		case ED2K_CT_EMULECOMPAT_OPTIONS:
			break;
		case ED2K_CT_LAN_PEER:
			// easyMule
			if ( ! m_nEmCompatible ) m_nEmCompatible = 8;
			break;
		case ED2K_CT_SUPPORT_VCNT:
			// easyMule
			if ( ! m_nEmCompatible ) m_nEmCompatible = 8;
			break;
		default:
			if ( _tcsicmp( pTag.m_sKey.c_str(), L"pr" ) == 0 )
			{
				// TODO: Detect eDonkeyHybrid client.
			}
			else
			{
#ifdef _DEBUG
				std::wstring str;
				str = std::format( L"Unrecognised Hello packet opcode 0x{:x}:0x{:x} from {}.", 
					int32_t( pTag.m_nKey ),  int32_t( pTag.m_nType ),  m_sAddress.c_str()  );
				pPacket->Debug( str.c_str() );
#endif // _DEBUG
			}
		}
	}

	if ( pPacket->GetRemaining() < 6 )
	{
		wprintf( L"Error exchanging handshake with eDonkey client %s.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}

	// Read their server IP / port
	m_pServer.sin_addr.S_un.S_addr = pPacket->ReadLongLE();
	m_pServer.sin_port = htons( pPacket->ReadShortLE() );

	// If we are learning new servers from clients
	if ( Settings.eDonkey.LearnNewServersClient )
	{	// Add their server
		HostCache.eDonkey.Add( &m_pServer.sin_addr, htons( m_pServer.sin_port ), &m_pHost.sin_addr );
	}

	// Some clients append additional "stuff" at the end.
	if ( pPacket->GetRemaining() >= 4 )
	{
		// We can use it to ID clients
		uint32_t nValue = pPacket->ReadLongLE();

		// MLdonkey
		if ( nValue == 0x4B444C4D ) m_nEmCompatible = 10;
	}

	// Get client name/version
	DetermineUserAgent();

	// If this was a hello
	if ( pPacket->m_nType == ED2K_C2C_HELLO )
	{
		// If it's an eMule compatible client that has not already sent us extended details
		if ( ( m_bEmule ) && ( ! m_nSoftwareVersion ) )
			SendEmuleInfo( ED2K_C2C_EMULEINFO );	// Send extended hello

		// Send hello answer
		SendHello( ED2K_C2C_HELLOANSWER );
	}

	if ( m_bLogin )
		return TRUE;
	else
		return OnLoggedIn();
}

//////////////////////////////////////////////////////////////////////
// CEDClient EMULE INFO packet exchange

void CEDClient::SendEmuleInfo(uint8_t nType)
{
	CEDPacket* pPacket = CEDPacket::New( nType, ED2K_PROTOCOL_EMULE );

	pPacket->WriteByte( ED2K_CLIENT_ID );	// eMule version
	pPacket->WriteByte( 0x01 );				// eMule protocol

	// Write number of tags
	pPacket->WriteLongLE( Settings.eDonkey.ExtendedRequest ? 7 : 6 );

	// Write tags
	CEDTag( ED2K_ET_COMPATIBLECLIENT, ED2K_CLIENT_ID ).Write( pPacket );
	CEDTag( ED2K_ET_COMPRESSION, ED2K_VERSION_COMPRESSION ).Write( pPacket );
	CEDTag( ED2K_ET_SOURCEEXCHANGE, ED2K_VERSION_SOURCEEXCHANGE ).Write( pPacket );
	CEDTag( ED2K_ET_UDPVER, ED2K_VERSION_UDP ).Write( pPacket );
	CEDTag( ED2K_ET_UDPPORT, htons( Network.m_pHost.sin_port ) ).Write( pPacket );
	CEDTag( ED2K_ET_COMMENTS, ED2K_VERSION_COMMENTS ).Write( pPacket );
	if ( Settings.eDonkey.ExtendedRequest ) CEDTag( ED2K_ET_EXTENDEDREQUEST, Settings.eDonkey.ExtendedRequest ).Write( pPacket );
	Send( pPacket );
}

BOOL CEDClient::OnEmuleInfo(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 5 )
	{
		wprintf( L"Error exchanging handshake with eDonkey client %s.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}

	m_nEmVersion	= pPacket->ReadByte();
	if ( m_nEmVersion == 0x2B ) m_nEmVersion = 0x22;

	uint8_t nProtocol	= pPacket->ReadByte();
	if ( nProtocol != 1 )
		return TRUE;

	// Have to assume capabilities for these versions
	if ( m_nEmVersion > 0x22 && m_nEmVersion < 0x25 ) m_bEmSources = 1;
	if ( m_nEmVersion == 0x24 ) m_bEmComments = 1;

	// Set the client ID to unknown
	m_nEmCompatible = ED2K_CLIENT_UNKNOWN;

	// Read number of tags
	uint32_t nCount = pPacket->ReadLongLE();

	while ( nCount-- > 0 && pPacket->GetRemaining() > 0 )
	{
		CEDTag pTag;

		// Read tag
		if ( ! pTag.Read( pPacket, TRUE ) )
		{
			wprintf( L"Error exchanging handshake with eDonkey client %s.\n", m_sAddress.c_str() );
			Close();
			return FALSE;
		}

		switch ( pTag.m_nKey )
		{
		case ED2K_ET_COMPRESSION:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_bEmDeflate = (BOOL)pTag.m_nValue;
			break;
		case ED2K_ET_UDPPORT:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_nUDP = (uint16_t)pTag.m_nValue;
			break;
		case ED2K_ET_UDPVER:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_bEmUDPVersion = (uint16_t)pTag.m_nValue;
			break;
		case ED2K_ET_SOURCEEXCHANGE:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_bEmSources = (BOOL)pTag.m_nValue;
			break;
		case ED2K_ET_COMMENTS:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_bEmComments = (BOOL)pTag.m_nValue;
			break;
		case ED2K_ET_EXTENDEDREQUEST:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_bEmRequest = (BOOL)pTag.m_nValue;
			break;
		case ED2K_ET_COMPATIBLECLIENT:
			if ( pTag.m_nType == ED2K_TAG_INT ) m_nEmCompatible = (uint32_t)pTag.m_nValue;
			break;
		case ED2K_ET_FEATURES:		// We don't use these
		case ED2K_ET_OS_INFO:
			break;
		case ED2K_CT_MODVERSION:	// Some clients send this here
			if ( m_nEmCompatible == ED2K_CLIENT_UNKNOWN )
				m_nEmCompatible = ED2K_CLIENT_MOD;
			break;
		case ED2K_ET_L2HAC:
			// LowID 2 High ID callback request feature
			//if ( pTag.m_nType == ED2K_TAG_INT ) m_nL2HACTime = (DWORD)pTag.m_nValue;
			break;
		case ED2K_ET_MOD_PLUS:
			// eMule Plus version
			//if ( pTag.m_nType == ED2K_TAG_INT ) m_nPlusVers = (DWORD)pTag.m_nValue;
			break;

#ifdef _DEBUG
		default:
			std::wstring str;
			str = std::format( L"Unrecognised packet opcode 0x{:x}:0x{:x} from {}.", 
				int32_t( pTag.m_nKey ),  int32_t( pTag.m_nType ),  m_sAddress.c_str()  );
			pPacket->Debug( str.c_str() );
#endif // _DEBUG
		}
	}

	m_bEmule = TRUE;

	// Send answer if required
	if ( pPacket->m_nType == ED2K_C2C_EMULEINFO ) SendEmuleInfo( ED2K_C2C_EMULEINFOANSWER );

	// Get client name/version
	DetermineUserAgent();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient client version

//Newer clients send the 24 bit "software version" + client ID
void CEDClient::DetermineUserAgent()
{
	//Newer clients send the 24 bit software version + client ID
	if ( m_nSoftwareVersion )
	{
		// It's eMule compatible
		m_bEmule = TRUE;

		// Determine client from the compatible client byte
		switch ( m_nEmCompatible )
		{
			case 0:
				m_sUserAgent = std::format( L"eMule {}.{}{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
/*
				//This code displays the eMule build number- not currently used
				m_sUserAgent.Format( _T("eMule %i.%i%c (%i)"),
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ), ( ( m_nSoftwareVersion >> 10 ) & 0x7F ),
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a', ( ( m_nSoftwareVersion ) & 0x7F ) );
*/
				break;
			case 1:
				m_sUserAgent = std::format( L"cDonkey {}.{}{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
				break;
			case 2:
				m_sUserAgent = std::format( L"xMule {}.{}{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
				break;
			case 3:
				m_sUserAgent = std::format( L"aMule {}.{}.{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 )  );
				break;
			case 4:		// Shareaza alpha/beta/mod/fork versions
			case 40:	// Shareaza
				if ( m_bEmAICH )
				{
					if ( m_sUserAgent.empty() )								// Banned by Security Rules (Shareaza Leecher Mod)
						m_sUserAgent = std::format( L"eMule mod (4) {}.{}.{}.{}", 	// Their version is always 2.1.1.0 or 2.2.1.0
							( ( m_nSoftwareVersion >> 17 ) &0x7F ),  ( ( m_nSoftwareVersion >> 10 ) &0x7F ), 
							( ( m_nSoftwareVersion >>  7 ) &0x07 ),  ( ( m_nSoftwareVersion ) &0x7F )  );
					break;
				}
				// This is a Shareaza beta build. Note that the 2nd last number (Beta build #) may be
				// truncated, since it's only 3 bits.
				m_sUserAgent = std::format( L"Shareaza {}.{}.{}.{}", 
					( ( m_nSoftwareVersion >> 17 ) &0x7F ),  ( ( m_nSoftwareVersion >> 10 ) &0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) &0x07 ),  ( ( m_nSoftwareVersion ) &0x7F )  );
				break;
			case 5:
				m_sUserAgent = std::format( L"ePlus {}.{}{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
				break;
			case 8:
				m_sUserAgent += std::format( L"easyMule {}.{}{}",
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ), ( ( m_nSoftwareVersion >> 10 ) & 0x7F ),
					(wchar_t)( ( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + L'a' ) );
				break;
			case 10:
				m_sUserAgent = std::format( L"MLdonkey {}.{}.{}", 
					( ( m_nSoftwareVersion >> 17 ) &0x7F ),  ( ( m_nSoftwareVersion >> 10 ) &0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) &0x07 )  );

				if ( ( ( m_nSoftwareVersion ) &0x7F ) > 0 )
					m_sUserAgent += std::format( L".{}", ( ( m_nSoftwareVersion ) &0x7F ) );
				break;
			case 20:
				m_sUserAgent = std::format( L"Lphant {}.{}{}", 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
				break;
			case 80:		// Envy (and PeerProject)
				//Note- 2nd last number (Beta build #) may be truncated, since it's only 3 bits.
				m_sUserAgent = std::format( L"Envy {}.{}.{}.{}", 
					( ( m_nSoftwareVersion >> 17 ) &0x7F ),  ( ( m_nSoftwareVersion >> 10 ) &0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) &0x07 ),  ( ( m_nSoftwareVersion ) &0x7F )  );
				break;
			case 203:		// ShareazaPlus with RazaCB core
				//Note- 2nd last number (Beta build #) may be truncated, since it's only 3 bits.
				m_sUserAgent = std::format( L"ShareazaPlus {}.{}.{}.{}", 
					( ( m_nSoftwareVersion >> 17 ) &0x7F ),  ( ( m_nSoftwareVersion >> 10 ) &0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) &0x07 ),  ( ( m_nSoftwareVersion ) &0x7F )  );
				break;
			default:	// (Sent a compatible client ID, but we don't recognize it)
				m_sUserAgent = std::format( L"eMule/c ({}) {}.{}{}",  m_nEmCompatible, 
					( ( m_nSoftwareVersion >> 17 ) & 0x7F ),  ( ( m_nSoftwareVersion >> 10 ) & 0x7F ), 
					( ( m_nSoftwareVersion >>  7 ) & 0x07 ) + 'a'  );
				break;
		}
	}
	else
	{
		//This is the older style of IDing a client
		if ( m_oGUID[5] == 13 && m_oGUID[14] == 110 )
			m_bEmule = TRUE;
		else if ( m_oGUID[5] == 14 && m_oGUID[14] == 111 )
			m_bEmule = TRUE;

		if ( m_nEmVersion == 0 )
			m_nEmVersion = m_nVersion;

		if ( m_bEmule )
		{
			switch ( m_nEmCompatible )
			{
				case 0:
					m_sUserAgent = std::format( L"eMule v0.{}{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 1:
					m_sUserAgent = std::format( L"cDonkey v{}.{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 2:
					m_sUserAgent = std::format( L"xMule v0.{}{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 3:
					m_sUserAgent = std::format( L"aMule v0.{}{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 4:		// Shareaza alpha/beta/mod/fork versions
				case 40:	// Shareaza
					if ( m_bEmAICH )
					{
						if ( m_sUserAgent.empty() )
							m_sUserAgent = std::format( L"eMule mod (4) v{}",  m_nEmVersion  );
						break;
					}
					m_sUserAgent = L"Shareaza";
					break;
				case 10:
					m_sUserAgent = std::format( L"MLdonkey v0.{}{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 20:
					m_sUserAgent = std::format( L"Lphant v0.{}{}",  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
				case 80:		// PeerProject
					m_sUserAgent = L"PeerProject";
					break;
				case 203:		// ShareazaPlus with RazaCB core
					m_sUserAgent = L"ShareazaPlus";
					break;
				case ED2K_CLIENT_MOD:		// (Did not send a compatible client ID, but did send a MOD tag)
					m_sUserAgent = std::format( L"eMule mod v{}",  m_nEmVersion  );
					break;
				case ED2K_CLIENT_UNKNOWN:	// (Did not send a compatible client ID)
					if ( _tcsistr( m_sNick.c_str(), L"www.pruna.com" ) )	// ToDO: We need a better way to recognize pruna
						m_sUserAgent = std::format( L"Pruna v{}",  m_nEmVersion  );
					else
						m_sUserAgent = std::format( L"Unidentified v{}",  m_nEmVersion  );
					break;
				default:					// (Sent a compatible client ID, but we don't recognize it)
					m_sUserAgent = std::format( L"eMule/c ({}) v0.{}{}",  m_nEmCompatible,  m_nEmVersion >> 4,  m_nEmVersion & 15  );
					break;
			}
		}
		else if ( m_oGUID[5] == 'M' && m_oGUID[14] == 'L' )
		{
			m_sUserAgent = std::format( L"MLdonkey v{}",  m_nVersion  );
		}
		else
		{
			m_sUserAgent = L"eDonkeyHybrid ";

			if ( m_nVersion >= 20000 )		// Unknown
				m_sUserAgent += std::format( L"{}", m_nVersion );
			else if ( m_nVersion >= 10100 )	// eDonkey from versions 1.1.0 to latest version
			{
				std::wstring strVersion;
				strVersion = std::format( L"{}",  m_nVersion  );
				m_sUserAgent += std::format( L"v{}.{}.{}", strVersion[0], strVersion[2], strVersion[4] );
			}
			else if ( m_nVersion >= 1100 )	// Unknown
				m_sUserAgent += std::format( L"{}", m_nVersion );
			else if ( m_nVersion >= 1025 )	// eDonkey 0.xx
				m_sUserAgent += std::format( L"v0.{}", m_nVersion - 1000 );
			else if ( m_nVersion >= 1000 )	// eDonkey 1.0.x
				m_sUserAgent += std::format( L"v1.0.{}", m_nVersion - 1000 );
			else if ( m_nVersion > 0 )		// Probably the first edonkey versions
				m_sUserAgent = std::format( L"eDonkey v{}",  m_nVersion  );
			else							// It shouldn't happen
				m_sUserAgent = L"Unidentified eDonkey";
		}
	}

	//Client allows G2 browse, etc
	m_bClientExtended = VendorCache.IsExtended( m_sUserAgent.c_str() );
	if ( m_pUploadTransfer ) m_pUploadTransfer->m_bClientExtended = m_bClientExtended;
	if ( CDownloadSource* pSource = GetSource() ) pSource->m_bClientExtended = m_bClientExtended;
}

//////////////////////////////////////////////////////////////////////
// CEDClient FILE REQUEST handler

BOOL CEDClient::OnFileRequest(CEDPacket* pPacket)
{
	int32_t nRating;
	std::wstring strComments;

	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	CEDPacket* pReply = CEDPacket::New( ED2K_C2C_FILEREQANSWER );

	pPacket->Read( m_oUpED2K );
	pReply->Write( m_oUpED2K );

	// Extra security check (Shouldn't be needed, but there have been reports of glitches)
	if ( Security.IsDenied( &m_pHost.sin_addr ) )
	{
		pReply->m_nType = ED2K_C2C_FILENOTFOUND;
		Send( pReply );
		wprintf( L"Security manager denied connection from %s.\n", m_sAddress.c_str() );
		return TRUE;
	}

	if ( Security.IsClientBanned( m_sUserAgent ) )
	{
		pReply->m_nType = ED2K_C2C_FILENOTFOUND;
		Send( pReply );
		std::wstring sComment;
		sComment = std::format( L"Client {{}} has a prohibited user agent \"{{}}\", banning.", m_sAddress.c_str(), m_sUserAgent.c_str() );
		Security.Ban( &m_pHost.sin_addr, ban2Hours, FALSE, sComment.c_str() );
		wprintf( L"Client %s has a prohibited user agent \"%s\", banning.\n", m_sAddress.c_str(), m_sUserAgent.c_str() );
		return TRUE;
	}

	CRazaSingleLock oLock( &Library.m_pSection );
	if ( oLock.Lock( 1000 ) )
	{
		CLibraryFile* pFile = LibraryMaps.LookupFileByED2K( m_oUpED2K, TRUE, TRUE );
		if ( ( pFile ) && ( UploadQueues.CanUpload( PROTOCOL_ED2K, pFile, TRUE ) ) )
		{
			if ( Settings.eDonkey.EnableToday || !Settings.Connection.RequireForTransfers )
			{
				// Create the reply packet
				pReply->WriteEDString( pFile->m_sName.c_str(), m_bEmUnicode );
				// Get the comments/rating data
				nRating = pFile->m_nRating;
				strComments = pFile->m_sComments;
				oLock.Unlock();

				// Send reply
				Send( pReply );
				// Send comments / rating (if required)
				SendCommentsPacket( nRating, strComments.c_str() );
			}
			else
			{
				oLock.Unlock();

				pReply->m_nType = ED2K_C2C_FILENOTFOUND;
				Send( pReply );
			}
			return TRUE;
		}
		oLock.Unlock();
	}

	if ( CDownload* pDownload = Downloads.FindByED2K( m_oUpED2K, TRUE ) )
	{
		pReply->WriteEDString( pDownload->m_sName.c_str(), m_bEmUnicode );
		Send( pReply );
		return TRUE;
	}

	pReply->m_nType = ED2K_C2C_FILENOTFOUND;
	Send( pReply );

	wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_oUpED2K.toUrn().c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient file status request

BOOL CEDClient::OnFileStatusRequest(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	CEDPacket* pReply = CEDPacket::New( ED2K_C2C_FILESTATUS );

	pPacket->Read( m_oUpED2K );
	pReply->Write( m_oUpED2K );

	BOOL bOk = FALSE;

	{
		CRazaSingleLock oLock( &Library.m_pSection, FALSE );
		if ( oLock.Lock( 1000 ) )
		{
			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByED2K( m_oUpED2K, TRUE, TRUE ) )
			{
				pReply->WriteShortLE( 0 );
				pReply->WriteByte( 0 );

				m_nUpSize = pFile->GetSize();
				if ( ! CEDPacket::IsLowID( m_nClientID ) )
					pFile->AddAlternateSource( GetSourceURL().c_str() );

				bOk = TRUE;
			}
		}
	}

	if ( ! bOk )
	{
		if ( CDownload* pDownload = Downloads.FindByED2K( m_oUpED2K, TRUE ) )
		{
			WritePartStatus( pReply, pDownload );
			m_nUpSize = pDownload->m_nSize;

			if ( ! pDownload->IsMoving() && ! pDownload->IsCompleted() )
				pDownload->AddSourceED2K( m_nClientID, htons( m_pHost.sin_port ), m_pServer.sin_addr.S_un.S_addr, htons( m_pServer.sin_port ), m_oGUID );

			bOk = TRUE;
		}
	}

	if ( ! bOk )
	{
		pReply->m_nType = ED2K_C2C_FILENOTFOUND;
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_oUpED2K.toUrn().c_str() );
		m_oUpED2K.clear();
	}

	Send( pReply );
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient hash set request

BOOL CEDClient::OnHashsetRequest(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	Hashes::Ed2kHash oHash;
	pPacket->Read( oHash );

	const CED2K* pHashset = NULL;
	BOOL bDelete = FALSE;
	std::wstring strName;

	{
		CRazaSingleLock oLock( &Library.m_pSection, FALSE );
		if ( oLock.Lock( 1000 ) )
		{
			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByED2K( oHash, TRUE, TRUE ) )
			{
				strName		= pFile->m_sName;
				pHashset	= pFile->GetED2K();
				bDelete		= TRUE;
			}
		}
	}

	if ( pHashset == NULL )
	{
		if ( const CDownload* pDownload = Downloads.FindByED2K( oHash, TRUE ) )
		{
			pHashset = pDownload->GetHashset();
			strName = pDownload->m_sName;
		}
	}

	if ( pHashset != NULL )
	{
		CEDPacket* pReply = CEDPacket::New( ED2K_C2C_HASHSETANSWER );
		pReply->Write( oHash );
		int32_t nBlocks = pHashset->GetBlockCount();
		if ( nBlocks <= 1 ) nBlocks = 0;
		pReply->WriteShortLE( (uint16_t)nBlocks );
		// ToDo: make this nicer
		pReply->Write( pHashset->GetRawPtr(), Hashes::Ed2kHash::byteCount * nBlocks );
		if ( bDelete ) delete pHashset;
		Send( pReply );

		wprintf( L"Sending eDonkey hashset for \"%s\" to %s...\n", strName.c_str(), m_sAddress.c_str() );
	}
	else
	{
		CEDPacket* pReply = CEDPacket::New( ED2K_C2C_FILENOTFOUND );
		pReply->Write( oHash );
		Send( pReply );

		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), oHash.toUrn().c_str() );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient queue request

BOOL CEDClient::OnQueueRequest(CEDPacket* /*pPacket*/)
{
	if ( !m_oUpED2K  )
	{
		// MESSAGE: File not requested yet
		return TRUE;
	}

	if ( m_pUploadTransfer != NULL && validAndUnequal( m_pUploadTransfer->m_oED2K, m_oUpED2K ) )
		DetachUpload();

	if ( m_pUploadTransfer == NULL )
		m_pUploadTransfer = new CUploadTransferED2K( this );

	m_pUploadTransfer->Request( m_oUpED2K );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient shared dirs request

BOOL CEDClient::OnAskSharedDirs(CEDPacket* /*pPacket*/)
{
	if ( Settings.Community.ServeFiles )
	{
		CRazaSingleLock oLock( &Library.m_pSection );
		if ( oLock.Lock( 1000 ) )
		{
			CListCompat< std::wstring > oFolderPath;
			CListCompat< CLibraryFolder* > oFolders;
			for ( POSITION pos = LibraryFolders.GetFolderIterator() ; pos ; )
			{
				oFolders.push_back( LibraryFolders.GetNextFolder( pos ) );
			}
			while ( ! oFolders.empty() )
			{
				CLibraryFolder* pFolder = oFolders.front();
				oFolders.pop_front();

				if ( pFolder->IsShared() )
				{
					oFolderPath.push_back( pFolder->GetRelativeName() );
				}

				for ( POSITION pos = pFolder->GetFolderIterator(); pos ; )
				{
					oFolders.push_back( pFolder->GetNextFolder( pos ) );
				}
			}
			oLock.Unlock();

			if ( CEDPacket* pReply = CEDPacket::New( ED2K_C2C_ASKSHAREDDIRSANSWER ) )
			{
				pReply->WriteLongLE( (uint32_t)oFolderPath.size() );

				for ( POSITION pos = oFolderPath.GetHeadPosition(); pos ; )
				{
					std::wstring sPath = oFolderPath.GetNext( pos );
					pReply->WriteEDString( sPath.c_str(), m_bEmUnicode );
				}

				Send( pReply );

				return TRUE;
			}
		}
	}

	if ( CEDPacket* pReply = CEDPacket::New( ED2K_C2C_ASKSHAREDDIRSDENIED ) )
	{
		Send( pReply );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient dir browse request

BOOL CEDClient::OnViewSharedDir(CEDPacket* pPacket)
{
	std::wstring sDir = pPacket->ReadEDString( m_bEmUnicode );

	if ( Settings.Community.ServeFiles )
	{
		CRazaSingleLock oLock( &Library.m_pSection );
		if ( oLock.Lock( 1000 ) )
		{
			CLibraryFolder* pFolder = LibraryFolders.GetFolderByName( sDir.c_str() );
			if ( pFolder && pFolder->IsShared() )
			{
				// Count files
				uint32_t nCount = 0;
				for ( POSITION pos = pFolder->GetFileIterator(); pos; )
				{
					CLibraryFile* pFile = pFolder->GetNextFile( pos );

					if ( ! pFile->IsShared() )
						continue;

					nCount++;
				}

				if ( CEDPacket* pReply = CEDPacket::New( ED2K_C2C_VIEWSHAREDDIRANSWER ) )
				{
					// Original dir name
					pReply->WriteEDString( sDir.c_str(), m_bEmUnicode );

					// Number of files
					pReply->WriteLongLE( nCount );

					for ( POSITION pos = pFolder->GetFileIterator(); pos && nCount; )
					{
						CLibraryFile* pFile = pFolder->GetNextFile( pos );

						if ( ! pFile->IsShared() )
							continue;

						--nCount;

						pReply->WriteFile( pFile, pFile->GetSize(), this );
					}

					oLock.Unlock();

					Send( pReply );

					return TRUE;
				}
			}
		}
	}

	if ( CEDPacket* pReply = CEDPacket::New( ED2K_C2C_ASKSHAREDDIRSDENIED ) )
	{
		Send( pReply );
	}

	return TRUE;
}

BOOL CEDClient::OnAskSharedDirsAnswer(CEDPacket* pPacket)
{
	if ( CHostBrowser* pBrowser = GetBrowser() )
	{
		pBrowser->OnHeadersComplete();
	}

	if ( pPacket->GetRemaining() >= 4 )
	{
		// Read number of directories
		uint32_t nCount = pPacket->ReadLongLE();

		for ( uint32_t i = 0; i < nCount; i++ )
		{
			if ( pPacket->GetRemaining() < 2 )
				break;

			// Read directory name
			std::wstring sDir = pPacket->ReadEDString( m_bEmUnicode );

			TRACE( "Folder: %ls\n", sDir.c_str() );

			// Request directory content
			if ( CEDPacket* pReply = CEDPacket::New( ED2K_C2C_VIEWSHAREDDIR ) )
			{
				pReply->WriteEDString( sDir.c_str(), m_bEmUnicode );

				Send( pReply );

				m_nDirsWaiting ++;
			}
		}
	}

	return TRUE;
}

BOOL CEDClient::OnViewSharedDirAnswer(CEDPacket* pPacket)
{
	if ( CHostBrowser* pBrowser = GetBrowser() )
	{
		pBrowser->m_nState = CHostBrowser::hbsContent;
	}

	CQueryHit* pHits = NULL;

	if ( pPacket->GetRemaining() >= 2 )
	{
		// Read original directory name
//		CString sDir = pPacket->ReadEDString( m_bEmUnicode );

		if ( pPacket->GetRemaining() >= 4 )
		{
			// Read number of files
			uint32_t nCount = pPacket->ReadLongLE();

			for ( uint32_t i = 0; i < nCount; i++ )
			{
				if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount + 4 + 2 + 4 )
					break;

				CQueryHit* pHit = new CQueryHit( PROTOCOL_ED2K );

				pHit->m_bBrowseHost = TRUE;
				pHit->m_pVendor = VendorCache.Lookup( L"ED2K" );
				if ( ! pHit->m_pVendor ) pHit->m_pVendor = VendorCache.m_pNull;

				pHit->ReadEDPacket( pPacket, &m_pServer, m_bEmUnicode );

				pHit->m_pAddress = m_pHost.sin_addr;
				pHit->m_nPort = ntohs( m_pHost.sin_port );

				pHit->Resolve();

				pHit->m_pNext = pHits;
				pHits = pHit;
			}
		}
	}

	if ( pHits )
	{
		if ( CHostBrowser* pBrowser = GetBrowser() )
		{
			pBrowser->OnQueryHits( pHits );
		}
		else
		{
			Network.OnQueryHits( pHits );
		}
	}

	assert( m_nDirsWaiting );
	if ( --m_nDirsWaiting == 0 )
	{
		// Browse complete
		if ( CHostBrowser* pBrowser = GetBrowser() )
		{
			pBrowser->Stop();
		}
	}

	return TRUE;
}

BOOL CEDClient::OnAskSharedDirsDenied(CEDPacket* /*pPacket*/)
{
	// Access denied
	if ( CHostBrowser* pBrowser = GetBrowser() )
	{
		pBrowser->Stop();
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient source request

BOOL CEDClient::OnSourceRequest(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	Hashes::Ed2kHash oHash;
	pPacket->Read( oHash );

	CEDPacket* pReply = CEDPacket::New( ED2K_C2C_ANSWERSOURCES, ED2K_PROTOCOL_EMULE );
	int32_t nCount = 0;

	if ( CDownload* pDownload = Downloads.FindByED2K( oHash, TRUE ))
	{
		for ( POSITION posSource = pDownload->GetIterator(); posSource ; )
		{
			CDownloadSource* pSource = pDownload->GetNext( posSource );

			if ( pSource->m_nProtocol == PROTOCOL_ED2K && pSource->m_bReadContent )
			{
				pReply->WriteLongLE( pSource->m_pAddress.S_un.S_addr );
				pReply->WriteShortLE( pSource->m_nPort );
				pReply->WriteLongLE( pSource->m_pServerAddress.S_un.S_addr );
				pReply->WriteShortLE( (uint16_t)pSource->m_nServerPort );
				if ( m_bEmSources >= 2 ) pReply->Write( pSource->m_oGUID );
				nCount++;
			}
		}
	}

	if ( pReply->m_nLength > 0 )
	{
		uint8_t* pStart = pReply->WriteGetPointer( Hashes::Ed2kHash::byteCount + 2, 0 );

		if ( pStart == NULL )
		{
			pReply->Release();
			return TRUE;
		}

		*reinterpret_cast< Hashes::Ed2kHash::RawStorage* >( pStart )
			= oHash.storage();
		pStart += Hashes::Ed2kHash::byteCount;
		*(uint16_t*)pStart = uint16_t( nCount );
		Send( pReply, FALSE );
	}

	pReply->Release();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient source answer

BOOL CEDClient::OnSourceAnswer(CEDPacket* pPacket)
{
	if ( Settings.Library.SourceMesh == FALSE ) return TRUE;

	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount + 2 )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	Hashes::Ed2kHash oHash;
	pPacket->Read( oHash );
	uint32_t nCount = pPacket->ReadShortLE();

	if ( pPacket->GetRemaining() < nCount * ( ( m_bEmSources >= 2 ) ? 12u + 16u : 12u ) )
	{
		wprintf( L"Received a malformatted eDonkey packet from %s (id=%x).\n", m_sAddress.c_str(), pPacket->m_nType );
		return TRUE;
	}

	if ( CDownload* pDownload = Downloads.FindByED2K( oHash ))
	{
		// Don't bother adding sources if this download has finished
		if ( pDownload->IsMoving() || pDownload->IsCompleted() )
			return TRUE;

		while ( nCount-- > 0 )
		{
			uint32_t nClientID		= pPacket->ReadLongLE();
			uint16_t nClientPort	= pPacket->ReadShortLE();
			uint32_t nServerIP		= pPacket->ReadLongLE();
			uint16_t nServerPort	= pPacket->ReadShortLE();

			Hashes::Guid oGUID;
			if ( m_bEmSources >= 2 ) pPacket->Read( oGUID );
			pDownload->AddSourceED2K( nClientID, nClientPort, nServerIP, nServerPort, oGUID );
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CEDClient source URL utility

std::wstring CEDClient::GetSourceURL()
{
	assert( bool( m_oGUID ) );
	assert( m_oUpED2K );

	std::wstring str;

	if ( CEDPacket::IsLowID( m_nClientID ) )
	{
		str = std::format( L"ed2kftp://{}@{}:{}/{}/{}/", 
			m_nClientID, 
			WideFromAscii( inet_ntoa( m_pHost.sin_addr  ) ).c_str(), 
			htons( m_pHost.sin_port ), 
			m_oUpED2K.toString().c_str(),  m_nUpSize  );
	}
	else
	{
		str = std::format( L"ed2kftp://{}:{}/{}/{}/", 
			WideFromAscii( inet_ntoa( m_pHost.sin_addr  ) ).c_str(), 
			htons( m_pHost.sin_port ), 
			m_oUpED2K.toString().c_str(),  m_nUpSize  );
	}

	return str;
}

//////////////////////////////////////////////////////////////////////
// CEDClient part status utility

void CEDClient::WritePartStatus(CEDPacket* pPacket, CDownload* pDownload)
{
	bool bNullBlock = ( pDownload->m_nSize % ED2K_PART_SIZE == 0 && pDownload->m_nSize );
	QWORD nParts = ( pDownload->m_nSize + ED2K_PART_SIZE - 1 ) / ED2K_PART_SIZE;

	if ( bNullBlock )
		nParts++;

	pPacket->WriteShortLE( (uint16_t)nParts );

	if ( pDownload->IsHashsetSet() && pDownload->m_nHashsetBlock == nParts )
	{
		for ( QWORD nPart = 0 ; nPart < nParts ; )
		{
			uint8_t nByte = 0;

			for ( uint32_t nBit = 0 ; nBit < 8 && nPart < nParts ; nBit++, nPart++ )
			{
				if ( pDownload->m_pHashsetBlock[ nPart ] == TRI_TRUE )
				{
					nByte |= ( 1 << nBit );
				}
			}

			pPacket->WriteByte( nByte );
		}
	}
	else
	{
		for ( QWORD nPart = 0 ; nPart < nParts ; )
		{
			uint8_t nByte = 0;

			for ( uint32_t nBit = 0 ; nBit < 8 && nPart < nParts ; nBit++, nPart++ )
			{
				QWORD nOffset = nPart * ED2K_PART_SIZE;
				QWORD nLength = min( (QWORD)ED2K_PART_SIZE, pDownload->m_nSize - nOffset );

				if ( pDownload->IsRangeUseful( nOffset, nLength ) == FALSE )
				{
					nByte |= ( 1 << nBit );
				}
			}

			pPacket->WriteByte( nByte );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CEDClient UDP packet handlers

BOOL CEDClient::OnUdpReask(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount ) return FALSE;
	if ( !m_oUpED2K || m_pUploadTransfer == NULL ) return FALSE;

	Hashes::Ed2kHash oED2K;
	pPacket->Read( oED2K );
	if ( validAndUnequal( oED2K, m_oUpED2K ) ) return FALSE;

	return m_pUploadTransfer->OnReask();
}

BOOL CEDClient::OnUdpReaskAck(CEDPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 2 ) return FALSE;
	if ( m_pDownloadTransfer == NULL ) return FALSE;

	int32_t nRank = pPacket->ReadShortLE();
	m_pDownloadTransfer->SetQueueRank( nRank );

	return TRUE;
}

BOOL CEDClient::OnUdpQueueFull(CEDPacket* /*pPacket*/)
{
	if ( m_pDownloadTransfer != NULL )
	{
		if ( CDownloadSource* pSource = GetSource() ) pSource->m_tAttempt = GetTickCount() + Settings.eDonkey.ReAskTime * 1000;
		m_pDownloadTransfer->Close( TRI_UNKNOWN );
	}

	return TRUE;
}

BOOL CEDClient::OnUdpFileNotFound(CEDPacket* /*pPacket*/)
{
	if ( m_pDownloadTransfer != NULL ) m_pDownloadTransfer->Close( TRI_FALSE );
	return TRUE;
}
