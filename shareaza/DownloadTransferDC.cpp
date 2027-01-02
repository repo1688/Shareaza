#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DCClient.h"
#include "DCNeighbour.h"
#include "Download.h"
#include "DownloadTransfer.h"
#include "DownloadTransferDC.h"
#include "DownloadSource.h"
#include "Library.h"
#include "Neighbour.h"
#include "Neighbours.h"
#include "Network.h"
#include "Transfers.h"

CDownloadTransferDC::CDownloadTransferDC(CDownloadSource* pSource, CDCClient* pClient)
	: CDownloadTransfer( pSource, PROTOCOL_DC )
	, m_pClient( pClient )
	, m_nTigerLength( SIZE_UNKNOWN )
{
	SetState( dtsConnecting );

	m_sQueueName = protocolNames[ m_nProtocol ];
}

CDownloadTransferDC::~CDownloadTransferDC()
{
	assert( m_pClient == nullptr );
}

bool CDownloadTransferDC::IsIdle() const
{
	return ( m_nState == dtsBusy );
}

void CDownloadTransferDC::AttachTo(CConnection* pConnection)
{
	assert( m_pClient == nullptr );

	m_pClient = static_cast< CDCClient* >( pConnection );

	m_sUserAgent	= m_pClient->GetUserAgent();
	m_pHost			= m_pClient->m_pHost;
	m_sAddress		= m_pClient->m_sAddress;
	// GeoIP removed: no country update

	m_pSource->m_sServer		= m_sUserAgent;
	m_pSource->m_sCountry		= m_sCountry;
	m_pSource->m_sCountryName	= m_sCountryName;

	m_pClient->AttachDownload( this );
}

bool CDownloadTransferDC::Initiate()
{
	assert( m_pClient == nullptr );
	assert( m_nState == dtsNull );

	return false;
}

void CDownloadTransferDC::Close(TRISTATE bKeepSource, uint32_t nRetryAfter)
{
	if ( CDCClient* pClient = m_pClient )
	{
		m_pClient = nullptr;

		pClient->OnDownloadClose();
	}

	CDownloadTransfer::Close( bKeepSource, nRetryAfter );
}

uint32_t CDownloadTransferDC::GetMeasuredSpeed()
{
	if ( m_pClient == nullptr )
		return 0;

	m_pClient->MeasureIn();

	return m_pClient->m_mInput.nMeasure;
}

bool CDownloadTransferDC::SubtractRequested(Fragments::List& ppFragments) const
{
	if ( m_nOffset != SIZE_UNKNOWN && m_nLength != SIZE_UNKNOWN &&
		( m_nState == dtsRequesting || m_nState == dtsDownloading ) )
	{
		ppFragments.erase( Fragments::Fragment( m_nOffset, m_nOffset + m_nLength ) );
		return true;
	}
	return false;
}

bool CDownloadTransferDC::OnConnected()
{
	assert( m_pClient != nullptr );
	assert( m_pSource != nullptr );

	m_sUserAgent	= m_pClient->GetUserAgent();
	m_pHost			= m_pClient->m_pHost;
	m_sAddress		= m_pClient->m_sAddress;
	// GeoIP removed: no country update

	m_pSource->m_sServer		= m_sUserAgent;
	m_pSource->m_sCountry		= m_sCountry;
	m_pSource->m_sCountryName	= m_sCountryName;

	if ( ! m_pDownload->PrepareFile() )
	{
		Close( TRI_TRUE );
		return false;
	}

	return StartNextFragment();
}

void CDownloadTransferDC::OnDropped()
{
	if ( m_nState == dtsQueued )
	{
	}
	else
	{

		Close( TRI_UNKNOWN );
	}
}

