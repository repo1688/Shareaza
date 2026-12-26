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
	assert( m_pClient == NULL );
}

BOOL CDownloadTransferDC::IsIdle() const
{
	return ( m_nState == dtsBusy );
}

void CDownloadTransferDC::AttachTo(CConnection* pConnection)
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient == NULL );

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

BOOL CDownloadTransferDC::Initiate()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient == NULL );
	assert( m_nState == dtsNull );

	/*theApp.Message( MSG_INFO, IDS_DOWNLOAD_CONNECTING,
		(LPCTSTR)CString( inet_ntoa( m_pSource->m_pServerAddress ) ),
		m_pSource->m_nServerPort,
		(LPCTSTR)m_pDownload->GetDisplayName() );

	m_pClient = DCClients.Connect( this );
	if ( ! m_pClient )
	{
		Close( TRI_FALSE );
		return FALSE;
	}

	if ( m_pClient->m_nState == nrsNull )
	{
		delete m_pClient;
		m_pClient = NULL;
		Close( TRI_TRUE, 10 );	// Wait 10 seconds for completing connection to hub
		return FALSE;
	}

	SetState( dtsConnecting );
	m_tConnected = GetTickCount();*/

	return FALSE;
}

void CDownloadTransferDC::Close(TRISTATE bKeepSource, uint32_t nRetryAfter)
{
	ASSUME_LOCK( Transfers.m_pSection );

	if ( CDCClient* pClient = m_pClient )
	{
		m_pClient = NULL;

		pClient->OnDownloadClose();
	}

	CDownloadTransfer::Close( bKeepSource, nRetryAfter );
}

uint32_t CDownloadTransferDC::GetMeasuredSpeed()
{
	if ( m_pClient == NULL )
		return 0;

	m_pClient->MeasureIn();

	return m_pClient->m_mInput.nMeasure;
}

BOOL CDownloadTransferDC::SubtractRequested(Fragments::List& ppFragments) const
{
	if ( m_nOffset != SIZE_UNKNOWN && m_nLength != SIZE_UNKNOWN &&
		( m_nState == dtsRequesting || m_nState == dtsDownloading ) )
	{
		ppFragments.erase( Fragments::Fragment( m_nOffset, m_nOffset + m_nLength ) );
		return TRUE;
	}
	return FALSE;
}

BOOL CDownloadTransferDC::OnConnected()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient != NULL );
	assert( m_pSource != NULL );

	m_sUserAgent	= m_pClient->GetUserAgent();
	m_pHost			= m_pClient->m_pHost;
	m_sAddress		= m_pClient->m_sAddress;
	// GeoIP removed: no country update

	m_pSource->m_sServer		= m_sUserAgent;
	m_pSource->m_sCountry		= m_sCountry;
	m_pSource->m_sCountryName	= m_sCountryName;

	wprintf( L"Download connection to %s established.\n", m_sAddress.c_str() );

	if ( ! m_pDownload->PrepareFile() )
	{
		Close( TRI_TRUE );
		return FALSE;
	}

	return StartNextFragment();
}

void CDownloadTransferDC::OnDropped()
{
	if ( m_nState == dtsQueued )
	{
		wprintf( L"Staying in queue for \"%s\".\n", m_pDownload->GetDisplayName().c_str() );
	}
	else
	{
		wprintf( L"Download connection to %s was lost.\n", m_sAddress.c_str() );

		Close( TRI_UNKNOWN );
	}
}

