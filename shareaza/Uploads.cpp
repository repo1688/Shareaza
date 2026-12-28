#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Uploads.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "UploadTransfer.h"
#include "UploadTransferHTTP.h"
#include "UploadTransferED2K.h"
#include "UploadTransferBT.h"

#include "Buffer.h"
#include "Transfers.h"
#include "Neighbours.h"
#include "Remote.h"

CUploads Uploads;


//////////////////////////////////////////////////////////////////////
// CUploads construction

CUploads::CUploads()
{
	m_nCount		= 0;
	m_nBandwidth	= 0;
	m_nTorrentSpeed	= 0;
	m_bStable		= FALSE;
	m_nBestSpeed	= 0;
}

CUploads::~CUploads()
{
	Clear( FALSE );
}

//////////////////////////////////////////////////////////////////////
// CUploads clear

void CUploads::Clear(BOOL bMessage)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		(*it++)->Remove( bMessage );
	}

	assert( GetCount( NULL, -1 ) == 0 );
}

//////////////////////////////////////////////////////////////////////
// CUploads counting

uint32_t CUploads::GetCount(CUploadTransfer* pExcept, int32_t nState) const
{
	if ( pExcept == NULL && nState == -1 ) return (uint32_t)m_pList.size();

	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadTransfer* pUpload = *it++;

		if ( pUpload != pExcept )
		{
			switch ( nState )
			{
			case -1:
				nCount++;
				break;
			case -2:
				if ( pUpload->m_nState > upsNull ) nCount++;
				break;
			default:
				if ( pUpload->m_nState == nState ) nCount++;
				break;
			}
		}
	}

	return nCount;
}

uint32_t CUploads::GetTorrentCount(int32_t nState) const
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nProtocol == PROTOCOL_BT )
		{
			switch ( nState )
			{
			case -1:
				nCount++;
				break;
			case -2:
				if ( pUpload->m_nState > upsNull ) nCount++;
				break;
			case -3:
				if ( pUpload->m_nState >= upsUploading ) nCount++;
				break;
			default:
				if ( pUpload->m_nState == nState ) nCount++;
				break;
			}
		}
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CUploads status

void CUploads::SetStable(uint32_t nSpeed)
{
	m_bStable		= TRUE;
	m_nBestSpeed	= std::max( m_nBestSpeed, nSpeed );
}

uint32_t CUploads::GetBandwidth() const
{
	uint32_t nTotal = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		nTotal += (*it++)->GetMeasuredSpeed();
	}

	return nTotal;
}

uint32_t CUploads::GetBandwidthLimit() const
{
	uint32_t nTotal = (uint32_t)std::min( (uint64_t)Settings.Connection.OutSpeed * 128,
		(uint64_t)0xffffffffu ); // Kilobits/s -> Bytes/s
	uint32_t nLimit = Settings.Bandwidth.Uploads;
	if ( nLimit == 0 || nLimit > nTotal ) nLimit = nTotal;

	// Limit if hub mode
	if ( Settings.Uploads.HubUnshare && ( Neighbours.IsG2Hub() || Neighbours.IsG1Ultrapeer() ) )
		nLimit = nLimit / 2;

	// Limit if torrents are active
	if ( UploadQueues.m_pTorrentQueue->m_nMinTransfers )
		nLimit = (uint32_t)std::min( ( (uint64_t)nLimit * Settings.BitTorrent.BandwidthPercentage ) / 100,
			(uint64_t)0xffffffffu );

	return nLimit;
}

//////////////////////////////////////////////////////////////////////
// CUploads per-host limiting

BOOL CUploads::AllowMoreTo(const IN_ADDR* pAddress) const
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nState == upsUploading ||
			 pUpload->m_nState == upsQueued )
		{
			if ( pUpload->m_pHost.sin_addr.s_addr == pAddress->s_addr )
				nCount++;
		}
	}

	return ( nCount <= Settings.Uploads.MaxPerHost );
}

BOOL CUploads::AllowMoreTo(const IN6_ADDR* pAddress) const
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nState == upsUploading ||
			 pUpload->m_nState == upsQueued )
		{
			if ( IN6_ADDR_EQUAL( &pUpload->m_pHostIPv6.sin6_addr, pAddress ) )
				nCount++;
		}
	}

	return ( nCount <= Settings.Uploads.MaxPerHost );
}

