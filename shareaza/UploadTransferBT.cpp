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
	, m_bInterested		( false )
	, m_bChoked			( true )
	, m_nRandomUnchoke	( 0 )
	, m_tRandomUnchoke	( 0 )
{
	assert( pClient != nullptr );
	assert( pDownload != nullptr );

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
	assert( m_pClient == nullptr );
	assert( m_pDownload == nullptr );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT choking

void CUploadTransferBT::SetChoke(bool bChoke)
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

}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT close

void CUploadTransferBT::Close(const wchar_t* pszReason)
{
	if ( m_pClient != nullptr )
	{
		m_pClient->m_pUploadTransfer = nullptr;
		m_pClient->Close();
		m_pClient = nullptr;
	}

	CloseFile();

	if ( m_pDownload != nullptr ) m_pDownload->RemoveUpload( this );
	m_pDownload = nullptr;

	m_oRequested.clear();
	m_oServed.clear();

	CUploadTransfer::Close( pszReason );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT bandwidth

uint32_t CUploadTransferBT::GetMeasuredSpeed()
{
	// Return if there is no client
	if ( m_pClient == nullptr ) return 0;

	// Calculate Output
	m_pClient->MeasureOut();

	// Return calculated speed
	return m_pClient->m_mOutput.nMeasure;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT connection event

bool CUploadTransferBT::OnConnected()
{
	m_pClient->m_mOutput.pLimit = &Uploads.m_nTorrentSpeed;
	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT run event

bool CUploadTransferBT::OnRun()
{
	if ( m_nState >= upsRequest && ! m_bChoked ) return ServeRequests();
	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT interest flag

bool CUploadTransferBT::OnInterested(CBTPacket* /*pPacket*/)
{
	if ( m_bInterested ) return true;
	m_bInterested = true;
	return true;
}

bool CUploadTransferBT::OnUninterested(CBTPacket* /*pPacket*/)
{
	if ( ! m_bInterested ) return true;
	if ( m_pDownload->IsSeeding() )
	{
		Close(); // Remove from upload queue
		return false; // Don't read the rest of buffer
	}
	m_bInterested = false;
	m_nState = upsReady;
	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT request management

bool CUploadTransferBT::OnRequest(CBTPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 4 * 3 ) return true;
	if ( m_bChoked ) return true;

	uint64_t nIndex	= pPacket->ReadLongBE();
	uint64_t nOffset	= pPacket->ReadLongBE();
	uint64_t nLength	= pPacket->ReadLongBE();

	nOffset += nIndex * m_pDownload->m_pTorrent.m_nBlockSize;

	if ( nLength > Settings.BitTorrent.RequestLimit )
	{
		// error
		Close();
		return false;
	}

	if ( nOffset + nLength > m_oFile.m_nSize )
	{
		// error
		Close();
		return false;
	}

	if ( std::find_first_of( m_oRequested.begin(), m_oRequested.end(), m_oServed.begin(), m_oServed.end() )
		!= m_oRequested.end() ) return true;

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

bool CUploadTransferBT::OnCancel(CBTPacket* pPacket)
{
	if ( pPacket->GetRemaining() < 4 * 3 ) return true;

	uint64_t nIndex	= pPacket->ReadLongBE();
	uint64_t nOffset	= pPacket->ReadLongBE();
	uint64_t nLength	= pPacket->ReadLongBE();

	nOffset += nIndex * m_pDownload->m_pTorrent.m_nBlockSize;

	m_oRequested.erase( Fragments::Fragment( nOffset, nOffset + nLength ) );

	if ( m_pDownload->IsSeeding() )
	{
		Close(); // Remove from upload queue
		return false; // Don't read the rest of buffer
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT file access

bool CUploadTransferBT::OpenFile()
{
	assert( m_nState == upsRequest || m_nState == upsUploading );
	assert( m_pBaseFile != nullptr );

	if ( IsFileOpen() ) return true;

	if ( m_pClient && Downloads.Check( m_pClient->m_pDownload ) )
	{
		// TODO: Change to CUploadTransfer::RequestPartial(CDownload* pDownload) ?
		CFragmentedFile* pFile = m_pClient->m_pDownload->GetFile();
		if ( pFile )
		{
			AttachFile( pFile );
			return true;
		}

		// HACK: Open from disk (replace this with SeedTorrent in OnDownloadComplete)
		if ( m_pClient->m_pDownload->IsSeeding() )
		{
			CFragmentedFile* pSeedingFile = new CFragmentedFile;
			if ( pSeedingFile )
			{
				if ( pSeedingFile->Open( m_pClient->m_pDownload->m_pTorrent, false ) )
				{
					AttachFile( pSeedingFile );
					return true;
				}
				pSeedingFile->Release();
			}
		}
	}
	// else Something wrong...

	Close();

	return false;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferBT serving

bool CUploadTransferBT::ServeRequests()
{
	assert( m_nState == upsRequest || m_nState == upsUploading );
	assert( m_pBaseFile != nullptr );

	if ( m_bChoked ) return true;

	// Queue several pieces at once instead of waiting for the libuv poll loop
	// after every single 16 KiB block. Without pipelining, each block paid one
	// event-loop/writable round trip and capped throughput near 3 MB/s on LAN.
	const uint32_t nBufferLimit = std::max< uint32_t >( 512 * 1024, Settings.BitTorrent.RequestSize * 8 );

	for ( ;; )
	{
		if ( m_pClient->GetOutputLength() > nBufferLimit )
			return true;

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
			if ( ! OpenFile() ) return false;

			CBuffer pBuffer;
			pBuffer.EnsureBuffer( (size_t)m_nLength );

			uint64_t nRead = 0;
			if ( ! ReadFile( m_nOffset + m_nPosition, pBuffer.m_pBuffer, m_nLength, &nRead ) )
				return false;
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
				return true;
		}
		else
		{
			m_nState = upsRequest;
			return true;
		}
	}
}

