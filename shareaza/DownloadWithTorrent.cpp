#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTClient.h"
#include "BTPacket.h"
#include "DownloadGroups.h"
#include "DownloadSource.h"
#include "DownloadTransferBT.h"
#include "DownloadWithTorrent.h"
#include "Downloads.h"
#include "FragmentedFile.h"
#include "GProfile.h"
#include "HostCache.h"
#include "Library.h"
#include "LibraryFolders.h"
#include "Network.h"
#include "UploadTransferBT.h"
#include "Uploads.h"
#include <tinyxml2.h>
#include "ValueConv.h"


//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent construction

CDownloadWithTorrent::CDownloadWithTorrent() :
	m_bTorrentRequested		( FALSE )
,	m_bTorrentStarted		( FALSE )
,	m_tTorrentTracker		( 0 )
,	m_nTorrentUploaded		( 0 )
,	m_nTorrentDownloaded	( 0 )
,	m_bTorrentEndgame		( false )
,	m_bTorrentTrackerError	( FALSE )

,	m_nTorrentBlock			( 0 )
,	m_pTorrentBlock			( NULL )
,	m_nTorrentSize			( 0 )
,	m_nTorrentSuccess		( 0 )
,	m_bSeeding				( FALSE )
,	m_bZerosBlocksChecked	( false )

,	m_tTorrentChoke			( 0 )
,	m_tTorrentSources		( 0 )
,	m_tTorrentSourcesDHT	( 0 )
{
	// Generate random Key value
	for ( int32_t nChar = 1 ; nChar < 6 ; nChar++ )
	{
		m_sKey += GenerateCharacter();
	}
}

CDownloadWithTorrent::~CDownloadWithTorrent()
{
	if ( m_bTorrentRequested )
		SendStopped();

	m_pPeerID.clear();

	CloseTorrentUploads();

	delete [] m_pTorrentBlock;
}

bool CDownloadWithTorrent::IsSeeding() const
{
	return m_bSeeding != 0;
}

bool CDownloadWithTorrent::IsTorrent() const
{
	return m_pTorrent.IsAvailable();
}

bool CDownloadWithTorrent::IsSingleFileTorrent() const
{
	return IsTorrent() && ( m_pTorrent.GetCount() == 1 );
}