BOOL CUploads::CanUploadFileTo(const IN_ADDR* pAddress, const CShareazaFile* pFile) const
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nState == upsUploading ||
			 pUpload->m_nState == upsQueued )
		{
			if ( pUpload->m_pHost.sin_addr.s_addr == pAddress->s_addr )
			{
				nCount++;

				// If we're already uploading this file to this client
				if ( *pUpload == *pFile )
					return FALSE;
			}
		}
	}

	return ( nCount < Settings.Uploads.MaxPerHost );
}

BOOL CUploads::CanUploadFileTo(const IN6_ADDR* pAddress, const CShareazaFile* pFile) const
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nState == upsUploading ||
			 pUpload->m_nState == upsQueued )
		{
			if ( IN6_ADDR_EQUAL( &pUpload->m_pHostIPv6.sin6_addr, pAddress ) )
			{
				nCount++;

				// If we're already uploading this file to this client
				if ( *pUpload == *pFile )
					return FALSE;
			}
		}
	}

	return ( nCount < Settings.Uploads.MaxPerHost );
}

BOOL CUploads::EnforcePerHostLimit(CUploadTransfer* pHit, BOOL bRequest)
{
	uint32_t nCount = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CUploadTransfer* pUpload = *it++;

		if ( pUpload->m_nState == upsUploading ||
			 pUpload->m_nState == upsQueued ||
			 pUpload->m_nState == upsPreQueue )
		{
			if ( pUpload->m_pHost.sin_addr.s_addr == pHit->m_pHost.sin_addr.s_addr )
				nCount++;
		}
	}

	if ( nCount <= Settings.Uploads.MaxPerHost ) return FALSE;

	while ( nCount > Settings.Uploads.MaxPerHost )
	{
		CUploadTransfer* pNewest = NULL;

		for ( auto it = m_pList.begin(); it != m_pList.end(); )
		{
			CUploadTransfer* pUpload = *it++;

			if ( pUpload->m_nState == upsUploading ||
				 pUpload->m_nState == upsQueued ||
				 pUpload->m_nState == upsPreQueue )
			{
				if ( pUpload != pHit && pUpload->m_pHost.sin_addr.s_addr == pHit->m_pHost.sin_addr.s_addr )
				{
					if ( bRequest && pUpload->m_pBaseFile == pHit->m_pBaseFile )
					{
						pNewest = pUpload;
						break;
					}

					if ( pNewest == NULL || pUpload->m_tConnected > pNewest->m_tConnected )
						pNewest = pUpload;
				}
			}
		}

		if ( pNewest == NULL )
			// Drop current connection
			return TRUE;

		if ( bRequest )
		{
			if ( pNewest->m_pBaseFile == pHit->m_pBaseFile && ! pNewest->m_bLive )
			{
				UploadQueues.StealPosition( pHit, pNewest );

				wprintf( L"Closing older upload to %s because it has made a fresh connection.\n", pNewest->m_sAddress.c_str() );
				pNewest->Close( FALSE );
				nCount--;
			}
			else
				// Drop current connection
				return TRUE;
		}
		else
		{
			wprintf( L"Refusing new upload to %s because an earlier connection is still pending.\n", pNewest->m_sAddress.c_str() );
			pNewest->Close( FALSE );
			nCount--;
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CUploads run

void CUploads::OnRun()
{
	CRazaSingleLock oTransfersLock( &Transfers.m_pSection );
	if ( ! oTransfersLock.Lock( 250 ) )
		return;

	CRazaSingleLock oUploadQueuesLock( &UploadQueues.m_pSection );
	if ( ! oUploadQueuesLock.Lock( 250 ) )
		return;

	m_nCount		= 0;
	m_nBandwidth	= 0;

	// Set measured queue speeds to 0
	for ( CUploadQueue* pQueue : UploadQueues.GetList() )
	{
		pQueue->m_nMeasured = 0;
	}
	UploadQueues.m_pTorrentQueue->m_nMeasured = 0;
	UploadQueues.m_pTorrentQueue->m_nMinTransfers = 0;
	UploadQueues.m_pTorrentQueue->m_nMaxTransfers = 0;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadTransfer* pTransfer = *it++;

		uint32_t nMeasured = pTransfer->GetMeasuredSpeed();

		if ( pTransfer->m_nProtocol == PROTOCOL_BT && pTransfer->m_nState != upsNull )
		{
			// This is a torrent transfer
			CUploadTransferBT* pBT = (CUploadTransferBT*)pTransfer;
			if ( ! pBT->m_bInterested || pBT->m_bChoked )
			{
				// Choked- Increment appropriate torrent counter
				UploadQueues.m_pTorrentQueue->m_nMaxTransfers ++;
			}
			else
			{
				// Active torrent. (Uploading or requesting)

				// Increment normal counters
				m_nCount ++;
				m_nBandwidth += nMeasured;

				// Increment torrent counters
				UploadQueues.m_pTorrentQueue->m_nMinTransfers ++;
				UploadQueues.m_pTorrentQueue->m_nMeasured += nMeasured;
			}
		}
		else if ( pTransfer->m_nState == upsUploading )
		{
			// Regular transfer that's uploading

			m_nCount ++;
			m_nBandwidth += nMeasured;

			if ( UploadQueues.Check( pTransfer->m_pQueue ) )
				pTransfer->m_pQueue->m_nMeasured += nMeasured;
		}
	}

	// If there are any active torrents
	if ( UploadQueues.m_pTorrentQueue->m_nMinTransfers )
	{
		// Assign bandwidth to BT
		m_nTorrentSpeed = GetBandwidthLimit() /
			UploadQueues.m_pTorrentQueue->m_nMinTransfers;
	}
	else
	{
		m_nTorrentSpeed = 0;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploads get connection

BOOL CUploads::OnAccept(CConnection* pConnection)
{
	CRazaSingleLock oTransfersLock( &Transfers.m_pSection );
	if ( oTransfersLock.Lock( 250 ) )
	{
		if ( pConnection->StartsWith( _P("GET /remote/") ) ||
			// The user entered the remote page into a browser, but forgot the trailing '/'
			 pConnection->StartsWith( _P("GET /remote HTTP") ) )
		{
			if ( Settings.Remote.Enable )
			{
				if ( new CRemote( pConnection ) )
				{
					return FALSE;
				}
			}
			
			wprintf( L"Rejecting incoming connection from %s, remote interface disabled.\n", pConnection->m_sAddress.c_str() );

			pConnection->SendHTML( IDR_HTML_FILENOTFOUND );
			pConnection->DelayClose( L"Closed connection with neighbour %s." );
			return TRUE;
		}

		if ( CUploadTransfer* pUpload = new CUploadTransferHTTP() )
		{
			for ( auto it = m_pList.begin(); it != m_pList.end(); )
			{
				CUploadTransfer* pTest = *it++;
				if ( pTest->m_pHost.sin_addr.S_un.S_addr == pConnection->m_pHost.sin_addr.S_un.S_addr )
				{
					pTest->m_bLive = FALSE;
				}
			}
			pUpload->AttachTo( pConnection );
			return FALSE;
		}
	}
	else
		wprintf( L"Rejecting %s connection from %s, network core overloaded.\n", L"incoming", pConnection->m_sAddress.c_str() );

	pConnection->SendHTML( IDR_HTML_BUSY );
	pConnection->DelayClose( L"Closed connection with neighbour %s." );
	return TRUE;
}

void CUploads::OnRename(const wchar_t* pszSource, const wchar_t* pszTarget)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
		(*it++)->OnRename( pszSource, pszTarget );
}

//////////////////////////////////////////////////////////////////////
// CUploads add and remove

void CUploads::Add(CUploadTransfer* pUpload)
{
	assert( std::find( m_pList.begin(), m_pList.end(), pUpload ) == m_pList.end() );
	m_pList.push_front( pUpload );
}

void CUploads::Remove(CUploadTransfer* pUpload)
{
	auto it = std::find( m_pList.begin(), m_pList.end(), pUpload );
	assert( it != m_pList.end() );
	m_pList.erase( it );
}
