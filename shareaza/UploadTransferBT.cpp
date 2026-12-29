#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTClient.h"
#include "BTPacket.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadTransferBT.h"
#include "Uploads.h"
#include "UploadFile.h"
#include "UploadFiles.h"
#include "UploadTransferBT.h"
#include "FragmentedFile.h"
#include "TransferFile.h"
#include "Buffer.h"


//////////////////////////////////////////////////////////////////////
// CUploadTransferBT construction

CUploadTransferBT::CUploadTransferBT(CBTClient* pClient, CDownload* pDownload)
	: CUploadTransfer( PROTOCOL_BT )
	, m_pClient			( pClient )
	, m_pDownload		( pDownload )
	, m_bInterested		( FALSE )
	, m_bChoked			( TRUE )
	, m_nRandomUnchoke	( 0 )
	, m_tRandomUnchoke	( 0 )
{
	assert( pClient != NULL );
	assert( pDownload != NULL );

	m_pHost				= pClient->m_pHost;
	m_sAddress			= pClient->m_sAddress;
	// GeoIP removed: no country update

	m_sUserAgent		= pClient->m_sUserAgent;
	m_bClientExtended	= pClient->m_bClientExtended;
	m_nState			= upsReady;

	RequestPartial( m_pDownload );
	m_pDownload->AddUpload( this );
}

