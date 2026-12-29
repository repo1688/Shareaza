#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "DownloadTransferFTP.h"
#include "FragmentedFile.h"
#include "Network.h"
#include "ShareazaURL.h"
#include "GProfile.h"
#include "Security.h"

//////////////////////////////////////////////////////////////////////
// Service functions

inline void MakePORTArgs(const SOCKADDR_IN& host, std::wstring& strValue)
{
	strValue = std::format( L"{},{},{},{},{},{}", 
		uint32_t( host.sin_addr.S_un.S_un_b.s_b1 ), 
		uint32_t( host.sin_addr.S_un.S_un_b.s_b2 ), 
		uint32_t( host.sin_addr.S_un.S_un_b.s_b3 ), 
		uint32_t( host.sin_addr.S_un.S_un_b.s_b4 ), 
		(uint8_t)(   host.sin_port       & 0xff ), 
		(uint8_t)( ( host.sin_port >> 8) & 0xff )  );
}

inline bool ParsePASVArgs(const std::wstring& args, SOCKADDR_IN& host)
{
	std::wstring strValue (args);
	int32_t begin = strValue.find( L'(' );
	int32_t end = strValue.find( L')' );
	if (begin == -1 || end == -1 || end - begin < 12)
		return false;
	strValue = strValue.substr( std::min( size_t( begin + 1 ), strValue.size() ),  end - begin - 1 );
	ZeroMemory (&host, sizeof (host));
	host.sin_family = AF_INET;
	int32_t d;
	// h1
	d = strValue.find( L',' );
	if (d == -1)
		return false;
	host.sin_addr.S_un.S_un_b.s_b1 = (uint8_t) (_wtoi (strValue.substr( std::min( size_t( 0 ), strValue.size() ),  d ).c_str()) & 0xff);
	strValue = strValue.substr( std::min( size_t( d + 1 ), strValue.size() ) );
	// h2
	d = strValue.find( L',' );
	if (d == -1)
		return false;
	host.sin_addr.S_un.S_un_b.s_b2 = (uint8_t) (_wtoi (strValue.substr( std::min( size_t( 0 ), strValue.size() ),  d ).c_str()) & 0xff);
	strValue = strValue.substr( std::min( size_t( d + 1 ), strValue.size() ) );
	// h3
	d = strValue.find( L',' );
	if (d == -1)
		return false;
	host.sin_addr.S_un.S_un_b.s_b3 = (uint8_t) (_wtoi (strValue.substr( std::min( size_t( 0 ), strValue.size() ),  d ).c_str()) & 0xff);
	strValue = strValue.substr( std::min( size_t( d + 1 ), strValue.size() ) );
	// h4
	d = strValue.find( L',' );
	if (d == -1)
		return false;
	host.sin_addr.S_un.S_un_b.s_b4 = (uint8_t) (_wtoi (strValue.substr( std::min( size_t( 0 ), strValue.size() ),  d ).c_str()) & 0xff);
	strValue = strValue.substr( std::min( size_t( d + 1 ), strValue.size() ) );
	// p1
	d = strValue.find( L',' );
	if (d == -1)
		return false;
	host.sin_port = (uint8_t) (_wtoi (strValue.substr( std::min( size_t( 0 ), strValue.size() ),  d ).c_str()) & 0xff);
	strValue = strValue.substr( std::min( size_t( d + 1 ), strValue.size() ) );
	// p2
	host.sin_port += (uint8_t) (_wtoi (strValue.c_str()) & 0xff) * 256;
	return true;
}

