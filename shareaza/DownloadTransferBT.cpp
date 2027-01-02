#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTClients.h"
#include "BTClient.h"
#include "BTPacket.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransferBT.h"
#include "FragmentedFile.h"
#include "Network.h"
#include "Buffer.h"
#include "BENode.h"
#include "Transfers.h"

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT construction

CDownloadTransferBT::CDownloadTransferBT(CDownloadSource* pSource, CBTClient* pClient)
	: CDownloadTransfer	( pSource, PROTOCOL_BT )
	, m_pClient			( pClient )
	, m_bChoked			( true )
	, m_bInterested		( false )
	, m_bAvailable		( false )
	, m_tRunThrottle	( 0 )
{
	m_nState			= pClient ? dtsConnecting : dtsNull;
	m_sUserAgent		= protocolNames[ PROTOCOL_BT ];
}

CDownloadTransferBT::~CDownloadTransferBT()
{
	assert( m_pClient == nullptr );

	// This never happens
	if ( m_pClient ) m_pClient->m_mInput.pLimit = m_pClient->m_mOutput.pLimit = nullptr;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT initiate

bool CDownloadTransferBT::Initiate()
{
	assert( m_pClient == nullptr );
	assert( m_nState == dtsNull );

	m_pClient = new CBTClient();
	if ( ! m_pClient->Connect( this ) )
	{
		delete m_pClient;
		m_pClient = nullptr;
		Close( TRI_FALSE );
		return false;
	}
	SetState( dtsConnecting );
	m_tConnected	= uv_hrtime();
	m_pHost			= m_pClient->m_pHost;
	m_pHostIPv6		= m_pClient->m_pHostIPv6;
	m_sAddress		= m_pClient->m_sAddress;
	// GeoIP removed: no country update

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT close

void CDownloadTransferBT::Close(TRISTATE bKeepSource, uint32_t nRetryAfter)
{
	if ( m_pClient != nullptr )
	{

		m_pClient->m_pDownloadTransfer = nullptr;
		if ( m_pClient->IsOnline() )
		{
			// Once the download transfer is gone, a remaining BT connection is
			// upload-only (seeding). Do not clamp m_mInput.pLimit to
			// Settings.Bandwidth.Request (4096 B/s by default): incoming BEP-3
			// "request" messages would be throttled to ~240 requests/s, capping
			// the upload at ~3.7 MB/s regardless of OutSpeed.
			m_pClient->m_mInput.pLimit = ( m_pClient->m_pUploadTransfer != nullptr )
				? nullptr : &Settings.Bandwidth.Request;

			m_pClient->NotInterested();
		}
		else
		{
			m_pClient->Close();
		}
		m_pClient = nullptr;
	}
	CDownloadTransfer::Close( bKeepSource, nRetryAfter );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT bandwidth control

void CDownloadTransferBT::Boost()
{
	if ( m_pClient == nullptr ) return;
	m_pClient->m_mInput.pLimit = nullptr;
}

uint32_t CDownloadTransferBT::GetMeasuredSpeed()
{
	// Return if there is no client
	if ( m_pClient == nullptr ) return 0;

	// Calculate Input
	m_pClient->MeasureIn();

	// Return calculated speed
	return m_pClient->m_mInput.nMeasure;
}

std::wstring CDownloadTransferBT::GetStateText(bool bLong)
{
	if ( m_nState == dtsTorrent )
	{
		std::wstring str;
		if ( ! m_bInterested ) str = L"Uninterested";
		else if ( m_bChoked ) str = L"Choked";
		else str = L"Requesting";
		return str;
	}

	if ( m_pClient->m_nRequested > 0 || m_oRequested.size() > 0 )
	{
		std::wstring str;
		if ( ! m_bInterested ) str = L"Uninterested";
		else if ( m_bChoked ) str = L"Choked";
		else str = CDownloadTransfer::GetStateText( bLong );
		str = std::format( L"{} ({}/{})",  str.c_str(),  m_pClient->m_nRequested,  m_oRequested.size()  );
		return str;
	}
	return CDownloadTransfer::GetStateText( bLong );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT run event

bool CDownloadTransferBT::OnRun()
{
	uint64_t tNow = uv_hrtime();
	bool bShowInterest	= ( tNow - m_tRunThrottle >= 2000ull * 1000000ull );

	uint64_t nBlockSize	= m_pDownload->m_pTorrent.m_nBlockSize;
	uint32_t nBlockCount	= m_pDownload->m_pTorrent.m_nBlockCount;

	if ( ! m_bAvailable && nBlockSize && nBlockCount && ! m_pAvailable.empty() )
	{
		m_bAvailable = true;

		if ( m_pAvailable.size() != nBlockCount )
		{
			m_pAvailable.resize( nBlockCount, false );
		}

		for ( uint32_t nBlock = 0; nBlock < nBlockCount; nBlock++ )
		{
			if ( m_pAvailable[ nBlock ] )
			{
				uint64_t nOffset = nBlockSize * nBlock;
				uint64_t nLength = std::min( nBlockSize, m_pDownload->m_nSize - nOffset );
				m_pSource->m_oAvailable.insert( m_pSource->m_oAvailable.end(),
					Fragments::Fragment( nOffset, nOffset + nLength ) );
			}
		}
		// Torrent metadata may have arrived after the peer's bitfield. Re-evaluate
		// interest here, otherwise SendFragmentRequests() returns early on
		// !m_bInterested and never issues a single block request.
		ShowInterest();
		bShowInterest = true;
	}

	if ( bShowInterest )
	{
		m_tRunThrottle = tNow;
		if ( m_nState == dtsTorrent || m_nState == dtsRequesting || m_nState == dtsDownloading )
		{
			SendFragmentRequests();
		}
	}

	if ( ( m_pDownload->GetSourceCount() < Settings.Downloads.SourcesWanted ) &&
		 ( tNow >= m_tSourceRequest + (uint64_t)Settings.BitTorrent.SourceExchangePeriod * 60 * 1000000000ull ) )
	{
		m_tSourceRequest = tNow;

		m_pClient->SendSourceRequest();
	}

	return CDownloadTransfer::OnRun();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT connection established event

bool CDownloadTransferBT::OnConnected()
{
	assert( m_pClient != nullptr );
	assert( m_pSource != nullptr );

	SetState( dtsTorrent );
	m_pHost		= m_pClient->m_pHost;
	m_pHostIPv6	= m_pClient->m_pHostIPv6;
	m_sAddress	= m_pClient->m_sAddress;
	// GeoIP removed: no country update

	// not deleting source for source exchange.
	if ( m_pDownload->IsCompleted() )
	{
		// This source is only here to push start torrent uploads. (We don't want to download)
		m_bInterested = false;
		// Incoming BEP-3 "request" messages must not inherit the handshake's
		// Settings.Bandwidth.Request limit (4096 B/s): that caps requests at
		// ~240/s and the resulting upload at ~3.7 MB/s regardless of OutSpeed.
		m_pClient->m_mInput.pLimit = nullptr;
	}
	else
	{
		// Regular download
		m_pClient->m_mInput.pLimit = &m_nBandwidth;
		if ( ! m_pDownload->PrepareFile() )
		{
			Close( TRI_TRUE );
			return false;
		}
		m_pClient->m_mInput.pLimit = &m_nBandwidth;
	}

	m_pSource->SetLastSeen();
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT bitfields

bool CDownloadTransferBT::OnBitfield(CBTPacket* pPacket)
{
	uint64_t nBlockSize	= m_pDownload->m_pTorrent.m_nBlockSize;
	uint32_t nBlockCount	= m_pDownload->m_pTorrent.m_nBlockCount;

	m_pSource->m_oAvailable.clear();

	m_pAvailable.clear();

	if ( nBlockCount == 0 )
		nBlockCount = pPacket->GetRemaining() * 8;

	if ( nBlockCount == 0 )
		return true;

	m_bAvailable = ( nBlockSize > 0 );
	m_pAvailable.assign( nBlockCount, false );

	for ( uint32_t nBlock = 0 ; nBlock < nBlockCount && pPacket->GetRemaining() ; )
	{
		uint8_t nByte = pPacket->ReadByte();

		for ( int32_t nBit = 7 ; nBit >= 0 && nBlock < nBlockCount ; nBit--, nBlock++ )
		{
			if ( nByte & ( 1 << nBit ) )
			{
				if ( m_bAvailable )
				{
					uint64_t nOffset = nBlockSize * nBlock;
					uint64_t nLength = std::min( nBlockSize, m_pDownload->m_nSize - nOffset );
					m_pSource->m_oAvailable.insert( m_pSource->m_oAvailable.end(),
						Fragments::Fragment( nOffset, nOffset + nLength ) );
				}
				m_pAvailable[ nBlock ] = true;
			}
		}
	}

	ShowInterest();
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT have block updates

void CDownloadTransferBT::SendFinishedBlock(uint32_t nBlock)
{
	if ( ! m_pClient || ! m_pClient->IsOnline() )
		return;

	m_pClient->Have( nBlock );
}

bool CDownloadTransferBT::OnHave(CBTPacket* pPacket)
{
	if ( pPacket->GetRemaining() != 4 )
		return true;

	uint64_t nBlockSize	= m_pDownload->m_pTorrent.m_nBlockSize;
	uint32_t nBlockCount	= m_pDownload->m_pTorrent.m_nBlockCount;
	uint32_t nBlock		= pPacket->ReadLongBE();

	if ( nBlockCount == 0 )
		nBlockCount = nBlock + 1;

	if ( nBlock >= nBlockCount )
		return true;

	if ( nBlockSize > 0 )
	{
		uint64_t nOffset = nBlockSize * nBlock;
		uint64_t nLength = std::min( nBlockSize, m_pDownload->m_nSize - nOffset );
		m_pSource->m_oAvailable.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
	}

	if ( m_pAvailable.size() != nBlockCount )
	{
		m_pAvailable.resize( nBlockCount, false );
	}

	m_pAvailable[ nBlock ] = true;
	
	if ( !m_bInterested )
		ShowInterest();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT interest control

bool CDownloadTransferBT::ShowInterest(Fragments::List* oPossible)
{
	bool bInterested = false;

	// TODO: Use an algorithm similar to CDownloadWithTiger::FindNext.., rather
	// than relying on that algorithm to complete verifications here.

	// We can only be interested if we know what they have
	uint64_t nBlockSize = m_pDownload->m_pTorrent.m_nBlockSize;

	if ( ! m_pAvailable.empty() && nBlockSize )
	{
		Fragments::List oList( oPossible ? *oPossible: m_pDownload->GetWantedFragmentList() );
		Fragments::List::const_iterator pItr = oList.begin();
		const Fragments::List::const_iterator pEnd = oList.end();
		for ( ; !bInterested && pItr != pEnd ; ++pItr )
		{
			uint64_t nBlock = pItr->begin() / nBlockSize;
			uint64_t nEnd = ( pItr->end() - 1 ) / nBlockSize;
			for ( ; nBlock <= nEnd ; ++nBlock )
			{
				if ( nBlock < m_pAvailable.size() && m_pAvailable[ (uint32_t)nBlock ] )
				{
					bInterested = true;
					break;
				}
			}
		}
	}

	if ( bInterested != m_bInterested )
	{
		m_bInterested = bInterested;

		if ( bInterested )
			m_pClient->Interested();
		else
			m_pClient->NotInterested();

	}

	return bInterested;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT choking

bool CDownloadTransferBT::OnChoked(CBTPacket* /*pPacket*/)
{
	if ( m_bChoked )
		return true;

	m_bChoked = true;
	SetState( dtsTorrent );

	/*for ( Fragments::Queue::const_iterator pFragment = m_oRequested.begin();
		pFragment != m_oRequested.end() ; ++pFragment )
	{
		m_pClient->Cancel(
			(DWORD)( pFragment->begin() / m_pDownload->m_pTorrent.m_nBlockSize ),
			(DWORD)( pFragment->begin() % m_pDownload->m_pTorrent.m_nBlockSize ),
			(DWORD)( pFragment->size() ) );
	}*/

	return true;
}

bool CDownloadTransferBT::OnUnchoked(CBTPacket* /*pPacket*/)
{
	m_bChoked = false;
	SetState( dtsTorrent );

	return SendFragmentRequests();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT fragment request manager

bool CDownloadTransferBT::SendFragmentRequests()
{
	assert( m_nState == dtsTorrent || m_nState == dtsRequesting || m_nState == dtsDownloading );
	if ( m_bChoked || ! m_bInterested )
	{
		if ( m_oRequested.empty() )
			SetState( dtsTorrent );

		return true;
	}

	uint64_t nRequestPipe = m_pClient->m_nRequestPipe ? m_pClient->m_nRequestPipe : (int32_t)Settings.BitTorrent.RequestPipe;

	if ( m_pClient->m_nRequested >= nRequestPipe )
	{
		if ( m_nState != dtsDownloading )
		{
			SetState( dtsRequesting );
		}

		return true;
	}

	if ( m_pClient->m_nRequested > 2 ) // Wait for pipe empty
		return true;

	uint64_t nBlockSize = m_pDownload->m_pTorrent.m_nBlockSize;
	assert( nBlockSize != 0 );
	if ( !nBlockSize )
		return true;

	Fragments::List oPossible( m_pDownload->GetWantedFragmentList() );

	if ( ! ShowInterest( &oPossible ) )
	{
		if ( m_oRequested.empty() )
			SetState( dtsTorrent );

		return true;
	}

	if ( ! m_pDownload->m_bTorrentEndgame )
	{
		for ( const CDownloadTransfer* pTransfer = m_pDownload->GetFirstTransfer() ; pTransfer && !oPossible.empty() ; pTransfer = pTransfer->m_pDlNext )
		{
			pTransfer->SubtractRequested( oPossible );
		}
	}
	else
		SubtractRequested( oPossible );

	while ( m_pClient->m_nRequested < nRequestPipe )
	{
		uint64_t nOffset, nLength;
		if ( SelectFragment( oPossible, nOffset, nLength, m_pDownload->m_bTorrentEndgame ) )
		{
			uint32_t nFreePipe = nRequestPipe - m_pClient->m_nRequested;

			if ( nLength <= Settings.BitTorrent.RequestSize ) 
			{ // Can request all fragment in one chunk
				m_pClient->Request(
					(uint32_t)( nOffset / nBlockSize ),
					(uint32_t)( nOffset % nBlockSize ),
					(uint32_t)( nLength ) );
			}
			else  
			{ // Can request several chunks
				
				if ( nFreePipe < nLength / Settings.BitTorrent.RequestSize )
					ChunkifyRequest( &nOffset, &nLength, Settings.BitTorrent.RequestSize * nFreePipe, false );

				uint64_t nChunkLength = Settings.BitTorrent.RequestSize;
				uint64_t nChunkStart = nOffset;

				for (;nFreePipe && nOffset + nLength > nChunkStart; nFreePipe--, nChunkStart += nChunkLength )
				{
					if ( nOffset + nLength < nChunkStart + nChunkLength )
						nChunkLength = nOffset + nLength - nChunkStart;

					m_pClient->Request(
						(uint32_t)( nChunkStart / nBlockSize ),
						(uint32_t)( nChunkStart % nBlockSize ),
						(uint32_t)( nChunkLength ) );
				}
			}
			
			Fragments::Fragment Selected( nOffset, nOffset + nLength );
			oPossible.erase( Selected );

			m_oRequested.push_back( Selected );

		}
		else
		{
			break;
		}
	}

	// If there are no more possible chunks to request, and endgame is available but not active
	if ( oPossible.empty() && Settings.BitTorrent.Endgame && ! m_pDownload->m_bTorrentEndgame )
	{
		// And the torrent is at least 95% complete
		if ( m_pDownload->GetProgress() > 95.0f )
		{
			// Then activate endgame
			m_pDownload->m_bTorrentEndgame = true;
		}
	}

	if ( !m_oRequested.empty() && m_nState != dtsDownloading )
	{
		SetState( dtsRequesting );
	}

	if ( m_oRequested.empty() )
		SetState( dtsTorrent );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT multi-source fragment handling

bool CDownloadTransferBT::SubtractRequested(Fragments::List& ppFragments) const
{
	if ( m_oRequested.empty() || m_bChoked )
		return false;

	ppFragments.erase( m_oRequested.begin(), m_oRequested.end() );
	return true;
}

bool CDownloadTransferBT::UnrequestRange(uint64_t nOffset, uint64_t nLength, bool bSendCancel)
{
	if ( m_oRequested.empty() )
		return false;

	assert( m_pDownload->m_pTorrent.m_nBlockSize != 0 );
	if ( m_pDownload->m_pTorrent.m_nBlockSize == 0 )
		return false;

	Fragments::Queue oUnrequests = extract_range( m_oRequested,
		Fragments::Fragment( nOffset, nOffset + nLength ) );

	for ( Fragments::Queue::const_iterator pFragment = oUnrequests.begin();
		pFragment != oUnrequests.end(); ++pFragment )
	{
		// Надо вырезать из отрезков ( nOffset, nOffset + nLength ) и вернуть оставшиеся отрезки в очередь.
		// Вырезанное отменить (cancel) кусками по 16 кб.

		uint64_t UnrequestStart = std::max( pFragment->begin(), nOffset );
		uint64_t UnrequestEnd = std::min( pFragment->end(), nOffset + nLength );
		uint64_t UnrequestEndAligment = ( pFragment->begin() - UnrequestEnd ) % Settings.BitTorrent.RequestSize;

		UnrequestStart -= ( pFragment->begin() - UnrequestStart ) % Settings.BitTorrent.RequestSize;
		
		if ( UnrequestEndAligment )
			UnrequestEnd += Settings.BitTorrent.RequestSize - UnrequestEndAligment;

		if ( UnrequestEnd > pFragment->end() )
			UnrequestEnd = pFragment->end();

		if ( pFragment->begin() < UnrequestStart )
			m_oRequested.push_back( Fragments::Fragment( pFragment->begin(), UnrequestStart ) );

		if ( pFragment->end() > UnrequestEnd )
			m_oRequested.push_back( Fragments::Fragment( UnrequestEnd, pFragment->end() ) );

		if ( bSendCancel )
			for (;UnrequestStart < UnrequestEnd; UnrequestStart += Settings.BitTorrent.RequestSize)
				m_pClient->Cancel(
					(uint32_t)( UnrequestStart / m_pDownload->m_pTorrent.m_nBlockSize ),
					(uint32_t)( UnrequestStart % m_pDownload->m_pTorrent.m_nBlockSize ),
					(uint32_t)( std::min<uint64_t>( Settings.BitTorrent.RequestSize, UnrequestEnd - UnrequestStart ) ) );
	}

	return !oUnrequests.empty();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT piece reception

bool CDownloadTransferBT::OnPiece(CBTPacket* pPacket)
{
	assert( m_pClient != nullptr );
	if ( pPacket->GetRemaining() < 8 ) return true;
	if ( m_nState != dtsRequesting && m_nState != dtsDownloading ) return true;
	SetState( dtsDownloading );
	uint32_t nBlock	= pPacket->ReadLongBE();
	uint64_t nOffset	= pPacket->ReadLongBE();
	uint64_t nLength	= pPacket->GetRemaining();
	nOffset += (uint64_t)nBlock * m_pDownload->m_pTorrent.m_nBlockSize;
	m_nDownloaded += nLength;
	m_pDownload->m_nTorrentDownloaded += nLength;
	m_pDownload->m_pTorrent.m_nTotalDownload += nLength;
	m_pSource->AddFragment( nOffset, nLength );
	m_pSource->SetValid();
 
	assert( nLength <= Settings.BitTorrent.RequestSize );

	UnrequestRange( nOffset, nLength, false );

	bool bSuccess = m_pDownload->SubmitData( nOffset,
		pPacket->m_pBuffer + pPacket->m_nPosition, nLength );
	if ( ! bSuccess )
		#ifndef NDEBUG
		fprintf( stderr, "[BT] Failed to submit data %llu-%llu to \"%ls\".\n", (unsigned long long)nOffset, (unsigned long long)( nOffset + nLength ), m_pDownload->m_sPath.c_str() );
		#else
		;
		#endif

	// TODO: SendRequests and ShowInterest could be combined.. SendRequests
	// is probably going to tell us if we are interested or not
	return SendFragmentRequests();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferBT source exchange

bool CDownloadTransferBT::OnSourceResponse(CBTPacket* pPacket)
{
	const CBENode* pRoot = pPacket->m_pNode;

	const CBENode* pPeers = pRoot->GetNode( BT_DICT_PEERS );
	if ( ! pPeers->IsType( CBENode::beList ) )
	{
		delete pRoot;
		return true;
	}

	int32_t nCount = 0;

	for ( int32_t nPeer = 0 ; nPeer < pPeers->GetCount(); nPeer++ )
	{
		const CBENode* pPeer = pPeers->GetNode( nPeer );
		if ( ! pPeer->IsType( CBENode::beDict ) ) continue;

		const CBENode* pURL = pPeer->GetNode( BT_DICT_PEER_URL );

		if ( pURL->IsType( CBENode::beString ) )
		{
			nCount += m_pDownload->AddSourceURL( pURL->GetString().c_str() );
		}
		else
		{
			const CBENode* pIP = pPeer->GetNode( BT_DICT_PEER_IP );
			if ( ! pIP->IsType( CBENode::beString ) ) continue;

			const CBENode* pPort = pPeer->GetNode( BT_DICT_PEER_PORT );
			if ( ! pPort->IsType( CBENode::beInt ) ) continue;

			sockaddr_in saPeer = {};
			if ( ! Network.Resolve( pIP->GetString().c_str(), (int32_t)pPort->GetInt(), &saPeer ) ) continue;

			const CBENode* pID = pPeer->GetNode( BT_DICT_PEER_ID );
			if ( ! pID->IsType( CBENode::beString ) || pID->m_nValue != Hashes::BtGuid::byteCount )
			{
				nCount += m_pDownload->AddSourceBT( Hashes::BtGuid(), &saPeer.sin_addr, htons( saPeer.sin_port ) );
			}
			else
			{
				Hashes::BtGuid tmp( *static_cast< const Hashes::BtGuid::RawStorage* >( pID->m_pValue ) );
				nCount += m_pDownload->AddSourceBT( tmp, &saPeer.sin_addr, htons( saPeer.sin_port ) );
			}
		}
	}

	return true;
}