bool CDownloadTransferDC::OnRun()
{
	if ( ! CDownloadTransfer::OnRun() )
		return false;

	uint64_t tNow = uv_hrtime();

	switch ( m_nState )
	{
	case dtsConnecting:
		if ( tNow > m_tConnected + (uint64_t)Settings.Connection.TimeoutConnect * 1000000ull )
		{
			Close( TRI_TRUE );
			return false;
		}
		break;

	case dtsRequesting:
		if ( tNow > m_tRequest + (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			Close( TRI_TRUE );
			return false;
		}
		break;

	case dtsDownloading:
	case dtsFlushing:
	case dtsTiger:
		if ( tNow > m_mInput.tLast + (uint64_t)Settings.Connection.TimeoutTraffic * 1000000ull )
		{
			Close( TRI_TRUE );
			return false;
		}
		break;

	case dtsQueued:
		if ( tNow > m_tRequest + (uint64_t)Settings.DC.ReAskTime * 1000000ull )
		{
			m_tRequest = tNow;

			if ( m_pClient->IsOnline() )
				return StartNextFragment();
			else
				return m_pClient->Connect();
		}
		break;
	}

	return true;
}

bool CDownloadTransferDC::OnRead()
{
	assert( m_pClient );

	m_mInput.tLast = m_pClient->m_mInput.tLast;

	switch ( m_nState )
	{
	case dtsDownloading:
		return ReadContent();

	case dtsTiger:
		return ReadTiger();
	}

	return true;
}

bool CDownloadTransferDC::ReadContent()
{
	std::lock_guard< std::recursive_mutex > pInputSectionLock( *m_pClient->InputSection() );
	CBuffer* pInput = m_pClient->GetInput();
	uint64_t nLength = std::min( (uint64_t)pInput->m_nLength, m_nLength - m_nPosition );

	bool bSubmit = m_pDownload->SubmitData( m_nOffset + m_nPosition,
		pInput->m_pBuffer, nLength );

	pInput->Clear();

	m_nPosition += nLength;
	m_nDownloaded += nLength;

	if ( ! bSubmit )
	{
		bool bUseful = m_pDownload->IsRangeUsefulEnough( this,
			m_nOffset + m_nPosition, m_nLength - m_nPosition );
		if ( ! bUseful )
		{
			Close( TRI_TRUE );
			return false;
		}
	}

	if ( m_nPosition >= m_nLength )
	{
		m_pSource->AddFragment( m_nOffset, m_nLength );

		if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
		{
			m_pDownload->SetSize( m_nLength );
			m_pDownload->MakeComplete();
		}

		return StartNextFragment();
	}

	return true;
}

bool CDownloadTransferDC::ReadTiger()
{
	assert( m_nTigerLength != 0 && m_nTigerLength != SIZE_UNKNOWN );

	std::lock_guard< std::recursive_mutex > pInputSectionLock( *m_pClient->InputSection() );
	CBuffer* pInput = m_pClient->GetInput();

	if ( pInput->m_nLength < m_nTigerLength )
		// Not yet
		return true;

	bool bTiger = m_pDownload->SetTigerTree( pInput->m_pBuffer, pInput->m_nLength, true );

	pInput->Clear();

	if ( ! bTiger )
	{
		Close( TRI_FALSE );
		return false;
	}

	return StartNextFragment();
}

bool CDownloadTransferDC::OnDownload(const std::string& strType, const std::string& strFilename, uint64_t nOffset, uint64_t nLength, const std::string& strOptions)
{
	assert( m_pClient );

	m_pClient->m_mInput.pLimit = &m_nBandwidth;
	m_pClient->m_mOutput.pLimit	= &Settings.Bandwidth.Request;

	bool bZip = ( strOptions.find("ZL1") != std::string::npos );

	m_nLength = std::min( nLength, m_nLength );

	if ( strFilename.substr( 0, 4 ) == "TTH/" )
	{
		Hashes::TigerHash oTiger;
		if ( ! oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
		{
			// Invalid TigerTree hash encoding
			Close( TRI_FALSE );
			return false;
		}

		if ( m_pDownload && ! validAndEqual( m_pDownload->m_oTiger, oTiger ) )
		{
			// Wrong file
			Close( TRI_FALSE );
			return false;
		}
	}

	if ( strType == "file" )
	{
		if ( m_nOffset != nOffset || bZip )
		{
			// Invalid parameters
			Close( TRI_FALSE );
			return false;
		}

		SetState( dtsDownloading );

		m_pSource->SetLastSeen();
		m_pSource->m_nFailures = 0;
		m_pSource->m_nBusyCount = 0;

		return true;
	}
	else if ( strType == "tthl" )
	{
		if ( nOffset != 0 || nLength == 0 || nLength == SIZE_UNKNOWN || bZip )
		{
			// Invalid parameters
			Close( TRI_FALSE );
			return false;
		}

		m_nTigerLength = nLength;

		SetState( dtsTiger );

		m_pSource->SetLastSeen();
		m_pSource->m_nFailures = 0;
		m_pSource->m_nBusyCount = 0;

		return true;
	}

	// Unsupported
	Close( TRI_FALSE );
	return false;
}

bool CDownloadTransferDC::OnQueue(int32_t nQueue)
{
	assert( m_pClient );

	m_pSource->SetLastSeen();

	m_nOffset	= SIZE_UNKNOWN;
	m_nPosition	= 0;

	SetState( dtsQueued );

	m_tRequest	= uv_hrtime();

	m_nQueuePos	= nQueue;
	m_nQueueLen	= 0;	// TODO: Read total upload slots

	if ( Settings.Downloads.QueueLimit && m_nQueuePos > Settings.Downloads.QueueLimit )
	{
		Close( TRI_FALSE );
		return false;
	}

	return true;
}

bool CDownloadTransferDC::OnBusy()
{
	assert( m_pClient );

	m_pSource->SetLastSeen();
	m_pSource->m_nBusyCount++;

	Close( TRI_TRUE );
	return true;
}

bool CDownloadTransferDC::OnError()
{
	assert( m_pClient );

	Close( TRI_FALSE );
	return true;
}

bool CDownloadTransferDC::StartNextFragment()
{
	assert( m_pClient );

	assert( this != nullptr );
	if ( this == nullptr ) return false;

	m_nOffset = SIZE_UNKNOWN;
	m_nPosition = 0;
	m_bWantBackwards = false;

	std::wstring sName;
	if ( m_pDownload->m_oTiger )
		sName = L"TTH/" + m_pDownload->m_oTiger.toString();
	else
		sName = m_pSource->m_sName;

	if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
	{
		m_nOffset = 0;
		m_nLength = SIZE_UNKNOWN;

		SetState( dtsRequesting );
		m_tRequest = uv_hrtime();

		m_pClient->SendCommand( L"$ADCGET file " + sName + L" 0 -1|" );

		return true;
	}
	else if ( m_pDownload->m_oTiger && m_pDownload->NeedTigerTree() )
	{
		// Requesting TigerTree
		m_nOffset = 0;
		m_nLength = SIZE_UNKNOWN;

		SetState( dtsRequesting );
		m_tRequest = uv_hrtime();

		m_pClient->SendCommand( L"$ADCGET tthl " + sName + L" 0 -1|" );

		return true;
	}
	else if ( m_pDownload->GetFragment( this ) )
	{
		// Downloading
		ChunkifyRequest( &m_nOffset, &m_nLength, Settings.Downloads.ChunkSize, true );

		SetState( dtsRequesting );
		m_tRequest = uv_hrtime();

		std::wstring sRequest;
		sRequest = std::format( L"$ADCGET file {} {} {}|",  sName.c_str(),  m_nOffset,  m_nLength  );
		m_pClient->SendCommand( sRequest );

		return true;
	}
	else
	{
		if ( m_pSource )
			m_pSource->SetAvailableRanges( nullptr );

		SetState( dtsBusy );

		Close( TRI_TRUE );
		return false;
	}
}