inline bool FTPisOK(const std::wstring& str)
{
	return ( str.length() == 3 && str [0] == L'2' );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP construction

CDownloadTransferFTP::CDownloadTransferFTP(CDownloadSource* pSource, BOOL bFTPS) :
	CDownloadTransfer( pSource, bFTPS ? PROTOCOL_FTPS : PROTOCOL_FTP ),
	m_FtpState( ftpConnecting ),
	m_bFTPS( bFTPS ),
	m_bImplicitTLS( bFTPS && pSource != NULL && pSource->m_nPort == 990 ),
	m_bPassive( TRUE /* FALSE */ ),
	m_bSizeChecked( FALSE ),
	m_bMultiline( FALSE )
{
	m_RETR.SetOwner( this );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP initiate connection

BOOL CDownloadTransferFTP::Initiate()
{
	wprintf( L"Initiating a connection to %s port %i to download \"%s\"...\n", WideFromAscii( inet_ntoa( m_pSource->m_pAddress  ) ).c_str(), m_pSource->m_nPort, m_pDownload->GetDisplayName().c_str() );

	m_tConnected	= uv_hrtime();
	m_FtpState		= ftpConnecting;

	if ( m_bImplicitTLS
		? SSLConnectTo( &m_pSource->m_pAddress, m_pSource->m_nPort )
		: ConnectTo( &m_pSource->m_pAddress, m_pSource->m_nPort ) )
	{
		SetState( dtsConnecting );
		
		if ( !m_pDownload->IsBoosted() )
		{
			m_mInput.pLimit = &m_nBandwidth;
			m_mOutput.pLimit = &Settings.Bandwidth.Request;
		}
		
		return TRUE;
	}
	else
	{
		wprintf( L"Unable to connect to download host %s.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP close

void CDownloadTransferFTP::Close (TRISTATE bKeepSource, uint32_t nRetryAfter)
{
	if ( m_pSource != NULL && m_nState == dtsDownloading && m_FtpState == ftpRETR)
		m_pSource->AddFragment( m_nOffset, m_nPosition );

	m_LIST.Close ();
	m_RETR.Close ();

	m_FtpState = ftpConnecting;
	m_bSizeChecked = FALSE;
	
	CDownloadTransfer::Close( bKeepSource, nRetryAfter );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP bandwidth control

void CDownloadTransferFTP::Boost()
{
	m_mInput.pLimit = m_mOutput.pLimit =
		m_LIST.m_mInput.pLimit = m_LIST.m_mOutput.pLimit =
		m_RETR.m_mInput.pLimit = m_RETR.m_mOutput.pLimit = NULL;
}

uint32_t CDownloadTransferFTP::GetMeasuredSpeed()
{
	// Calculate Input
	MeasureIn();		
	m_LIST.MeasureIn();
	m_RETR.MeasureIn();

	// Return calculated speed
	return m_mInput.nMeasure + m_LIST.m_mInput.nMeasure + m_RETR.m_mInput.nMeasure;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP connection handler

BOOL CDownloadTransferFTP::OnConnected()
{
	wprintf( L"Download connection to %s established.\n", m_sAddress.c_str() );
	
	m_tConnected = uv_hrtime();
	SetState( dtsRequesting );

	return StartNextFragment();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP fragment allocation

BOOL CDownloadTransferFTP::StartNextFragment()
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	assert( this != NULL );
	if ( this == NULL )
		return FALSE;

	m_nOffset			= SIZE_UNKNOWN;
	m_nPosition			= 0;
	m_bWantBackwards	= FALSE;
	m_bRecvBackwards	= FALSE;
	
	if ( ! IsInputExist() || ! IsOutputExist() )
	{
		wprintf( L"Closing download connection to %s, no longer required.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}
	else if ( m_FtpState == ftpConnecting )
	{
		// Handshaking
		m_tRequest = uv_hrtime();
		return TRUE;
	}
	else if ( m_pDownload->m_nSize == SIZE_UNKNOWN || !m_bSizeChecked )
	{
		// Getting file size
		m_FtpState = ftpSIZE_TYPE; // ftpLIST_TYPE;
		SetState( dtsRequesting );
		return SendCommand ();
	}
	else if ( m_pDownload->GetFragment( this ) )
	{
		// Downloading
		wprintf( L"Requesting download fragment (%I64u-%I64u) of \"%s\" from %s.\n", m_nOffset, m_nOffset + m_nLength - 1, m_pDownload->GetDisplayName().c_str(), m_sAddress.c_str() );
		// Sending request
		m_FtpState = ftpRETR_TYPE;
		SetState( dtsDownloading );
		return SendCommand ();
	}
	else
	{
		if ( m_pSource )
			m_pSource->SetAvailableRanges( NULL );
		wprintf( L"No more download fragments, closing connection to %s.\n", m_sAddress.c_str() );
		Close();
		return FALSE;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP subtract pending requests

BOOL CDownloadTransferFTP::SubtractRequested(Fragments::List& ppFragments) const
{
	if ( m_nOffset < SIZE_UNKNOWN && m_nLength < SIZE_UNKNOWN )
	{
		if ( m_nState == dtsRequesting || m_nState == dtsDownloading )
		{
			ppFragments.erase( Fragments::Fragment( m_nOffset, m_nOffset + m_nLength ) );
			return TRUE;
		}
	}
	
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP run handler

BOOL CDownloadTransferFTP::OnRun()
{
	CDownloadTransfer::OnRun();
	
	uint64_t tNow = uv_hrtime();
	
	switch ( m_nState )
	{
	case dtsConnecting:
		if ( tNow - m_tConnected > (uint64_t)Settings.Connection.TimeoutConnect * 1000000ull )
		{
			wprintf( L"Timed out connecting to %s.\n", m_sAddress.c_str() );
			if ( m_pSource != NULL )
				m_pSource->PushRequest();
			Close();
			return FALSE;
		}
		break;

	case dtsRequesting:
	case dtsHeaders:
		if ( tNow - m_tRequest > (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			wprintf( L"Download request to %s timed out, closing connection.\n", m_sAddress.c_str() );
			Close();
			return FALSE;
		}
		break;

	case dtsDownloading:
	case dtsFlushing:
	case dtsTiger:
	case dtsMetadata:
		if ( tNow - m_mInput.tLast > (uint64_t)Settings.Connection.TimeoutTraffic * 2 * 1000000ull )
		{
			wprintf( L"Closing download connection %s due to lack of traffic.\n", m_sAddress.c_str() );
			Close();
			return FALSE;
		}
		break;

	case dtsBusy:
		if ( tNow - m_tRequest > 1000000ull )
		{
			wprintf( L"Download host %s is busy, retrying in %i seconds.\n", m_sAddress.c_str(), Settings.Downloads.RetryDelay / 1000 );
			Close();
			return FALSE;
		}
		break;

	case dtsQueued:
		if ( tNow >= m_tRequest )
		{
			return StartNextFragment();
		}
		break;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP read handler

BOOL CDownloadTransferFTP::OnRead()
{
	CDownloadTransfer::OnRead();
	
	std::wstring strLine;
	std::wstring Number;
	while ( Read( strLine ) )
	{
		BOOL bNumber = ( strLine.length() >= 3 ) &&
			iswdigit( strLine[0] ) && iswdigit( strLine[1] ) && iswdigit( strLine[2] );
		if ( bNumber )
			Number = strLine.substr( 0,  3  );

		if ( ! m_bMultiline && bNumber && strLine[3] == L'-' )
		{
			// Got first line of multi-line reply
			m_bMultiline = TRUE;
			m_sMultiNumber = Number;
			m_sMultiReply = strLine.substr( std::min( size_t(  4  ), strLine.size() ) );
		}
		else if ( ! m_bMultiline && bNumber )
		{
			// Got single-line reply
			std::wstring strValue = strLine.substr( std::min( size_t(  4  ), strLine.size() ) );
			strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) );
			strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( ! OnHeaderLine( Number, strValue ) )
				return FALSE;
		}
		else if ( m_bMultiline && bNumber && strLine[3] == L' ' &&
			m_sMultiNumber == Number )
		{
			// Got last line of multi-line reply
			m_bMultiline = FALSE;
			m_sMultiReply += L"\n";
			m_sMultiReply += strLine.substr( std::min( size_t(  4  ), strLine.size() ) );
			std::wstring strValue = m_sMultiReply;
			strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) );
			strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( ! OnHeaderLine( Number, strValue ) )
				return FALSE;
		}
		else if ( m_bMultiline )
		{
			// Got next line of multi-line reply
			m_sMultiReply += L"\n";
			m_sMultiReply += strLine;
		}
		// else Got strange extra line - ignoring
			 
	}
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP read header lines

BOOL CDownloadTransferFTP::OnHeaderLine( std::wstring& strHeader, std::wstring& strValue )
{
	if ( ! CDownloadTransfer::OnHeaderLine( strHeader, strValue ) )
		return FALSE;

	m_pSource->SetLastSeen();

	switch( m_FtpState )
	{
	case ftpConnecting:
		if ( strHeader == L"220" )			// Connected
		{
			m_LIST.m_sUserAgent = m_RETR.m_sUserAgent = m_sUserAgent =
				m_pSource->m_sServer = strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n-=_" ) ), strValue.erase( strValue.find_last_not_of( L" \t\r\n-=_" ) + 1 );

			// Empty User Agent is ok for secure FTP
			if ( ! m_sUserAgent.empty() && Security.IsAgentBlocked( m_sUserAgent ) )
			{
				// Ban
				Close( TRI_FALSE );
				return FALSE;
			}

			// Explicit FTPS upgrades the control channel before login
			if ( m_bFTPS && ! m_bImplicitTLS )
			{
				m_FtpState = ftpAUTH_TLS;
				SetState( dtsRequesting );
				return SendCommand();
			}

			// Sending login
			m_FtpState = ftpUSER;
			SetState( dtsRequesting );
			return SendCommand();
		}

	case ftpAUTH_TLS:
		if ( strHeader == L"234" )			// Ready to start TLS negotiation
		{
			if ( ! StartTLS() )
			{
				wprintf( L"FTPS TLS handshake failed with %s.\n", m_sAddress.c_str() );
				Close( TRI_FALSE );
				return FALSE;
			}
			m_FtpState = ftpPBSZ;
			SetState( dtsRequesting );
			return SendCommand();
		}
		break;

	case ftpPBSZ:
		if ( strHeader == L"200" )			// Protection buffer size set
		{
			m_FtpState = ftpPROT;
			SetState( dtsRequesting );
			return SendCommand();
		}
		break;

	case ftpPROT:
		if ( strHeader == L"200" )			// Private data channel protection enabled
		{
			m_FtpState = ftpUSER;
			SetState( dtsRequesting );
			return SendCommand();
		}
		break;

	case ftpUSER:
		if ( strHeader == L"331" )			// Access allowed
		{		
			// Sending password
			m_FtpState = ftpPASS;
			SetState( dtsRequesting );
			return SendCommand ();
		}

	case ftpPASS:
		if ( strHeader == L"230" )			// Logged in
		{
			// Downloading
			m_FtpState = ftpDownloading;
			SetState( dtsRequesting );
			return StartNextFragment();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers
			// Bypass
			return TRUE;
		// Wrong login, password or other errors
		// 530: This FTP server is anonymous only.
		// 530: Login incorrect.
		// etc.
		break;

	case ftpSIZE_TYPE:
		if ( strHeader == L"200" )			// Type I setted
		{
			// Getting file size
			m_FtpState = ftpSIZE;
			SetState( dtsRequesting );
			return SendCommand ();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers, may be some 230
			// Bypass
			return TRUE;
		break;

	case ftpSIZE:
		if ( strHeader == L"213" )			// SIZE reply
		{
			QWORD nTotal;
			if ( swscanf_s( strValue.c_str(), L"%I64u", &nTotal ) != 1 || nTotal == 0 )
			{
				// Wrong SIZE reply format
				assert( FALSE );
				// Ban
				Close( TRI_FALSE );
				return FALSE;
			}
			if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
			{
				m_pDownload->SetSize( nTotal );
			}
			else if ( m_pDownload->m_nSize != nTotal )
			{
				// File size changed!
				wprintf( L"Download host %s's version of \"%s\" has a different length, aborting.\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
				// Ban
				Close( TRI_FALSE );
				return FALSE;
			}
			m_bSizeChecked = TRUE;

			// Downloading
			m_FtpState = ftpDownloading;
			SetState( dtsRequesting );
			return StartNextFragment();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers, may be some 230
		{
			// Bypass
			return TRUE;
		}
		else if ( strHeader == L"550" )		// File unavailable
		{
			wprintf( L"Download host %s does not have the file \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
			// Ban
			Close( TRI_FALSE );
			return FALSE;
		}
		else if ( strHeader == L"500" || strHeader == L"502" || strHeader == L"504" )
		{
			// SIZE unsupported: fall back to LIST-based size detection
			m_FtpState = ftpLIST_TYPE;
			SetState( dtsRequesting );
			return SendCommand();
		}
		break;

	case ftpLIST_TYPE:
		if ( strHeader == L"200" )			// Type A setted
		{
			// Mode choosing
			m_FtpState = ftpLIST_PASVPORT;
			SetState( dtsRequesting );
			return SendCommand ();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers, may be some 230
			// Bypass
			return TRUE;
		break;

	case ftpLIST_PASVPORT:
		if ( strHeader == L"227" ||
			 strHeader == L"200" )			// Entered passive or active mode
		{
			// Getting file size
			if ( m_bPassive )
			{
				// Passive mode
				SOCKADDR_IN host;
				if ( ! ParsePASVArgs( strValue, host ) )
				{
					// Wrong PASV reply format
					assert( FALSE );
					Close( TRI_FALSE );
					return FALSE;
				}
				if ( !m_LIST.ConnectTo( &host ) )
				{
					// Cannot connect
					wprintf( L"Unable to connect to download host %s.\n", m_sAddress.c_str() );
					Close();
					return FALSE;
				}
			}
			m_FtpState = ftpLIST;
			SetState( dtsRequesting );
			return SendCommand ();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers
			// Bypass
			return TRUE;
		break;

	case ftpLIST:
		if ( strHeader == L"125" ||
			 strHeader == L"150" )			// Transfer started
		{
			// Downloading
			return TRUE;
		}
		else if ( strHeader == L"226" )		// Transfer completed
		{
			// Extract file size
			QWORD size = m_LIST.ExtractFileSize();
			if ( size == SIZE_UNKNOWN )
			{
				// Wrong LIST reply format
				assert( FALSE );
				// Ban
				Close( TRI_FALSE );
				return FALSE;
			}
			if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
			{
				m_pDownload->SetSize( size );
			}
			else if ( m_pDownload->m_nSize != size )
			{
				// File size changed!
				wprintf( L"Download host %s's version of \"%s\" has a different length, aborting.\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
				// Ban
				Close( TRI_FALSE );
				return FALSE;
			}
			m_bSizeChecked = TRUE;

			// Aborting
			m_LIST.Close();
			m_FtpState = ftpABOR;
			SetState( dtsRequesting );
			return SendCommand();
		}
		else if ( strHeader == L"550" )		// File unavailable
		{
			wprintf( L"Download host %s does not have the file \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
			// Ban
			Close( TRI_FALSE );
			return FALSE;
		}
		break;

	case ftpRETR_TYPE:
		if ( strHeader == L"200" )			// Type I setted
		{
			// Mode choosing
			m_FtpState = ftpRETR_PASVPORT;
			SetState( dtsDownloading );
			return SendCommand();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers, may be some 230
			// Bypass
			return TRUE;
		break;

	case ftpRETR_PASVPORT:
		if ( strHeader == L"227" ||
			 strHeader == L"200" )			// Entered passive or active mode
		{
			// File fragment choosing
			if ( m_bPassive )
			{
				SOCKADDR_IN host;
				if ( ! ParsePASVArgs( strValue, host ) )
				{
					// Wrong PASV reply format
					assert( FALSE );
					Close( TRI_FALSE );
					return FALSE;
				}
				if ( ! m_RETR.ConnectTo( &host ) )
				{
					// Cannot connect
					wprintf( L"Unable to connect to download host %s.\n", m_sAddress.c_str() );
					Close();
					return FALSE;
				}
			}
			if ( m_bFTPS && ! m_RETR.PrepareTLS() )
			{
				wprintf( L"Unable to initialize TLS on FTPS data channel to %s.\n", m_sAddress.c_str() );
				Close( TRI_FALSE );
				return FALSE;
			}
			m_FtpState = ftpRETR_REST;
			SetState (dtsDownloading);
			return SendCommand ();
		}
		else if ( FTPisOK( strHeader ) )		// Extra headers
			// Bypass
			return TRUE;
		break;

	case ftpRETR_REST:
		if ( strHeader == L"350" )			// Offset setted
		{
			// Downloading
			m_FtpState = ftpRETR;
			SetState( dtsDownloading );
			return SendCommand ();
		}
		else if ( strHeader == L"500" || strHeader == L"502" || strHeader == L"504" )
		{
			// Server does not implement REST: resume impossible for non-zero fragments
			if ( m_nOffset == 0 && m_nLength == m_pDownload->m_nSize )
			{
				m_FtpState = ftpRETR;
				SetState( dtsDownloading );
				return SendCommand();
			}
			if ( m_pSource != NULL ) m_pSource->SetAvailableRanges( NULL );
			wprintf( L"Download host %s does not support REST, cannot resume \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
			m_RETR.Close();
			m_FtpState = ftpDownloading;
			Close( TRI_TRUE );
			return FALSE;
		}
		break;

	case ftpRETR:
		if ( strHeader == L"125" ||
			 strHeader == L"150" )			// Transfer started
		{
			// For FTPS, the data channel drives its own TLS handshake via libuv poll
			// once the passive TCP connection completes; calling SSL_do_handshake()
			// here races with the non-blocking connect.
			return TRUE;
		}
		else if ( strHeader == L"226" )			// Transfer completed
		{
			if ( m_nPosition >= m_nLength )
			{
				m_FtpState = ftpDownloading;
				SetState( dtsRequesting );
				return StartNextFragment();
			}
			// Server stopped early: commit received bytes and resume the remainder
			if ( m_nPosition > 0 && m_pSource != NULL )
				m_pSource->AddFragment( m_nOffset, m_nPosition );
			m_RETR.Close();
			m_FtpState = ftpDownloading;
			Close( TRI_TRUE );
			return FALSE;
		}
		else if ( strHeader == L"426" )			// Transfer completed
		{
			// Aborting
			m_RETR.Close();
			m_FtpState = ftpABOR;
			SetState( dtsDownloading );
			return SendCommand();
		}
		else if ( strHeader == L"550" )		// File unavailable
		{
			wprintf( L"Download host %s does not have the file \"%s\".\n", m_sAddress.c_str(), m_pDownload->GetDisplayName().c_str() );
			// Ban
			Close( TRI_FALSE );
			return FALSE;
		}
		break;

	case ftpABOR:
		// Downloading
		m_FtpState = ftpDownloading;
		SetState( dtsDownloading );
		return StartNextFragment();

	default:
		// Really unexpected errors
		assert( FALSE );
	}

	wprintf( L"Download host %s responded with %s (%s).\n", m_sAddress.c_str(), strHeader.c_str(), strValue.c_str() );
	Close();
	return FALSE;
}

BOOL CDownloadTransferFTP::SendCommand(const wchar_t* /*args*/)
{
	CShareazaURL pURL;
	if ( !pURL.Parse( m_pSource->m_sURL.c_str(), FALSE ) ||
		( pURL.m_nProtocol != PROTOCOL_FTP && pURL.m_nProtocol != PROTOCOL_FTPS ) )
		return FALSE;

	std::wstring strLine;
	switch( m_FtpState )
	{
	case ftpAUTH_TLS:
		strLine = L"AUTH TLS";
		break;

	case ftpPBSZ:
		strLine = L"PBSZ 0";
		break;

	case ftpPROT:
		strLine = L"PROT P";
		break;

	case ftpUSER:
		// Sending login
		strLine = L"USER ";
		strLine += pURL.m_sLogin;
		break;

	case ftpPASS:
		// Sending password
		strLine = L"PASS ";
		strLine += pURL.m_sPassword;
		break;

	case ftpLIST_PASVPORT:
		// Selecting passive or active mode
		if ( m_bPassive )
			strLine = L"PASV";















		break;

	case ftpSIZE:
		// Listing file size
		strLine = L"SIZE ";
		strLine += URLDecode( pURL.m_sPath.c_str() );
		break;

	case ftpLIST_TYPE:
		// Selecting ASCII type for transfer
		strLine = L"TYPE A";
		break;

	case ftpLIST:
		// Listing file attributes
		strLine = L"LIST ";
		strLine += URLDecode( pURL.m_sPath.c_str() );
		break;

	case ftpSIZE_TYPE:
	case ftpRETR_TYPE:
		// Selecting BINARY type for transfer
		strLine = L"TYPE I";
		break;

	case ftpRETR_PASVPORT:
		// Selecting passive or active mode
		if ( m_bPassive )
			strLine = L"PASV";















		break;

	case ftpRETR_REST:
		// Restarting from offset position
		strLine = std::format( L"REST {}",  m_nOffset  );
		break;

	case ftpRETR:
		// Retriving file
		strLine = L"RETR ";
		strLine += URLDecode( pURL.m_sPath.c_str() );
		break;

	case ftpABOR:
		// Transfer aborting
		strLine = L"ABOR";
		break;

	default:
		return TRUE;
	}
	
	wprintf( L"%s << %s\n", m_sAddress.c_str(), strLine.c_str() );

	m_tRequest = uv_hrtime();
	Write( strLine + L"\r\n" );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferFTP dropped connection handler

void CDownloadTransferFTP::OnDropped()
{
	if ( m_nState == dtsConnecting )
	{
		wprintf( L"Unable to connect to download host %s.\n", m_sAddress.c_str() );
		if ( m_pSource != NULL )
			m_pSource->PushRequest();
	}
	else
	{
		wprintf( L"Download connection to %s was lost.\n", m_sAddress.c_str() );
	}
	Close();
}