CUploadTransferBT::~CUploadTransferBT()
{
	assert( m_pClient == NULL );
	assert( m_pDownload == NULL );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT choking

void CUploadTransferBT::SetChoke(BOOL bChoke)
{
	// Sort transfers- keep active ones near the head (Top of the list in the uploads window)
	if ( ! bChoke ) UploadFiles.MoveToHead( this );

	// If we have not changed state, just return
	if ( m_bChoked == bChoke ) return;

	// Update state
	m_bChoked = bChoke;

	m_oRequested.clear();
	m_oServed.clear();

	if ( bChoke )
	{
		m_nState = upsReady;
		UploadFiles.MoveToTail( this );

		m_pClient->Choke();
	}
	else
	{
		m_pClient->UnChoke();
	}

	wprintf( L"%s upload to %s\n", bChoke ? L"Choking" : L"Unchoking", m_sAddress.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT close

void CUploadTransferBT::Close(const wchar_t* pszReason)
{
	if ( m_pClient != NULL )
	{
		if ( Settings.General.DebugBTSources )
			wprintf( L"Closing BT upload connection: %s\n", m_pClient->m_sAddress.c_str() );
		m_pClient->m_pUploadTransfer = NULL;
		m_pClient->Close();
		m_pClient = NULL;
	}

	CloseFile();

	if ( m_pDownload != NULL ) m_pDownload->RemoveUpload( this );
	m_pDownload = NULL;

	m_oRequested.clear();
	m_oServed.clear();

	CUploadTransfer::Close( pszReason );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT bandwidth

uint32_t CUploadTransferBT::GetMeasuredSpeed()
{
	// Return if there is no client
	if ( m_pClient == NULL ) return 0;

	// Calculate Output
	m_pClient->MeasureOut();

	// Return calculated speed
	return m_pClient->m_mOutput.nMeasure;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT connection event

BOOL CUploadTransferBT::OnConnected()
{
	m_pClient->m_mOutput.pLimit = &Uploads.m_nTorrentSpeed;
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT run event

BOOL CUploadTransferBT::OnRun()
{
	if ( m_nState >= upsRequest && ! m_bChoked ) return ServeRequests();
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT interest flag

BOOL CUploadTransferBT::OnInterested(CBTPacket* /*pPacket*/)
{
	if ( m_bInterested ) return TRUE;
	m_bInterested = TRUE;
	return TRUE;
}

BOOL CUploadTransferBT::OnUninterested(CBTPacket* /*pPacket*/)
{
	if ( ! m_bInterested ) return TRUE;
	if ( m_pDownload->IsSeeding() )
	{
		Close(); // Remove from upload queue
		return FALSE; // Don't read the rest of buffer
	}
	m_bInterested = FALSE;
	m_nState = upsReady;
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT request management

BOOL CUploadTransferBT::OnRequest(CBTPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 4 * 3 ) return TRUE;
	if ( m_bChoked ) return TRUE;

	QWORD nIndex	= pPacket->ReadLongBE();
	QWORD nOffset	= pPacket->ReadLongBE();
	QWORD nLength	= pPacket->ReadLongBE();

	nOffset += nIndex * m_pDownload->m_pTorrent.m_nBlockSize;

	if ( nLength > Settings.BitTorrent.RequestLimit )
	{
		// error
		wprintf( L"CUploadTransferBT::OnRequest(): Request size %I64i is too large\n", nLength );
		Close();
		return FALSE;
	}

	if ( nOffset + nLength > m_oFile.m_nSize )
	{
		// error
		wprintf( L"CUploadTransferBT::OnRequest(): Request through %I64i > %I64i\n", nLength, m_oFile.m_nSize );
		Close();
		return FALSE;
	}

	if ( std::find_first_of( m_oRequested.begin(), m_oRequested.end(), m_oServed.begin(), m_oServed.end() )
		!= m_oRequested.end() ) return TRUE;

	m_oRequested.push_back( Fragments::Fragment( nOffset, nOffset + nLength ) );

	if ( m_nState == upsReady )
	{
		m_nState = upsRequest;

		AllocateBaseFile();

		if ( m_pBaseFile->m_nRequests++ == 0 )
		{
			wprintf( L"Uploading file \"%s\" to host %s...\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );

			PostCoreEvent( CORE_NOW_UPLOADING, 0, (uintptr_t)new std::wstring( m_pBaseFile->m_sPath ) );
		}
	}

	return ServeRequests();
}

BOOL CUploadTransferBT::OnCancel(CBTPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 4 * 3 ) return TRUE;

	QWORD nIndex	= pPacket->ReadLongBE();
	QWORD nOffset	= pPacket->ReadLongBE();
	QWORD nLength	= pPacket->ReadLongBE();

	nOffset += nIndex * m_pDownload->m_pTorrent.m_nBlockSize;

	m_oRequested.erase( Fragments::Fragment( nOffset, nOffset + nLength ) );

	if ( m_pDownload->IsSeeding() )
	{
		Close(); // Remove from upload queue
		return FALSE; // Don't read the rest of buffer
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT file access

BOOL CUploadTransferBT::OpenFile()
{
	assert( m_nState == upsRequest || m_nState == upsUploading );
	assert( m_pBaseFile != NULL );

	if ( IsFileOpen() ) return TRUE;

	if ( m_pClient && Downloads.Check( m_pClient->m_pDownload ) )
	{
		// TODO: Change to CUploadTransfer::RequestPartial(CDownload* pDownload) ?
		CFragmentedFile* pFile = m_pClient->m_pDownload->GetFile();
		if ( pFile )
		{
			AttachFile( pFile );
			return TRUE;
		}

		// HACK: Open from disk (replace this with SeedTorrent in OnDownloadComplete)
		if ( m_pClient->m_pDownload->IsSeeding() )
		{
			CFragmentedFile* pSeedingFile = new CFragmentedFile;
			if ( pSeedingFile )
			{
				if ( pSeedingFile->Open( m_pClient->m_pDownload->m_pTorrent, FALSE ) )
				{
					AttachFile( pSeedingFile );
					return TRUE;
				}
				pSeedingFile->Release();
			}
		}
	}
	// else Something wrong...

	wprintf( L"Can't open \"%s\" to upload to host %s due to disk or file error.\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );

	Close();

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT serving

BOOL CUploadTransferBT::ServeRequests()
{
	assert( m_nState == upsRequest || m_nState == upsUploading );
	assert( m_pBaseFile != NULL );

	if ( m_bChoked ) return TRUE;

	// Queue several pieces at once instead of waiting for the libuv poll loop
	// after every single 16 KiB block. Without pipelining, each block paid one
	// event-loop/writable round trip and capped throughput near 3 MB/s on LAN.
	const DWORD nBufferLimit = std::max< DWORD >( 512 * 1024, Settings.BitTorrent.RequestSize * 8 );

	for ( ;; )
	{
		if ( m_pClient->GetOutputLength() > nBufferLimit )
			return TRUE;

		while ( ! m_oRequested.empty() && ( m_nLength == SIZE_UNKNOWN || m_nLength == 0 ) )
		{
			if ( std::find( m_oServed.begin(), m_oServed.end(), *m_oRequested.begin() ) == m_oServed.end()
				// This should be redundant
				&& m_oRequested.begin()->begin() < m_oFile.m_nSize
				&& m_oRequested.begin()->end() <= m_oFile.m_nSize )
			{
				m_nOffset = m_oRequested.begin()->begin();
				m_nLength = m_oRequested.begin()->size();
				m_nPosition = 0;
			}
			m_oRequested.pop_front();
		}

		if ( m_nLength != SIZE_UNKNOWN && m_nLength != 0 && m_pDownload->m_pTorrent.m_nBlockSize != 0 )
		{
			if ( ! OpenFile() ) return FALSE;

			CBuffer pBuffer;
			pBuffer.EnsureBuffer( (size_t)m_nLength );

			QWORD nRead = 0;
			if ( ! ReadFile( m_nOffset + m_nPosition, pBuffer.m_pBuffer, m_nLength, &nRead ) )
				return FALSE;
			pBuffer.m_nLength = (uint32_t)nRead;

			m_pClient->Piece(
				(uint32_t)( m_nOffset / m_pDownload->m_pTorrent.m_nBlockSize ),
				(uint32_t)( m_nOffset % m_pDownload->m_pTorrent.m_nBlockSize ),
				pBuffer.m_nLength, pBuffer.m_pBuffer );

			m_nPosition += m_nLength;
			m_nUploaded += m_nLength;
			m_pDownload->m_nTorrentUploaded += m_nLength;
			m_pDownload->m_pTorrent.m_nTotalUpload += m_nLength;

			m_oServed.push_back( Fragments::Fragment( m_nOffset, m_nOffset + m_nLength ) );
			// m_oServed is a linear queue used only to suppress duplicate
			// requests; bounding it keeps the O(N) duplicate checks cheap.
			while ( m_oServed.size() > 256 )
				m_oServed.pop_front();
			m_pBaseFile->AddFragment( m_nOffset, m_nLength );

			m_nState	= upsUploading;
			m_nLength	= SIZE_UNKNOWN;
			if ( m_oRequested.empty() )
				return TRUE;
		}
		else
		{
			m_nState = upsRequest;
			return TRUE;
		}
	}
}