wchar_t CDownloadWithTorrent::GenerateCharacter() const
{
	switch ( GetRandomNum( 0, 2 ) )
	{
	case 0:
		return static_cast< wchar_t >( 'a' + ( GetRandomNum( 0, 25 ) ) );
	case 1:
		return static_cast< wchar_t >( 'A' + ( GetRandomNum( 0, 25 ) ) );
	default:
		return static_cast< wchar_t >( '0' + ( GetRandomNum( 0, 9 ) ) );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent serialize


//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent submit data

BOOL CDownloadWithTorrent::SubmitData(QWORD nOffset, LPBYTE pData, QWORD nLength)
{
	if ( IsTorrentSet() )
	{
		CRazaSingleLock oLock( &Transfers.m_pSection );
		if ( oLock.Lock( 250 ) )
		{
			for ( CDownloadTransfer* pTransfer = GetFirstTransfer() ; pTransfer ; pTransfer = pTransfer->m_pDlNext )
			{
				if ( pTransfer->m_nProtocol == PROTOCOL_BT )
					pTransfer->UnrequestRange( nOffset, nLength );
			}
		}
	}

	return CDownloadWithFile::SubmitData( nOffset, pData, nLength );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent set torrent

BOOL CDownloadWithTorrent::SetTorrent(const CBTInfo* pTorrent)
{
	ASSUME_LOCK( Transfers.m_pSection );

	if ( IsMoving() || IsCompleted() )
		return FALSE;

	if ( pTorrent )
	{
		if ( ! pTorrent->IsAvailable() )
			// Something wrong
			return FALSE;

		m_pTorrent = *pTorrent;
	}

	if ( m_nSize != SIZE_UNKNOWN && // Single file download
		 m_pTorrent.IsAvailableInfo() && ( m_pTorrent.m_nSize == SIZE_UNKNOWN || m_pTorrent.m_nSize != m_nSize ) )
		return FALSE;

	if ( m_bBTHTrusted && validAndUnequal( m_oBTH, m_pTorrent.m_oBTH ) )
		return FALSE;

	if ( m_bTigerTrusted && validAndUnequal( m_oTiger, m_pTorrent.m_oTiger ) )
		return FALSE;

	if ( m_bSHA1Trusted && validAndUnequal( m_oSHA1, m_pTorrent.m_oSHA1 ) )
		return FALSE;

	if ( m_bED2KTrusted && validAndUnequal( m_oED2K, m_pTorrent.m_oED2K ) )
		return FALSE;

	if ( m_bMD5Trusted && validAndUnequal( m_oMD5, m_pTorrent.m_oMD5 ) )
		return FALSE;

	if ( m_pTorrent.m_nSize != SIZE_UNKNOWN )
	{
		m_nSize = m_pTorrent.m_nSize;
	}

	if ( m_pTorrent.m_nBitrate )
	{
		m_nBitrate = m_pTorrent.m_nBitrate;
	}

	if ( m_pTorrent.m_oTiger )
	{
		m_oTiger = m_pTorrent.m_oTiger;
		m_bTigerTrusted = true;
	}

	if ( m_pTorrent.m_oSHA1 )
	{
		m_oSHA1 = m_pTorrent.m_oSHA1;
		m_bSHA1Trusted = true;
	}

	if ( m_pTorrent.m_oED2K )
	{
		m_oED2K = m_pTorrent.m_oED2K;
		m_bED2KTrusted = true;
	}

	if ( m_pTorrent.m_oMD5 )
	{
		m_oMD5 = m_pTorrent.m_oMD5;
		m_bMD5Trusted = true;
	}

	if ( m_pTorrent.m_oBTH )
	{
		m_oBTH = m_pTorrent.m_oBTH;
		m_bBTHTrusted = true;
	}

	if ( m_pTorrent.m_sName.length() )
	{
		Rename( m_pTorrent.m_sName );
	}

	if ( m_pTorrent.m_nBlockSize )
	{
		m_nTorrentSize = m_pTorrent.m_nBlockSize;
	}

	if ( m_pTorrent.m_nBlockCount )
	{
		m_nTorrentBlock = m_pTorrent.m_nBlockCount;

		if ( m_nTorrentBlock )
		{
			delete [] m_pTorrentBlock;
			m_pTorrentBlock = new uint8_t[ m_nTorrentBlock ];
			memset( m_pTorrentBlock, TRI_UNKNOWN, m_nTorrentBlock );
		}
	}

	m_nTorrentSuccess = 0;

	if ( CreateDirectory( Settings.Downloads.TorrentPath.c_str() ) )
	{
		LibraryFolders.AddFolder( Settings.Downloads.TorrentPath.c_str(), FALSE );
		m_pTorrent.SaveTorrentFile( Settings.Downloads.TorrentPath.c_str() );
	}

	// Add sources from torrents - DWK
	for ( POSITION pos = m_pTorrent.m_sURLs.GetHeadPosition() ; pos ; )
	{
		AddSourceURLs( m_pTorrent.m_sURLs.GetNext( pos ).c_str() );
	}

	// Add DHT nodes to host cache
	for ( POSITION pos = m_pTorrent.m_oNodes.GetHeadPosition() ; pos ; )
	{
		HostCache.BitTorrent.Add( m_pTorrent.m_oNodes.GetNext( pos ).c_str() );
	}

	// Re-link
	DownloadGroups.Link( static_cast< CDownload* >( this ) );

	m_bZerosBlocksChecked = false;

	SetModified();

	return TRUE;
}

void CDownloadWithTorrent::FindZerosRangesTorrent()
{
	if ( IsTorrentSet() )
	{
		m_bZerosBlocksChecked = true;

		QWORD nOffset = 0;
		QWORD nLength = 0;

		for ( uint32_t i = 0; i < m_nTorrentBlock; i++ )
		{
			if ( !m_pTorrentBlock[i] && m_pTorrent.IsZeroBlock( i ) )
			{
				if ( nLength == 0 )
					nOffset = m_nTorrentSize * i;

				nLength += m_nTorrentSize;
			}
			else
			{
				if ( nLength > 0 )
					SubmitData( nOffset, NULL, std::min( nLength, ( m_nSize - nOffset ) ) );

				nLength = 0;
			}
		}

		if ( nLength > 0 )
			SubmitData( nOffset, NULL, std::min( nLength, ( m_nSize - nOffset ) ) );

		SetModified();
	}
}


//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent run

void CDownloadWithTorrent::RunTorrent(uint64_t tNow)
{
	if ( ! IsTorrent() || ! Network.IsConnected() || ! Settings.BitTorrent.EnableToday )
		return;

	// Choke torrents every 10 seconds
	if ( tNow > m_tTorrentChoke && tNow - m_tTorrentChoke >= 10000ull * 1000000ull )
		ChokeTorrent( tNow );

	if ( !m_bZerosBlocksChecked )
		FindZerosRangesTorrent();

	// Generate a peerid if there isn't one
	if ( !m_pPeerID )
		GenerateTorrentDownloadID();

	if ( tNow - m_tTorrentSourcesDHT > (uint64_t)Settings.BitTorrent.DefaultTrackerPeriod * 1000000ull )
	{
		DHT.Search( m_oBTH, m_bSeeding == TRUE );
		m_tTorrentSourcesDHT = tNow;
	}

	// Store some values for later
	uint32_t nSourcesCount = 0ul;
	uint32_t nSourcesMax = 0ul;
	uint32_t nSourcesWanted = 0ul;

	// Check if a tracker has already been locked onto
	if ( ! m_bTorrentStarted )
	{
		// Check if download is active, isn't already waiting for a request
		// reply and is allowed to try and contact this tracker
		if ( ! m_bTorrentRequested && ( tNow > m_tTorrentTracker ) )
		{
			// Get the # of sources that can be connected to
			nSourcesCount = GetBTSourceCount( TRUE );

			// Calculate how many new sources are wanted,
			// expect a high failure rate
			nSourcesMax = Settings.BitTorrent.DownloadConnections * 4ul;
			if ( nSourcesCount < nSourcesMax )
				nSourcesWanted = nSourcesMax - nSourcesCount;

			// Initial announce to tracker
			SendStarted( nSourcesWanted );
		}

		return;
	}

	// Store if this is a regular update or not
	bool bRegularUpdate = tNow > m_tTorrentTracker;

	// Check if an update needs to be sent to the tracker. This can either be a
	// regular update or a request for more sources if the number of known
	// sources is getting too low.
	if ( bRegularUpdate
		|| tNow - m_tTorrentSources > (uint64_t)Settings.BitTorrent.DefaultTrackerPeriod * 1000000ull )
	{
		// Check if the torrent is seeding
		if ( IsSeeding() )
		{
			// Use the upload count values
			nSourcesCount = Uploads.GetTorrentUploadCount();
			nSourcesMax = Settings.BitTorrent.UploadCount;
		}
		else
		{
			// Use the download count values
			nSourcesCount = GetBTSourceCount();
			nSourcesMax = Settings.BitTorrent.DownloadConnections;
		}

		// Request more sources, more often, for regular updates
		if ( bRegularUpdate )
			nSourcesMax *= 4ul;

		// Calculate the # of sources needed
		if ( nSourcesCount < nSourcesMax )
			nSourcesWanted = nSourcesMax - nSourcesCount;

		// Check if an update needs to be sent
		if ( bRegularUpdate || nSourcesWanted )
		{
			// Send tracker update
			SendUpdate( nSourcesWanted );
		}
		else
		{
			// Record the time that source counts checked even if no update
			// was sent
			m_tTorrentSources = tNow;
		}
	}

	return;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent Create Peer ID

// The 'Peer ID' is different for each download and is not retained between
// sessions.

BOOL CDownloadWithTorrent::GenerateTorrentDownloadID()
{
	wprintf( L"Creating BitTorrent Peer ID\n" );

	//Check ID is not in use
	assert( !m_pPeerID );
	if ( m_pPeerID )
	{
		wprintf( L"Attempted to re-create an in-use Peer ID\n" );
		return FALSE;
	}

	// Client ID
	// Azureus style "-SSVVVV-" http://bittorrent.org/beps/bep_0020.html
	m_pPeerID[ 0 ] = '-';
	m_pPeerID[ 1 ] = BT_ID1;
	m_pPeerID[ 2 ] = BT_ID2;
	m_pPeerID[ 3 ] = static_cast< uint8_t >( '0' + theApp.m_nVersion[0] );
	m_pPeerID[ 4 ] = static_cast< uint8_t >( '0' + theApp.m_nVersion[1] );
	m_pPeerID[ 5 ] = static_cast< uint8_t >( '0' + theApp.m_nVersion[2] );
	m_pPeerID[ 6 ] = static_cast< uint8_t >( '0' + theApp.m_nVersion[3] );
	m_pPeerID[ 7 ] = '-';

	// Random characters for the rest of the Client ID
	for ( int32_t nByte = 8 ; nByte < 20 ; nByte++ )
	{
		m_pPeerID[ nByte ] = GetRandomNum( uint8_t(0), uint8_t(_UI8_MAX) );
	}
	m_pPeerID.validate();
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Send BT Tracker Request actions

void CDownloadWithTorrent::SendStarted(uint32_t nNumWant)
{
	if ( ! Network.IsConnected() || ! Settings.BitTorrent.EnableToday )
		return;

	// Record that the start request has been sent
	m_bTorrentRequested = TRUE;
	m_tTorrentTracker = m_tTorrentSources = uv_hrtime();
	m_tTorrentTracker += (uint64_t)Settings.BitTorrent.DefaultTrackerPeriod * 1000000ull;
	m_nTorrentDownloaded = m_nTorrentUploaded = 0ull;

	// Return if there is no tracker
	if ( ! m_pTorrent.HasTracker() )
		return;

	// Create and run tracker request
	TrackerRequests.Request( static_cast< CDownload* >( this ), BTE_TRACKER_STARTED, nNumWant, this );
}

void CDownloadWithTorrent::SendUpdate(uint32_t nNumWant)
{
	if ( ! Network.IsConnected() || ! Settings.BitTorrent.EnableToday )
		return;

	// Record that an update has been sent
	m_tTorrentTracker = m_tTorrentSources = uv_hrtime();
	m_tTorrentTracker += (uint64_t)Settings.BitTorrent.DefaultTrackerPeriod * 1000000ull;

	// Return if there is no tracker
	if ( ! m_pTorrent.HasTracker() )
		return;

	// Create and run tracker request
	TrackerRequests.Request( static_cast< CDownload* >( this ), BTE_TRACKER_UPDATE, nNumWant, this );
}

void CDownloadWithTorrent::SendCompleted()
{
	if ( ! Network.IsConnected() || ! Settings.BitTorrent.EnableToday )
		return;

	// Return if there is no tracker
	if ( ! m_pTorrent.HasTracker() )
		return;

	// Create and run tracker request
	TrackerRequests.Request( static_cast< CDownload* >( this ), BTE_TRACKER_COMPLETED, 0, this );
}

void CDownloadWithTorrent::SendStopped()
{
	if ( ! Network.IsConnected() || ! Settings.BitTorrent.EnableToday )
		return;

	// Return if there is no tracker
	if ( ! m_pTorrent.HasTracker() )
		return;

	// Update download to indicate it has been stopped
	m_bTorrentStarted = m_bTorrentRequested = FALSE;

	// Create and run tracker request
	TrackerRequests.Request( static_cast< CDownload* >( this ), BTE_TRACKER_STOPPED );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent tracker event handler

void CDownloadWithTorrent::OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip, CBTTrackerRequest* pEvent)
{
	ASSUME_LOCK( Transfers.m_pSection );

	uint64_t tNow = uv_hrtime();

	if ( bSuccess )
	{
		// Success! Reset error conditions
		if ( pEvent->GetEvent() == BTE_TRACKER_STARTED ||
			 pEvent->GetEvent() == BTE_TRACKER_UPDATE ||
			 pEvent->GetEvent() == BTE_TRACKER_COMPLETED )
		{
			if ( ! m_bTorrentRequested )
				// Abort if the download has been paused after the request was sent but before a reply was received
				return;

			m_bTorrentStarted = TRUE;
			m_tTorrentTracker = tNow + (uint64_t)pEvent->GetInterval() * 1000000000ull;
		}
		m_bTorrentTrackerError = FALSE;
		m_sTorrentTrackerError.clear();
		m_pTorrent.SetTrackerSucceeded( tNow );

		// Get new sources
		for ( POSITION pos = pEvent->GetSources(); pos; )
		{
			const CBTTrackerSource& pSource = pEvent->GetNextSource( pos );
			if ( pSource.IsIPV6Source() )
				AddSourceBT( pSource.m_pPeerID, &pSource.m_pAddressIPv6.sin6_addr, ntohs( pSource.m_pAddressIPv6.sin6_port ) );
			else
				AddSourceBT( pSource.m_pPeerID, &pSource.m_pAddress.sin_addr, ntohs( pSource.m_pAddress.sin_port ) );
		}

		// Lock on this tracker if we were searching for one
		if ( m_pTorrent.GetTrackerMode() == CBTInfo::tMultiFinding )
		{
			wprintf( L"[BT] Locked onto tracker %s\n", m_pTorrent.GetTrackerAddress().c_str() );
			m_pTorrent.SetTrackerMode( CBTInfo::tMultiFound );
		}
	}
	else
	{
		// There was a problem with the tracker
		m_bTorrentTrackerError = TRUE;
		m_sTorrentTrackerError = ( pszTip ? pszTip : pszReason );
		m_pTorrent.OnTrackerFailure();
		m_bTorrentRequested = m_bTorrentStarted = FALSE;
		m_tTorrentTracker = tNow + (uint64_t)GetRetryTime() * 1000000ull;
		m_pTorrent.SetTrackerRetry( m_tTorrentTracker );

		if ( m_pTorrent.IsMultiTracker() )
		{
			// Try the next one
			m_pTorrent.SetTrackerNext( tNow );

			// Set retry time
			m_tTorrentTracker = m_pTorrent.GetTrackerNextTry();

			// Load the error message string
			std::wstring strErrorMessage;
			strErrorMessage = std::format( L"Trying next tracker ({} of {})", m_pTorrent.GetTrackerIndex() + 1, m_pTorrent.GetTrackerCount() );
			m_sTorrentTrackerError = m_sTorrentTrackerError + L" | " + strErrorMessage;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent tracker retry calculation

uint32_t CDownloadWithTorrent::GetRetryTime() const
{
	// 0..2 - 1 min, 3..5 - 4 min, 6..8 - 9 min, ..., > 20 - 1 hour
	uint32_t tRetryTime = m_pTorrent.GetTrackerFailures() / 3ul + 1ul;
	tRetryTime *= tRetryTime * 60ul * 1000ul;
	if ( tRetryTime > 60ul * 60ul * 1000ul )
		tRetryTime = 60ul * 60ul * 1000ul;
	return tRetryTime;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent download transfer linking

CDownloadTransferBT* CDownloadWithTorrent::CreateTorrentTransfer(CBTClient* pClient)
{
	if ( IsMoving() || IsPaused() ) return NULL;

	CDownloadSource* pSource = NULL;

	Hashes::Guid tmp = transformGuid( pClient->m_oGUID );
	for ( POSITION posSource = GetIterator(); posSource ; )
	{
		pSource = GetNext( posSource );

		if ( pSource->m_nProtocol == PROTOCOL_BT &&
			validAndEqual( pSource->m_oGUID, tmp ) ) break;

		pSource = NULL;
	}

	if ( pSource == NULL )
	{
		if ( pClient->IsIPv6Host() )
			pSource = new CDownloadSource( static_cast< CDownload* >( this ),
				pClient->m_oGUID, &pClient->m_pHostIPv6.sin6_addr, htons( pClient->m_pHostIPv6.sin6_port ) );
		else
			pSource = new CDownloadSource( static_cast< CDownload* >( this ),
				pClient->m_oGUID, &pClient->m_pHost.sin_addr, htons( pClient->m_pHost.sin_port ) );
		
		pSource->m_bPushOnly = !(pClient->m_bInitiated);

		if ( ! AddSourceInternal( pSource ) ) return NULL;
	}

	if ( ! pSource->IsIdle() )
		// A download transfer already exists
		return NULL;

	return (CDownloadTransferBT*)pSource->CreateTransfer( pClient );
}

void CDownloadWithTorrent::OnFinishedTorrentBlock(uint32_t nBlock)
{
	for ( CDownloadTransferBT* pTransfer = (CDownloadTransferBT*)GetFirstTransfer() ; pTransfer ; pTransfer = (CDownloadTransferBT*)pTransfer->m_pDlNext )
	{
		if ( pTransfer->m_nProtocol == PROTOCOL_BT )
		{
			pTransfer->SendFinishedBlock( nBlock );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent create bitfield

CBTPacket* CDownloadWithTorrent::CreateBitfieldPacket()
{
	if ( ! m_pTorrentBlock )
		return NULL;

	CBTPacket* pPacket = CBTPacket::New( BT_PACKET_BITFIELD );
	int32_t nCount = 0;

	for ( QWORD nBlock = 0 ; nBlock < m_nTorrentBlock ; )
	{
		uint8_t nByte = 0;

		for ( int32_t nBit = 7 ; nBit >= 0 && nBlock < m_nTorrentBlock ; nBit--, nBlock++ )
		{
			if ( m_pTorrentBlock[ nBlock ] == TRI_TRUE )
			{
				nByte |= ( 1 << nBit );
				nCount++;
			}
		}

		pPacket->WriteByte( nByte );
	}

	if ( nCount > 0 ) return pPacket;
	pPacket->Release();

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent upload linking

void CDownloadWithTorrent::AddUpload(CUploadTransferBT* pUpload)
{
	if ( std::find( m_pTorrentUploads.begin(), m_pTorrentUploads.end(), pUpload ) == m_pTorrentUploads.end() )
		m_pTorrentUploads.push_back( pUpload );
}

void CDownloadWithTorrent::RemoveUpload(CUploadTransferBT* pUpload)
{
	if ( auto itUpload = std::find( m_pTorrentUploads.begin(), m_pTorrentUploads.end(), pUpload ); itUpload != m_pTorrentUploads.end() )
		m_pTorrentUploads.erase( itUpload );
}

void CDownloadWithTorrent::CloseTorrentUploads()
{
	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pUpload = m_pTorrentUploads.GetNext( pos );
		pUpload->Close();
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent choking

void CDownloadWithTorrent::ChokeTorrent(uint64_t tNow)
{
	BOOL bChooseRandom = TRUE;
	int32_t nTotalRandom = 0;
	CListCompat< void* > pSelected;

	if ( ! tNow ) tNow = uv_hrtime();
	if ( tNow > m_tTorrentChoke && tNow - m_tTorrentChoke < 2000ull * 1000000ull ) return;
	m_tTorrentChoke = tNow;

	// Check if a seeding torrent needs to start some new connections
	if ( IsSeeding() )
	{
		// We might need to 'push' a connection if we don't have enough upload connections
		if ( (uint32_t)m_pTorrentUploads.size() < Settings.BitTorrent.UploadCount * 2 &&
			(uint32_t)m_pTorrentUploads.size() != GetBTSourceCount() &&
			CanStartTransfers( tNow ) )
		{
			wprintf( L"Attempting to push-start a BitTorrent upload for %s\n", m_pTorrent.m_sName.c_str() );
			StartNewTransfer( tNow );
		}
	}


	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );
		if ( pTransfer->m_nProtocol != PROTOCOL_BT ) continue;

		if ( pTransfer->m_nRandomUnchoke == 2 )
		{
			if ( tNow - pTransfer->m_tRandomUnchoke >= (uint64_t)Settings.BitTorrent.RandomPeriod * 1000000ull )
			{
				pTransfer->m_nRandomUnchoke = 1;
			}
			else
			{
				bChooseRandom = FALSE;
			}
		}

		if ( pTransfer->m_bInterested )
			nTotalRandom += ( pTransfer->m_nRandomUnchoke == 0 ) ? 3 : 1;
	}

	if ( bChooseRandom && nTotalRandom > 0 )
	{
		nTotalRandom = GetRandomNum( 0, nTotalRandom - 1 );

		for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
		{
			CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );
			if ( pTransfer->m_nProtocol != PROTOCOL_BT ) continue;
			if ( pTransfer->m_bInterested == FALSE ) continue;

			int32_t nWeight = ( pTransfer->m_nRandomUnchoke == 0 ) ? 3 : 1;

			if ( nTotalRandom < nWeight )
			{
				pTransfer->m_nRandomUnchoke = 2;
				pTransfer->m_tRandomUnchoke = tNow;
				pSelected.push_back( pTransfer );
				break;
			}
			else
			{
				nTotalRandom -= nWeight;
			}
		}
	}

	while ( (uint32_t)pSelected.size() < Settings.BitTorrent.UploadCount )
	{
		CUploadTransferBT* pBest = NULL;
		uint32_t nBest = 0;

		for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
		{
			CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );

			if (	pTransfer->m_nProtocol == PROTOCOL_BT &&
					pTransfer->m_bInterested &&
					std::find( pSelected.begin(), pSelected.end(), pTransfer->m_pClient ) == pSelected.end() &&
					pTransfer->GetAverageSpeed() >= nBest )
			{
				pBest = pTransfer;
				nBest = pTransfer->GetAverageSpeed();
			}
		}

		if ( pBest == NULL ) break;
		pSelected.push_back( pBest->m_pClient );
	}

	while ( (uint32_t)pSelected.size() < Settings.BitTorrent.UploadCount )
	{
		CDownloadTransferBT* pBest = NULL;
		uint32_t nBest = 0;

		for ( CDownloadTransferBT* pTransfer = (CDownloadTransferBT*)GetFirstTransfer()
				; pTransfer ; pTransfer = (CDownloadTransferBT*)pTransfer->m_pDlNext )
		{
			if (	pTransfer->m_nProtocol == PROTOCOL_BT &&
					std::find( pSelected.begin(), pSelected.end(), pTransfer->m_pClient ) == pSelected.end() &&
					pTransfer->m_nState == dtsDownloading &&
					pTransfer->m_pClient->m_pUploadTransfer->m_bInterested &&
					pTransfer->GetAverageSpeed() >= nBest )
			{
				pBest = pTransfer;
				nBest = pTransfer->GetAverageSpeed();
			}
		}

		if ( pBest == NULL ) break;
		pSelected.push_back( pBest->m_pClient );
	}

	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );
		if ( pTransfer->m_nProtocol != PROTOCOL_BT ) continue;

		pTransfer->SetChoke(	pTransfer->m_bInterested == TRUE &&
								std::find( pSelected.begin(), pSelected.end(), pTransfer->m_pClient ) == pSelected.end() );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent search -> tracker link

BOOL CDownloadWithTorrent::FindMoreSources()
{
	if ( m_bTorrentRequested )
	{
		assert( IsTorrent() );

		if ( uv_hrtime() > m_tTorrentSources + 15000ull * 1000000ull )
		{
			SendUpdate( std::min( Settings.BitTorrent.DownloadConnections * 4ul, 100ul ) );
			return TRUE;
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent Close

void CDownloadWithTorrent::CloseTorrent()
{
	if ( m_bTorrentRequested )
		SendStopped();

	CloseTorrentUploads();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent stats


//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent Check if it's okay to start a new download transfer

BOOL CDownloadWithTorrent::CheckTorrentRatio() const
{
	if ( ! IsTorrent() ) return TRUE;									// Not a torrent

	if ( m_pTorrent.m_nStartDownloads == CBTInfo::dtAlways ) return TRUE;// Torrent is set to download as needed

	if ( m_pTorrent.m_nStartDownloads == CBTInfo::dtWhenRatio )			// Torrent is set to download only when ratio is okay
	{
		if ( m_nTorrentUploaded > m_nTorrentDownloaded ) return TRUE;	// Ratio OK
		if ( GetVolumeComplete() < 5 * 1024 * 1024 ) return TRUE;		// Always get at least 5 MB so you have something to upload
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent check if upload exists

BOOL CDownloadWithTorrent::UploadExists(in_addr* pIP) const
{
	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );

		if ( ( pTransfer->m_nProtocol == PROTOCOL_BT ) &&
			 ( pTransfer->m_nState != upsNull ) &&
			 ( pTransfer->m_pHost.sin_addr.S_un.S_addr == pIP->S_un.S_addr ) )
			return TRUE;
	}
	return FALSE;
}

BOOL CDownloadWithTorrent::UploadExists(in6_addr* pIPv6) const
{
	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );

		if ( ( pTransfer->m_nProtocol == PROTOCOL_BT ) &&
			 ( pTransfer->m_nState != upsNull ) &&
			 IN6_ADDR_EQUAL( &pTransfer->m_pHostIPv6.sin6_addr, pIPv6 ) )
			return TRUE;
	}
	return FALSE;
}

BOOL CDownloadWithTorrent::UploadExists(const Hashes::BtGuid& oGUID) const
{
	for ( POSITION pos = m_pTorrentUploads.GetHeadPosition() ; pos ; )
	{
		CUploadTransferBT* pTransfer = m_pTorrentUploads.GetNext( pos );

		if ( ( pTransfer->m_nProtocol == PROTOCOL_BT ) &&
			 ( pTransfer->m_nState != upsNull ) &&
			 validAndEqual( oGUID, pTransfer->m_pClient->m_oGUID ) )
			return TRUE;
	}
	return FALSE;
}


//////////////////////////////////////////////////////////////////////
// CDownloadWithTorrent XML persistence

void CDownloadWithTorrent::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithFile::ToXML( pNode );

	tinyxml2::XMLElement* pTorrent = (pNode)->InsertNewChildElement( "torrent" );
	m_pTorrent.ToXML( pTorrent );

	if ( ! IsTorrent() )
		return;

	(pTorrent)->SetAttribute( "success", (uint32_t)m_nTorrentSuccess );
	if ( m_pTorrentBlock && m_nTorrentBlock )
		(pTorrent)->SetAttribute( "blockState", Conv::Base64Encode( m_pTorrentBlock, m_nTorrentBlock ).c_str() );
	(pTorrent)->SetAttribute( "seeding", ( m_bSeeding && Settings.BitTorrent.AutoSeed ) ? true : false );
}

bool CDownloadWithTorrent::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithFile::FromXML( pNode ) )
		return false;

	const tinyxml2::XMLElement* pTorrent = (pNode)->FirstChildElement( "torrent" );
	if ( pTorrent != NULL )
	{
		if ( ! m_pTorrent.FromXML( pTorrent ) )
			return false;
	}

	if ( ! IsTorrent() )
		return true;

	LoadDefaultTrackers( m_pTorrent );

	m_nTorrentSize = m_pTorrent.m_nBlockSize;
	m_nTorrentBlock = m_pTorrent.m_nBlockCount;
	m_nTorrentSuccess = (uint32_t)(pTorrent)->UnsignedAttribute( "success" );

	delete [] m_pTorrentBlock;
	m_pTorrentBlock = NULL;
	if ( m_nTorrentBlock )
	{
		m_pTorrentBlock = new uint8_t[ m_nTorrentBlock ];
		memset( m_pTorrentBlock, TRI_UNKNOWN, m_nTorrentBlock );

		std::vector< uint8_t > oState;
		if ( Conv::Base64Decode( (pTorrent)->Attribute( "blockState" ), oState ) && oState.size() >= m_nTorrentBlock )
			memcpy( m_pTorrentBlock, &oState[0], m_nTorrentBlock );
	}

	m_bSeeding = (pTorrent)->BoolAttribute( "seeding", false ) ? TRUE : FALSE;

	GenerateTorrentDownloadID();

	if ( ! m_oTiger && m_pTorrent.m_oTiger )
	{
		m_oTiger = m_pTorrent.m_oTiger;
		m_bTigerTrusted = true;
	}
	if ( ! m_oSHA1 && m_pTorrent.m_oSHA1 )
	{
		m_oSHA1 = m_pTorrent.m_oSHA1;
		m_bSHA1Trusted = true;
	}
	if ( ! m_oED2K && m_pTorrent.m_oED2K )
	{
		m_oED2K = m_pTorrent.m_oED2K;
		m_bED2KTrusted = true;
	}
	if ( ! m_oMD5 && m_pTorrent.m_oMD5 )
	{
		m_oMD5 = m_pTorrent.m_oMD5;
		m_bMD5Trusted = true;
	}
	if ( ! m_oBTH && m_pTorrent.m_oBTH )
	{
		m_oBTH = m_pTorrent.m_oBTH;
		m_bBTHTrusted = true;
	}

	return true;
}