BOOL CDownloadTransferDC::OnRun()
{
	if ( ! CDownloadTransfer::OnRun() )
		return FALSE;

	uint32_t tNow = GetTickCount();

	switch ( m_nState )
	{
	case dtsConnecting:
		if ( tNow > m_tConnected + Settings.Connection.TimeoutConnect )
		{
			wprintf( L"Timed out connecting to %s.\n", m_sAddress.c_str() );
			Close( TRI_TRUE );
			return FALSE;
		}
		break;

	case dtsRequesting:
		if ( tNow > m_tRequest + Settings.Connection.TimeoutHandshake )
		{
			wprintf( L"Download request to %s timed out, closing connection.\n", m_sAddress.c_str() );
			Close( TRI_TRUE );
			return FALSE;
		}
		break;

	case dtsDownloading:
	case dtsFlushing:
	case dtsTiger:
		if ( tNow > m_mInput.tLast + Settings.Connection.TimeoutTraffic )
		{
			wprintf( L"Closing download connection %s due to lack of traffic.\n", m_sAddress.c_str() );
			Close( TRI_TRUE );
			return FALSE;
		}
		break;

	case dtsQueued:
		if ( tNow > m_tRequest + Settings.DC.ReAskTime )
		{
			m_tRequest = tNow;

			if ( m_pClient->IsOnline() )
				return StartNextFragment();
			else
				return m_pClient->Connect();
		}
		break;
	}

	return TRUE;
}

BOOL CDownloadTransferDC::OnRead()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient );

	m_mInput.tLast = m_pClient->m_mInput.tLast;

	switch ( m_nState )
	{
	case dtsDownloading:
		return ReadContent();

	case dtsTiger:
		return ReadTiger();
	}

	return TRUE;
}

BOOL CDownloadTransferDC::ReadContent()
{
	CLockedBuffer pInput( m_pClient->GetInput() );
	QWORD nLength = std::min( (QWORD)pInput->m_nLength, m_nLength - m_nPosition );

	BOOL bSubmit = m_pDownload->SubmitData( m_nOffset + m_nPosition,
		pInput->m_pBuffer, nLength );

	pInput->Clear();

	m_nPosition += nLength;
	m_nDownloaded += nLength;

	if ( ! bSubmit )
	{
		BOOL bUseful = m_pDownload->IsRangeUsefulEnough( this,
			m_nOffset + m_nPosition, m_nLength - m_nPosition );
		if ( ! bUseful )
		{
			wprintf( L"Fragment shortened, closing connection to %s.\n", m_sAddress.c_str() );
			Close( TRI_TRUE );
			return FALSE;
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

	return TRUE;
}

BOOL CDownloadTransferDC::ReadTiger()
{
	assert( m_nTigerLength != 0 && m_nTigerLength != SIZE_UNKNOWN );

	CLockedBuffer pInput( m_pClient->GetInput() );

	if ( pInput->m_nLength < m_nTigerLength )
		// Not yet
		return TRUE;

	BOOL bTiger = m_pDownload->SetTigerTree( pInput->m_pBuffer, pInput->m_nLength, TRUE );

	pInput->Clear();

	if ( ! bTiger )
	{
		Close( TRI_FALSE );
		return FALSE;
	}

	return StartNextFragment();
}

BOOL CDownloadTransferDC::OnDownload(const std::string& strType, const std::string& strFilename, QWORD nOffset, QWORD nLength, const std::string& strOptions)
{
	assert( m_pClient );

	m_pClient->m_mInput.pLimit = &m_nBandwidth;
	m_pClient->m_mOutput.pLimit	= &Settings.Bandwidth.Request;

	BOOL bZip = ( strOptions.find("ZL1") != std::string::npos );

	m_nLength = std::min( nLength, m_nLength );

	if ( strFilename.substr( 0, 4 ) == "TTH/" )
	{
		Hashes::TigerHash oTiger;
		if ( ! oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
		{
			// Invalid TigerTree hash encoding
			Close( TRI_FALSE );
			return FALSE;
		}

		if ( m_pDownload && ! validAndEqual( m_pDownload->m_oTiger, oTiger ) )
		{
			// Wrong file
			Close( TRI_FALSE );
			return FALSE;
		}
	}

	if ( strType == "file" )
	{
		if ( m_nOffset != nOffset || bZip )
		{
			// Invalid parameters
			Close( TRI_FALSE );
			return FALSE;
		}

		SetState( dtsDownloading );

		m_pSource->SetLastSeen();
		m_pSource->m_nFailures = 0;
		m_pSource->m_nBusyCount = 0;

		return TRUE;
	}
	else if ( strType == "tthl" )
	{
		if ( nOffset != 0 || nLength == 0 || nLength == SIZE_UNKNOWN || bZip )
		{
			// Invalid parameters
			Close( TRI_FALSE );
			return FALSE;
		}

		m_nTigerLength = nLength;

		SetState( dtsTiger );

		m_pSource->SetLastSeen();
		m_pSource->m_nFailures = 0;
		m_pSource->m_nBusyCount = 0;

		return TRUE;
	}

	// Unsupported
	Close( TRI_FALSE );
	return FALSE;
}

BOOL CDownloadTransferDC::OnQueue(int32_t nQueue)
{
	assert( m_pClient );

	m_pSource->SetLastSeen();

	m_nOffset	= SIZE_UNKNOWN;
	m_nPosition	= 0;

	SetState( dtsQueued );

	m_tRequest	= GetTickCount();

	m_nQueuePos	= nQueue;
	m_nQueueLen	= 0;	// TODO: Read total upload slots

	if ( Settings.Downloads.QueueLimit && m_nQueuePos > Settings.Downloads.QueueLimit )
	{
		wprintf( L"Dropping download source %s for \"%s\" because queue position %i is too high.\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str(), m_nQueuePos );
		Close( TRI_FALSE );
		return FALSE;
	}

	wprintf( L"Download host %s is busy, waiting in queue at position #%i of %i (\"%s\").\n", m_sAddress.c_str(), m_nQueuePos, m_nQueueLen, m_sQueueName.c_str() );
	return TRUE;
}

BOOL CDownloadTransferDC::OnBusy()
{
	assert( m_pClient );

	m_pSource->SetLastSeen();
	m_pSource->m_nBusyCount++;

	wprintf( L"Download host %s is busy, retrying in %i seconds.\n", m_sAddress.c_str(), Settings.Downloads.RetryDelay / 1000 );
	Close( TRI_TRUE );
	return TRUE;
}

BOOL CDownloadTransferDC::OnError()
{
	assert( m_pClient );

	wprintf( L"Download host %s does not have the file \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
	Close( TRI_FALSE );
	return TRUE;
}

BOOL CDownloadTransferDC::StartNextFragment()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient );

	assert( this != NULL );
	if ( this == NULL ) return FALSE;

	m_nOffset = SIZE_UNKNOWN;
	m_nPosition = 0;
	m_bWantBackwards = FALSE;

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
		m_tRequest = GetTickCount();

		m_pClient->SendCommand( L"$ADCGET file " + sName + L" 0 -1|" );

		wprintf( L"Requesting download fragment (%I64u-%I64u) of \"%s\" from %s.\n", 0ui64, 0ui64, m_pDownload->GetDisplayName().c_str(), m_sAddress.c_str() );
		return TRUE;
	}
	else if ( m_pDownload->m_oTiger && m_pDownload->NeedTigerTree() )
	{
		// Requesting TigerTree
		m_nOffset = 0;
		m_nLength = SIZE_UNKNOWN;

		SetState( dtsRequesting );
		m_tRequest = GetTickCount();

		m_pClient->SendCommand( L"$ADCGET tthl " + sName + L" 0 -1|" );

		wprintf( L"Requesting tiger-tree volume for \"%s\" from %s...\n", m_pDownload->GetDisplayName().c_str(), m_sAddress.c_str() );
		return TRUE;
	}
	else if ( m_pDownload->GetFragment( this ) )
	{
		// Downloading
		ChunkifyRequest( &m_nOffset, &m_nLength, Settings.Downloads.ChunkSize, TRUE );

		SetState( dtsRequesting );
		m_tRequest = GetTickCount();

		std::wstring sRequest;
		sRequest = std::format( L"$ADCGET file {} {} {}|",  sName.c_str(),  m_nOffset,  m_nLength  );
		m_pClient->SendCommand( sRequest );

		wprintf( L"Requesting download fragment (%I64u-%I64u) of \"%s\" from %s.\n", m_nOffset, m_nOffset + m_nLength - 1, m_pDownload->GetDisplayName().c_str(), m_sAddress.c_str() );
		return TRUE;
	}
	else
	{
		if ( m_pSource )
			m_pSource->SetAvailableRanges( NULL );

		SetState( dtsBusy );

		wprintf( L"No more download fragments, closing connection to %s.\n", m_sAddress.c_str() );
		Close( TRI_TRUE );
		return FALSE;
	}
}
