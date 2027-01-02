#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "DownloadGroups.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "DownloadTransferHTTPBase.h"
#include "FragmentedFile.h"
#include "Network.h"
#include "Buffer.h"

// A server that closes the connection after each partial response is not a
// failure: reconnect promptly to request the remaining fragment instead of
// waiting for the general RetryDelay backoff.
#define HTTP_CONNECTION_CLOSE_RETRY	1	// seconds
#include "ShareazaURL.h"
#include "GProfile.h"
#include "XML.h"
#include "VendorCache.h"
#include "Transfers.h"
#include "Security.h"

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase construction

CDownloadTransferHTTPBase::CDownloadTransferHTTPBase(CDownloadSource* pSource, bool bSSL) :
	CDownloadTransfer( pSource, bSSL ? PROTOCOL_SSL : PROTOCOL_HTTP ),
	m_bSSL( bSSL ),
	m_nRequests( 0 ),
	m_tContent( 0 ),
	m_bBadResponse( false ),
	m_bBusyFault( false ),
	m_bRangeFault( false ),
	m_bKeepAlive( false ),
	m_bTigerFetch( false ),
	m_bTigerIgnore( false ),
	m_bMetaFetch( false ),
	m_bGotRange( false ),
	m_bGotRanges( false ),
	m_bQueueFlag( false ),
	m_nContentLength( SIZE_UNKNOWN ),
	m_nRetryDelay( Settings.Downloads.RetryDelay ),
	m_nRetryAfter( 0 ),
	m_bRedirect( false ),
	m_bGzip( false ),
	m_bCompress( false ),
	m_bDeflate( false ),
	m_bChunked( false ),
	m_ChunkState( Header ),
	m_nChunkLength( SIZE_UNKNOWN )
{
}

CDownloadTransferHTTPBase::~CDownloadTransferHTTPBase()
{
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase initiate connection

bool CDownloadTransferHTTPBase::Initiate()
{
	if ( m_pDownload->IsCompleted() )
	{
		m_pDownload->RemoveSource( m_pSource, false );
		return false;
	}
	else if ( m_pSource->m_pAddress.s_addr ? ( m_bSSL ? SSLConnectTo( &m_pSource->m_pAddress, m_pSource->m_nPort ) : ConnectTo( &m_pSource->m_pAddress, m_pSource->m_nPort ) ) : ConnectToIPv6( &m_pSource->m_pAddressIPv6, m_pSource->m_nPort ) )
	{
		SetState( dtsConnecting );
		
		if ( ! m_pDownload->IsBoosted() )
			m_mInput.pLimit = m_mOutput.pLimit = &m_nBandwidth;
		
		return true;
	}
	else
	{
		// Couldn't connect, keep the source but add to the m_pFailedSources
		// Mark it as an offline source, it might be good later...
		m_pDownload->AddFailedSource( m_pSource, true, true );
		Close( TRI_UNKNOWN );
		return false;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase accept push

void CDownloadTransferHTTPBase::AttachTo(CConnection* pConnection)
{
	CDownloadTransfer::AttachTo( pConnection );
	
	if ( ! m_pDownload->IsBoosted() )
		m_mInput.pLimit = m_mOutput.pLimit = &m_nBandwidth;
	
	StartNextFragment();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase close

void CDownloadTransferHTTPBase::Close( TRISTATE bKeepSource, uint32_t nRetryAfter )
{
	if ( m_pSource != nullptr && m_nState == dtsDownloading && m_nPosition )
	{
		if ( m_bRecvBackwards )
		{
			m_pSource->AddFragment( m_nOffset + m_nLength - m_nPosition, m_nPosition );
		}
		else
		{
			m_pSource->AddFragment( m_nOffset, m_nPosition );
		}
	}

	if ( Settings.Connection.Reuse && m_bKeepAlive && ! ( m_bBusyFault || m_bBadResponse ) )
		GiveConnectionToNext();
	
	CDownloadTransfer::Close( bKeepSource, nRetryAfter );
}

void CDownloadTransferHTTPBase::GiveConnectionToNext()
{
	if ( m_hSocket == static_cast< uv_os_sock_t >( -1 ) )
		return;
	for ( auto pos = Downloads.GetList().begin(); pos != Downloads.GetList().end(); )
	{
		CDownload* pDownload = *pos++;

		if ( pDownload == m_pDownload )
			continue;

		if ( pDownload->IsComplete() || pDownload->IsCompleted() || pDownload->IsMoving() )
			continue;
		
		for ( auto posSource = pDownload->GetList().begin(); posSource != pDownload->GetList().end(); )
		{
			CDownloadSource* pSource = *posSource++;

			if ( pSource->m_nBusyCount == 0 
				 && ( m_bSSL ? pSource->IsSSLSource() : pSource->IsHTTPSource() )
				 && !pSource->IsConnected()
				 && pSource->Equals(m_pSource) )
			{
				if ( pSource->GetTransfer() )
					continue;

				CDownloadTransfer * pTransfer = pSource->CreateTransfer();

				if ( pTransfer )
				{
					pTransfer->AttachTo(this);
					return;
				}
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase speed controls

void CDownloadTransferHTTPBase::Boost()
{
	m_mInput.pLimit = m_mOutput.pLimit = nullptr;
}

uint32_t CDownloadTransferHTTPBase::GetAverageSpeed()
{
	if ( m_nState == dtsDownloading )
	{
		uint64_t nTime = uv_hrtime() - m_tContent;
		if ( nTime )
			m_pSource->m_nSpeed = (uint32_t)( (uint64_t)m_nPosition * 1000000000ull / nTime );
	}
	
	return m_AverageSpeed( m_pSource->m_nSpeed );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase connection handler

bool CDownloadTransferHTTPBase::OnConnected()
{
	
	m_tConnected = uv_hrtime();
	
	return StartNextFragment();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase fragment allocation

bool CDownloadTransferHTTPBase::StartNextFragment()
{
	assert( this != nullptr );
	if ( this == nullptr ) return false;

	m_nOffset			= SIZE_UNKNOWN;
	m_nPosition			= 0;
	m_bWantBackwards	= false;
	m_bRecvBackwards	= false;
	m_bTigerFetch		= false;
	m_bMetaFetch		= false;
	
	if ( ! IsInputExist() || ! IsOutputExist() /* ||
		 m_pDownload->GetTransferCount( dtsDownloading ) >= Settings.Downloads.MaxFileTransfers */ )
	{
		Close( TRI_TRUE );
		return false;
	}
	
	// this needs to go for pipeline
	
	if ( GetInputLength() > 0 && m_nRequests > 0 )
	{
		Close( TRI_TRUE );
		return false;
	}
	
	if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
	{
		return SendRequest();
	}

	if ( m_pDownload->NeedTigerTree() && ( ! m_sTigerTree.empty() || StrIStr( m_pSource->m_sURL.c_str(), L"?urn:" ) != nullptr ) )
	{
		if ( m_sTigerTree.empty() && m_pDownload->m_oTiger && Settings.Downloads.VerifyTiger && ! m_bTigerIgnore )
		{
			// Converting urn containing tiger tree root to
			// "/gnutella/thex/v1?urn:tree:tiger/:{TIGER_ROOT}&depth={TIGER_HEIGHT}&ed2k={0/1}"
			// in case if "X-Thex-URI" and "X-TigerTree-Path" headers will be absent or it is a "GIV" (push) connection
			m_sTigerTree = std::format( L"/gnutella/thex/v1?{}&depth={}&ed2k={}",  m_pDownload->m_oTiger.toUrn().c_str(), 
				Settings.Library.TigerHeight,  ( Settings.Downloads.VerifyED2K ? 1 : 0 )  );
		}

		if ( ! m_sTigerTree.empty() )
		{

			m_bTigerFetch = true;
			m_bTigerIgnore = true;

			return SendRequest();
		}
	}

	if ( m_pSource && ! m_pSource->m_bMetaIgnore && ! m_sMetadata.empty() )
	{

		m_bMetaFetch = true;
		m_pSource->m_bMetaIgnore = true;

		return SendRequest();
	}

	if ( m_pDownload->GetFragment( this ) )
	{
		m_bWantBackwards = ChunkifyRequest( &m_nOffset, &m_nLength, Settings.Downloads.ChunkSize, true );
		
		return SendRequest();
	}

	if ( m_pSource != nullptr ) m_pSource->SetAvailableRanges( nullptr );
		
	Close( TRI_TRUE );
		
	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase subtract pending requests

bool CDownloadTransferHTTPBase::SubtractRequested(Fragments::List& ppFragments) const
{
	if ( m_nOffset < SIZE_UNKNOWN && m_nLength < SIZE_UNKNOWN )
	{
		if ( m_nState == dtsRequesting || m_nState == dtsDownloading )
		{
			ppFragments.erase( Fragments::Fragment( m_nOffset, m_nOffset + m_nLength ) );
			return true;
		}
	}
	
	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase send request

bool CDownloadTransferHTTPBase::SendRequest()
{
	std::wstring strLine;
	
	CShareazaURL pURL;
	if ( ! pURL.Parse( m_pSource->m_sURL.c_str(), false ) || pURL.m_nProtocol != ( m_bSSL ? PROTOCOL_SSL : PROTOCOL_HTTP ) ) return false;
	
	if ( m_bTigerFetch )
	{
		pURL.m_sPath = m_sTigerTree;
		m_sTigerTree.clear();
	}
	else if ( m_bMetaFetch )
	{
		pURL.m_sPath = m_sMetadata;
		m_sMetadata.clear();
	}
	
	if ( Settings.Downloads.RequestHTTP11 )
	{
		strLine = std::format( L"GET {} HTTP/1.1\r\n",  pURL.m_sPath.c_str()  );
		Write( strLine );
		
		strLine = std::format( L"Host: {}\r\n",  pURL.m_sAddress.c_str()  );
		Write( strLine );
	}
	else
	{
		strLine = std::format( L"GET {} HTTP/1.0\r\n",  m_pSource->m_sURL.c_str()  );
		Write( strLine );
	}

	Write( "Connection: Keep-Alive\r\n" ); //BearShare assumes close

	if ( Settings.Gnutella2.EnableToday ) Write( "X-Features: g2/1.0\r\n" );
	
	if ( m_bTigerFetch )
	{
		Write( "Accept: application/dime, application/tigertree-breadthfirst\r\n" );
	}
	else if ( m_bMetaFetch )
	{
		Write( "Accept: text/xml\r\n" );
	}
	
	if ( m_nOffset != SIZE_UNKNOWN && ! m_bTigerFetch && ! m_bMetaFetch )
	{
		if ( m_nLength == SIZE_UNKNOWN || m_nLength == 0 || m_nOffset + m_nLength == m_pDownload->m_nSize )
		{
			strLine = std::format( L"Range: bytes={}-\r\n",  m_nOffset  );
		}
		else
		{
			strLine = std::format( L"Range: bytes={}-{}\r\n",  m_nOffset,  m_nOffset + m_nLength - 1  );
		}
		Write( strLine );
	}
	else
	{
		m_nOffset = 0;
		Write( "Range: bytes=0-\r\n" );
	}
	
	if ( m_bWantBackwards && Settings.Downloads.AllowBackwards )
	{
		Write( "Accept-Encoding: backwards\r\n" );
	}
	
	strLine = Settings.SmartAgent();
	
	if ( strLine.length() )
	{
		Write( "User-Agent: " );
		Write( strLine );
		Write( "\r\n" );
	}
	
	if ( m_nRequests == 0 )
	{
		if ( m_bInitiated ) SendMyAddress();
		
		strLine = MyProfile.GetNick().substr( 0,  255  );
		
		if ( strLine.length() > 0 )
		{
			Write( "X-Nick: " );
			Write( URLEncode( strLine.c_str() ) );
			Write( "\r\n" );
		}
	}
	
	if ( m_pSource->m_nPort == ( m_bSSL ? 443 : 80 ) )
	{
		int32_t nSlash = m_pSource->m_sURL.rfind(  '/'  );
		if ( nSlash > 0 )
		{
			Write( "Referrer: " );
			Write( m_pSource->m_sURL.substr( 0,  nSlash + 1  ) );
			Write( "\r\n" );
		}
	}
	
	Write( "X-Queue: 0.1\r\n" );
	
	if ( ! m_bTigerFetch && ! m_bMetaFetch )
	{
		m_pSource->m_bPartialSame = pURL.m_oSHA1 && m_pDownload->m_oSHA1 && pURL.m_oSHA1 != m_pDownload->m_oSHA1;
		
		if ( ! m_pSource->m_bPartialSame ){
			if ( m_pDownload->m_oSHA1 || m_pDownload->m_oTiger )
			{
				Write( "X-Content-URN: " );
				Write( m_pDownload->GetBitprint() );
				Write( "\r\n" );
			}
			if ( m_pDownload->m_oED2K )
			{
				Write( "X-Content-URN: " );
				Write( m_pDownload->m_oED2K.toUrn() );
				Write( "\r\n" );
			}
			if ( m_pDownload->m_oBTH )
			{
				Write( "X-Content-URN: " );
				Write( m_pDownload->m_oBTH.toUrn() );
				Write( "\r\n" );
			}
			if ( m_pDownload->m_oMD5 )
			{
				Write( "X-Content-URN: " );
				Write( m_pDownload->m_oMD5.toUrn() );
				Write( "\r\n" );
			}
			if ( m_pSource->m_bSHA1 && Settings.Library.SourceMesh )
			{
				strLine = m_pDownload->GetSourceURLs( &m_pSourcesSent, 15,
					( m_pSource->m_nGnutella < 2 ) ? PROTOCOL_G1 : ( m_bSSL ? PROTOCOL_SSL : PROTOCOL_HTTP ), m_pSource );
				if ( strLine.length() )
				{
					if ( m_pSource->m_nGnutella < 2 )
						Write( "X-Alt: " );
					else
						Write( "Alt-Location: " );
					Write( strLine );
					Write( "\r\n" );
				}

				if ( m_pDownload->IsShared() && m_pDownload->IsStarted() && Network.IsStable() )
				{
					in_addr MyAddress = Network.GetMyAddressFor( &m_pHost.sin_addr );
					
					if ( MyAddress.s_addr )
					{
						if ( m_pSource->m_nGnutella < 2 )
						{
							strLine = std::format( L"{}:{}", 
								WideFromAscii( inet_ntoa( MyAddress  ) ).c_str(), 
								htons( Network.m_pHost.sin_port )  );
							Write( "X-Alt: " );
						}
						else
						{
							strLine = m_pDownload->GetURL( MyAddress,
								htons( Network.m_pHost.sin_port ) ) + L" " +
								TimeToString( time( nullptr ) - 180 );
							Write( "Alt-Location: " );
						}
						Write( strLine );
						Write( "\r\n" );
					}

					if ( m_pSource->m_nGnutella < 2 )
					{
						strLine = m_pDownload->GetTopFailedSources( 15, PROTOCOL_G1 );
						if ( strLine.length() )
						{
							Write( "X-NAlt: " );
							Write( strLine );
							Write( "\r\n" );
						}
					}
				}
			}
		}
	}

	LogOutgoing();
	
	Write( "\r\n" );
	
	SetState( dtsRequesting );
	m_tRequest			= uv_hrtime();
	m_bBusyFault		= false;
	m_bRangeFault		= false;
	m_bKeepAlive		= false;
	m_bGotRange			= false;
	m_bGotRanges		= false;
	m_bQueueFlag		= false;
	m_nContentLength	= SIZE_UNKNOWN;
	m_sContentType.clear();
	m_bGzip				= false;
	m_bCompress			= false;
	m_bDeflate			= false;
	m_bChunked			= false;
	m_ChunkState		= Header;
	m_nChunkLength		= SIZE_UNKNOWN;

	m_nRequests++;
	
	m_pSource->SetLastSeen();
	
	if ( m_bSSL ) CDownloadTransfer::OnSSLWrite();
	else CDownloadTransfer::OnWrite();
	
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase run handler

bool CDownloadTransferHTTPBase::OnRun()
{
	CDownloadTransfer::OnRun();
	
	uint64_t tNow = uv_hrtime();
	
	switch ( m_nState )
	{
	case dtsConnecting:
		if ( tNow - m_tConnected > (uint64_t)Settings.Connection.TimeoutConnect * 1000000ull )
		{
			if ( m_pSource != nullptr ) m_pSource->PushRequest();
			Close( TRI_UNKNOWN );
			return false;
		}
		break;

	case dtsRequesting:
	case dtsHeaders:
		if ( tNow - m_tRequest > (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			Close( m_bBusyFault || m_bQueueFlag ? TRI_TRUE : TRI_UNKNOWN );
			return false;
		}
		break;

	case dtsDownloading:
	case dtsFlushing:
	case dtsTiger:
	case dtsMetadata:
		if ( tNow - m_mInput.tLast > (uint64_t)Settings.Connection.TimeoutTraffic * 2 * 1000000ull )
		{
			Close( TRI_TRUE );
			return false;
		}
		break;

	case dtsBusy:
		if ( tNow - m_tRequest > 1000000ull )
		{
			Close( TRI_TRUE );
			return false;
		}
		break;

	case dtsQueued:
		if ( tNow >= m_tRequest )
		{
			return StartNextFragment();
		}
		break;

	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read handler

bool CDownloadTransferHTTPBase::OnRead()
{
	if ( m_bSSL ) CDownloadTransfer::OnSSLRead();
	else CDownloadTransfer::OnRead();
	
	switch ( m_nState )
	{
	case dtsRequesting:
		if ( ! ReadResponseLine() ) return false;
		if ( m_nState != dtsHeaders ) break;

	case dtsHeaders:
		if ( ! ReadHeaders() ) return false;
		if ( m_nState != dtsDownloading ) break;

	case dtsDownloading:
		return ReadContent();

	case dtsTiger:
		return ReadTiger();

	case dtsMetadata:
		return ReadMetadata();

	case dtsFlushing:
		return ReadFlush();

	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read response line

bool CDownloadTransferHTTPBase::ReadResponseLine()
{
	std::wstring strLine, strCode, strMessage;

	if ( ! Read( strLine ) ) return true;
	if ( strLine.empty() ) return true;

	if ( strLine.length() > HTTP_HEADER_MAX_LINE ) strLine = L"#LINE_TOO_LONG#";

	if ( strLine.length() >= 12 && strLine.substr( 0,  9  ) == L"HTTP/1.1 " )
	{
		strCode		= strLine.substr( std::min( size_t(  9 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( std::min( size_t(  12  ), strLine.size() ) );
		m_bKeepAlive = true;
	}
	else if ( strLine.length() >= 12 && strLine.substr( 0,  9  ) == L"HTTP/1.0 " )
	{
		strCode		= strLine.substr( std::min( size_t(  9 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( std::min( size_t(  12  ), strLine.size() ) );
		m_bKeepAlive = false;
	}
	else if ( strLine.length() >= 8 && strLine.substr( 0,  4  ) == L"HTTP" )
	{
		strCode		= strLine.substr( std::min( size_t(  5 ), strLine.size() ),  3  );
		strMessage	= strLine.substr( std::min( size_t(  8  ), strLine.size() ) );
		m_bKeepAlive = false;
	}
	else
	{
		Close( TRI_FALSE );
		return false;
	}

	if ( strCode == L"200" || strCode == L"206" )
	{
		SetState( dtsHeaders );
		m_pSource->m_nFailures = 0;
		m_pSource->m_nBusyCount = 0;
	}
	else if ( strCode == L"503" )
	{
		// 503 response without an X-Available-Ranges header means the complete file is available
		if ( StrIStr( strMessage.c_str(), L"range" ) != nullptr )
		{
			m_bRangeFault = true;
		}
		else
		{
			m_bBusyFault = true;
			m_pSource->m_nFailures = 0;
		}
		
		SetState( dtsHeaders );
	}
	else if ( strCode == L"416" )
	{
		m_bRangeFault = true;
		SetState( dtsHeaders );
	}
	else if ( strCode == L"301" || strCode == L"302" )
	{
		m_bRedirect = true;
		SetState( dtsHeaders );
	}
	else
	{
		strMessage.erase( 0, strMessage.find_first_not_of( L" \t\r\n" ) );
		if ( strMessage.length() > 128 ) strMessage = L"No Message";
		SetState( dtsHeaders );
		m_bBadResponse = true;
	}
	
	ClearHeaders();
	
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read header lines

bool CDownloadTransferHTTPBase::OnHeaderLine(std::wstring& strHeader, std::wstring& strValue)
{
	if ( ! CDownloadTransfer::OnHeaderLine( strHeader, strValue ) )
		return false;

	if ( RazaStrICmp( strHeader.c_str(), L"Server" ) == 0 )
	{
		m_sUserAgent = strValue;
		m_bClientExtended = VendorCache.IsExtended( m_sUserAgent.c_str() );
		
		if ( Security.IsAgentBlocked( m_sUserAgent.c_str() ) )
		{
			Close( TRI_FALSE );
			return false;
		}

		m_pSource->m_sServer = strValue;
		if ( m_pSource->m_sServer.length() > 64 ) m_pSource->m_sServer = m_pSource->m_sServer.substr( 0,  64  );

		if ( m_bClientExtended ) m_pSource->SetGnutella( 3 );
		if ( StrIStr( m_sUserAgent.c_str(), L"trustyfiles" ) != nullptr ) m_pSource->SetGnutella( 3 );
		if ( StrIStr( m_sUserAgent.c_str(), L"gnucdna" ) != nullptr ) m_pSource->SetGnutella( 3 );
		if ( StrIStr( m_sUserAgent.c_str(), L"vagaa" ) != nullptr ) m_pSource->SetGnutella( 3 );
		if ( StrIStr( m_sUserAgent.c_str(), L"mxie" ) != nullptr ) m_pSource->SetGnutella( 3 );
		if ( StrIStr( m_sUserAgent.c_str(), L"adagio" ) != nullptr ) m_pSource->SetGnutella( 2 );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Connection" ) == 0 )
	{
		if ( RazaStrICmp( strValue.c_str(), L"Keep-Alive" ) == 0 ) m_bKeepAlive = true;
		if ( RazaStrICmp( strValue.c_str(), L"close" ) == 0 ) m_bKeepAlive = false;
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Length" ) == 0 )
	{
		uint64_t nTotal = 0;
		if ( RazaParseU64( strValue.c_str(), &nTotal ) && nTotal > 0 )
		{
			m_nContentLength = nTotal;
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Range" ) == 0 )
	{
		uint64_t nFirst = 0, nLast = 0, nTotal = 0;
		const wchar_t* pRange = strValue.c_str();
		RazaSkipWideSpace( pRange );
		if ( ( wcsncmp( pRange, L"bytes ", 6 ) == 0 || wcsncmp( pRange, L"bytes=", 6 ) == 0 ) &&
			   RazaScanU64Pair( pRange + 6, L'-', &nFirst, &nLast, &pRange ) &&
			   *pRange == L'/' && RazaParseU64( pRange + 1, &nTotal ) &&
			   nFirst <= nLast && nTotal > 0 && nLast < nTotal )
		{
			if ( m_bTigerFetch || m_bMetaFetch )
			{
				m_nOffset = nFirst;
				m_nLength = nLast + 1 - nFirst;
				if ( m_nContentLength == SIZE_UNKNOWN ) m_nContentLength = m_nLength;
				return true;
			}
			else if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
			{
				m_pDownload->SetSize( nTotal );
			}
			else if ( m_pDownload->m_nSize != nTotal )
			{
				Close( TRI_FALSE );
				return false;
			}
			
			if ( m_nOffset == SIZE_UNKNOWN && ! m_pDownload->GetFragment( this ) )
			{
				Close( TRI_TRUE );
				return false;
			}
			
			bool bUseful = m_pDownload->IsPositionEmpty( nFirst );
			// BOOL bUseful = m_pDownload->IsRangeUseful( nFirst, nLast - nFirst + 1 );
			
			if ( nFirst == m_nOffset && nLast == m_nOffset + m_nLength - 1 && bUseful )
			{
				// Perfect match, good
			}
			else if ( nFirst >= m_nOffset && nFirst < m_nOffset + m_nLength && bUseful )
			{
				m_nOffset = nFirst;
				m_nLength = nLast - nFirst + 1;
				
			}
			else
			{
				Close( TRI_TRUE );
				
				return false;
			}
			
			if ( m_nContentLength == SIZE_UNKNOWN ) m_nContentLength = m_nLength;
			m_bGotRange = true;
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Type" ) == 0 )
	{
		m_sContentType = strValue;
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Encoding" ) == 0 )
	{
		if ( StrIStr( strValue.c_str(), L"backwards" ) )
		{
			m_bRecvBackwards = true;
			if ( ! Settings.Downloads.AllowBackwards )
			{
				Close( TRI_FALSE );
				return false;
			}
		}
		if ( StrIStr( strValue.c_str(), L"gzip" ) )		// gzip or x-gzip
		{
			m_bGzip = true;
			Close( TRI_FALSE );
			return false;
		}
		if ( StrIStr( strValue.c_str(), L"compress" ) )	// compress or x-compress
		{
			m_bCompress = true;
			Close( TRI_FALSE );
			return false;
		}
		if ( StrIStr( strValue.c_str(), L"deflate" ) )	// deflate
		{
			m_bDeflate = true;
			Close( TRI_FALSE );
			return false;
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Language" ) == 0 )
	{
		// It would be nice to show in the future
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Transfer-Encoding" ) == 0 )
	{
		if ( StrIStr( strValue.c_str(), L"chunked" ) )
		{
			m_bChunked = true;
			m_ChunkState = Header;
			m_nChunkLength = SIZE_UNKNOWN;
		}
		else
		{
			Close( TRI_FALSE );
			return false;
		}
	}
	else if (	RazaStrICmp( strHeader.c_str(), L"X-Gnutella-Content-URN" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"X-Content-URN" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"Content-URN" ) == 0 )
	{
		Hashes::Sha1Hash oSHA1;
		Hashes::TigerHash oTiger;
		Hashes::Ed2kHash oED2K;
		Hashes::BtHash oBTH;
		Hashes::Md5Hash oMD5;
		std::wstring strURNs = strValue + L',';
		for ( int32_t nPos = (int32_t)strURNs.find(  L','  ); nPos >= 0 && ! m_pSource->m_bPartialSame; nPos = (int32_t)strURNs.find(  L','  ) )
		{
			strValue = strURNs.substr( 0,  nPos  );
			strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) );
			strURNs = strURNs.substr( std::min( size_t(  nPos + 1  ), strURNs.size() ) );
			
			if (   ( !oSHA1 .fromUrn( strValue.c_str() ) || m_pSource->CheckHash( oSHA1  ) )
				&& ( !oTiger.fromUrn( strValue.c_str() ) || m_pSource->CheckHash( oTiger ) )
				&& ( !oED2K .fromUrn( strValue.c_str() ) || m_pSource->CheckHash( oED2K  ) )
				&& ( !oMD5  .fromUrn( strValue.c_str() ) || m_pSource->CheckHash( oMD5   ) )
				&& ( !oBTH  .fromUrn( strValue.c_str() ) || ( m_pSource->CheckHash( oBTH   ), true ) ) )
			{
				continue;
			}
			Close( TRI_FALSE );
			return false;
		}
		m_pSource->SetGnutella( 1 );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Metadata-Path" ) == 0 )
	{
		if ( Settings.Downloads.Metadata )
			m_sMetadata = strValue;
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-TigerTree-Path" ) == 0 )
	{
		if ( Settings.Downloads.VerifyTiger && ! m_bTigerIgnore )
		{
			if ( strValue.find(  L"tigertree/v1"  ) == std::wstring::npos &&
				 strValue.find(  L"tigertree/v2"  ) == std::wstring::npos )
			{
				m_sTigerTree = strValue;
			}
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Thex-URI" ) == 0 )
	{
		if ( Settings.Downloads.VerifyTiger && ! m_bTigerIgnore )
		{
			if ( strValue[ 0 ] == L'/' )
			{
				size_t nStop = strValue.find_first_of( L"; " );
				m_sTigerTree = ( nStop == std::wstring::npos ) ? strValue : strValue.substr( 0, nStop );
				/* Replace */ for ( size_t rpos = 0; ( rpos = m_sTigerTree.find(  L"ed2k=0", rpos ) ) != std::wstring::npos; ) { m_sTigerTree.replace( rpos, wcslen(  L"ed2k=0" ),  L"ed2k=1"  ); rpos += wcslen(  L"ed2k=1"  ); };
			}
		}
		m_pSource->SetGnutella( 1 );
	}
	else if (	RazaStrICmp( strHeader.c_str(), L"X-Gnutella-Alternate-Location" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"Alt-Location" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"X-Alt" ) == 0 )
	{
		if ( Settings.Library.SourceMesh )
			m_pDownload->AddSourceURLs( strValue.c_str(), 0, m_pSource->m_bPartialSame );
		m_pSource->SetGnutella( 1 );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Available-Ranges" ) == 0 )
	{
		m_bGotRanges = true;
		m_pSource->SetAvailableRanges( strValue.c_str() );
		m_pSource->SetGnutella( 1 );
		if ( m_pSource->m_oAvailable.empty() )
		{
			Close( TRI_FALSE );
			return false;
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Queue" ) == 0 )
	{
		m_pSource->SetGnutella( 1 );
		
		m_bQueueFlag = true;
		ToLower( strValue );
		
		int32_t nPos = strValue.find(  L"position="  );
		if ( nPos >= 0 ) std::swscanf( strValue.substr( std::min( size_t(  nPos + 9  ), strValue.size() ) ).c_str(), L"%lu", &m_nQueuePos );
		
		nPos = strValue.find(  L"length="  );
		if ( nPos >= 0 ) std::swscanf( strValue.substr( std::min( size_t(  nPos + 7  ), strValue.size() ) ).c_str(), L"%lu", &m_nQueueLen );
		
		uint32_t nLimit = 0;
		
		nPos = strValue.find(  L"pollmin="  );
		if ( nPos >= 0 && std::swscanf( strValue.substr( std::min( size_t(  nPos + 8  ), strValue.size() ) ).c_str(), L"%lu", &nLimit ) == 1 )
		{
			m_nRetryDelay = std::max( m_nRetryDelay, nLimit * 1000 + 3000  );
		}
		
		nPos = strValue.find(  L"pollmax="  );
		if ( nPos >= 0 && std::swscanf( strValue.substr( std::min( size_t(  nPos + 8  ), strValue.size() ) ).c_str(), L"%lu", &nLimit ) == 1 )
		{
			m_nRetryDelay = std::min( m_nRetryDelay, nLimit * 1000 - 8000 );
		}

		nPos = strValue.find(  L"id="  );
		if ( nPos >= 0 )
		{
			m_sQueueName = strValue.substr( std::min( size_t(  nPos + 3  ), strValue.size() ) );
			m_sQueueName.erase( 0, m_sQueueName.find_first_not_of( L" \t\r\n" ) );
			if ( m_sQueueName.find(  '\"'  ) == 0 )
			{
				m_sQueueName = m_sQueueName.substr( std::min( size_t(  1  ), m_sQueueName.size() ) );
				size_t nStop = m_sQueueName.find_first_of( L"\"" );
				if ( nStop != std::wstring::npos ) m_sQueueName.erase( nStop );
			}
			else
			{
				size_t nStop = m_sQueueName.find_first_of( L"\" " );
				if ( nStop != std::wstring::npos ) m_sQueueName.erase( nStop );
			}
			if ( m_sQueueName == L"s" ) m_sQueueName = L"Small Queue";
			else if ( m_sQueueName == L"l" ) m_sQueueName = L"Large Queue";
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Retry-After" ) == 0 )
	{
		uint32_t nLimit = 0;

		if ( std::swscanf( strValue.c_str(), L"%lu", &nLimit ) == 1 )
		{
			m_nRetryAfter = nLimit;
		}
	}
	else if (	RazaStrICmp( strHeader.c_str(), L"X-PerHost" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"X-Gnutella-maxSlotsPerHost" ) == 0 )
	{
		uint32_t nLimit = 0;
		
		if ( std::swscanf( strValue.c_str(), L"%lu", &nLimit ) == 1 )
		{
			Downloads.SetPerHostLimit( &m_pHost.sin_addr, nLimit );
		}
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Delete-Source" ) == 0 )
	{
		m_bBadResponse = true;
	}
	else if (	RazaStrICmp( strHeader.c_str(), L"X-Nick" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"X-Name" ) == 0 ||
				RazaStrICmp( strHeader.c_str(), L"X-UserName" ) == 0 )
	{
		m_pSource->m_sNick = URLDecode( strValue.c_str() );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-Features" ) == 0 )
	{
		if ( StrIStr( strValue.c_str(), L"g2/" ) != nullptr ) m_pSource->SetGnutella( 2 );
		if ( StrIStr( strValue.c_str(), L"gnet2/" ) != nullptr ) m_pSource->SetGnutella( 2 );
		if ( StrIStr( strValue.c_str(), L"gnutella2/" ) != nullptr ) m_pSource->SetGnutella( 2 );
		m_pSource->SetGnutella( 1 );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Location" ) == 0 )
	{
		m_sRedirectionURL = strValue;
		m_pDownload->SetStableName( false );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"X-NAlt" ) == 0 ||
			  RazaStrICmp( strHeader.c_str(), L"X-PAlt" ) == 0 ||
			  RazaStrICmp( strHeader.c_str(), L"FP-1a" ) == 0 ||
			  RazaStrICmp( strHeader.c_str(), L"FP-Auth-Challenge" ) == 0 )
	{
		m_pSource->SetGnutella( 1 );
	}
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-Disposition" ) == 0 )
	{
		if ( ! m_pDownload->HasStableName() )
		{ 
			const int32_t nPos = strValue.find(  L"filename="  );
			if ( nPos >= 0 )
			{
				// If exactly, it should follow RFC 2184 rules
				const std::wstring strFilenameRaw = strValue.substr( std::min( size_t(  nPos + 9  ), strValue.size() ) );
				std::wstring strFilename = strFilenameRaw;
				strFilename.erase( 0, strFilename.find_first_not_of( L"\" \t\r\n" ) );
				strFilename.erase( strFilename.find_last_not_of( L"\" \t\r\n" ) + 1 );
				strFilename = URLDecode( strFilename.c_str() );
				if ( m_pDownload->Rename( strFilename ) )
				{
					m_pDownload->SetStableName();
					DownloadGroups.Link( m_pDownload );
				}
			}		
		}
	}	
	else if ( RazaStrICmp( strHeader.c_str(), L"Content-MD5" ) == 0 )
	{
		Hashes::Md5Hash oMD5;
		oMD5.fromString( strValue.c_str() );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase end of headers

bool CDownloadTransferHTTPBase::OnHeadersComplete()
{
	// Close parameters:
	// TRI_FALSE   - the source will be added to m_pFailedSources in CDownloadWithSources,
	//			    removed from the sources and can be distributed in the Source Mesh as X-Nalt
	// TRI_TRUE    - keeps the source and will be distributed as X-Alt
	// TRI_UNKNOWN - keeps the source and will be dropped after several retries, will be
	//            - added to m_pFailedSources when removed
	if ( m_bBadResponse )
	{
		Close( TRI_FALSE );
		return false;
	}
	else if ( m_bRedirect )
	{
		CShareazaURL pURL( m_sRedirectionURL.c_str() );
		m_pDownload->AddSourceHit( pURL, true, m_pSource->m_nRedirectionCount + 1 );
		Close( TRI_FALSE );
		return false;
	}
	else if ( ! m_pSource->CanInitiate( true, true ) )
	{
		Close( m_pSource->m_bED2K ? TRI_FALSE : TRI_UNKNOWN );
		return false;
	}
	else if ( m_bBusyFault )
	{
		m_nOffset = SIZE_UNKNOWN;
		
		if ( Settings.Downloads.QueueLimit > 0 && m_nQueuePos > Settings.Downloads.QueueLimit )
		{
			Close( TRI_FALSE );
			return false;
		}
		else if ( m_bQueueFlag && m_nRetryDelay >= 600000 )
		{
			m_pSource->m_tAttempt = uv_hrtime() + (uint64_t)m_nRetryDelay * 1000000ull;
			m_bQueueFlag = false;
		}
		
		if ( m_bQueueFlag )
		{
			SetState( dtsFlushing );
			m_tContent = m_mInput.tLast = uv_hrtime();
			return ReadFlush();
		}
		else
		{
			SetState( dtsBusy );
			m_pSource->m_nBusyCount++;
			m_tRequest = uv_hrtime();
			return true;
		}
	}
	else if ( ! m_bGotRanges && ! m_bTigerFetch && ! m_bMetaFetch )
	{
		m_pSource->SetAvailableRanges( nullptr );
	}
	
	if ( m_bRangeFault )
	{
		if ( Network.IsSelfIP( m_pHost.sin_addr ) )
		{
			Close( TRI_TRUE );
			return false;
		}
		
		m_nOffset = SIZE_UNKNOWN;
		SetState( dtsFlushing );
		m_tContent = m_mInput.tLast = uv_hrtime();
		
		return ReadFlush();
	}
	else if ( m_bTigerFetch )
	{
		if ( m_nContentLength == SIZE_UNKNOWN && !m_bKeepAlive )
		{
            // This should fix the PHEX TTH problem with closed connection.
            SetState( dtsTiger );

            return ReadTiger(); // doesn't actually read but updates timings
		}
		if ( ! m_bGotRange )
		{
			m_nOffset = 0;
			m_nLength = m_nContentLength;
		}
		else if ( m_nOffset > 0 )
		{
			Close( TRI_FALSE );
			return false;
		}
		
		if (	RazaStrICmp( m_sContentType.c_str(), L"application/tigertree-breadthfirst" ) &&
				RazaStrICmp( m_sContentType.c_str(), L"application/dime" ) && 
				RazaStrICmp( m_sContentType.c_str(), L"application/binary" ) ) // Content Type used by Phex 
		{
			Close( TRI_TRUE );
			return false;
		}
		
		SetState( dtsTiger );
		m_tContent = m_mInput.tLast = uv_hrtime();
		
		return ReadTiger();
	}
	else if ( m_bMetaFetch )
	{
		if ( ! m_bGotRange )
		{
			m_nOffset = 0;
			m_nLength = m_nContentLength;
		}
		
		SetState( dtsMetadata );
		m_tContent = m_mInput.tLast = uv_hrtime();
		
		return ReadMetadata();
	}
	else if ( ! m_bGotRange )
	{
		if ( m_nContentLength != SIZE_UNKNOWN )
		{
			if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
			{
				m_pDownload->SetSize( m_nContentLength );
			}
			else if ( m_pDownload->m_nSize != m_nContentLength )
			{
				Close( TRI_FALSE );
				return false;
			}
		}
		if ( m_nOffset == SIZE_UNKNOWN && ! m_pDownload->GetFragment( this ) )
		{
			Close( TRI_TRUE );
			return false;
		}
		
		if ( ! m_pDownload->IsPositionEmpty( 0 ) )
		{
			Close( TRI_TRUE );
			return false;
		}
		
		m_nOffset = 0;
		m_nLength = m_nContentLength;
	}
	else if ( CFailedSource* pBadSource = m_pDownload->LookupFailedSource( m_pSource->m_sURL.c_str() ) )
	{
		// We already have it added to the list but the source was offline
		if ( pBadSource->m_bOffline )
		{
			pBadSource->m_bOffline = false;
		}
		else
		{
			// Extend the period of keeping it in the failed sources list
			Close( TRI_FALSE );
			return false;
		}
	}
	
	if ( m_nContentLength != m_nLength )
	{
		Close( TRI_FALSE );
		return false;
	}
	
	if ( ! m_bKeepAlive ) m_pSource->m_bCloseConn = true;
	
	SetState( dtsDownloading );
	if ( ! m_pDownload->IsBoosted() )
		m_mInput.pLimit = m_mOutput.pLimit = &m_nBandwidth;
	m_nPosition = 0;
	m_tContent = m_mInput.tLast = uv_hrtime();
	
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read content

bool CDownloadTransferHTTPBase::ReadContent()
{
	std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
	CBuffer* pInput = GetInput();

	while ( pInput->m_nLength > 0 )
	{
		m_pSource->SetValid();

		uint64_t nLength	= std::min( (uint64_t)pInput->m_nLength, m_nLength - m_nPosition );
		bool bSubmit	= false;

		if ( m_bChunked )
		{
			bool bBreak	= false;
			switch( m_ChunkState )
			{
			case Header:
				if ( pInput->m_nLength >= 3 )
				{
					// Looking for "Length<CR><LF>"
					uint32_t i = 1;
					for ( ; i < pInput->m_nLength - 1; i++ )
					{
						if ( pInput->m_pBuffer[ i ]     == 0x0d &&
							 pInput->m_pBuffer[ i + 1 ] == 0x0a )
						{
							break;
						}
					}
					if ( i < pInput->m_nLength - 1 )
					{
						if ( std::sscanf( (const char*)pInput->m_pBuffer, "%" SCNx64,
							&m_nChunkLength ) == 1 )
						{
							if ( m_nChunkLength == 0 )
							{
								// Got last chunk "0<CR><LF>"
								m_ChunkState = Footer;
								
								// Now file size is known
								if ( m_pDownload->m_nSize == SIZE_UNKNOWN )
								{
									m_pDownload->SetSize( m_nDownloaded );
									m_pDownload->MakeComplete();
								}
							}
							else
								m_ChunkState = Body;
	                        
							// Cut header
							pInput->Remove( i + 2 );

							// Process rest of data
							continue;
						}
						else
						{
							// Bad format
							pInput->Clear();
							Close( TRI_FALSE );
							return false;
						}
					}
				}
				bBreak = true;
				break;

			case Body:
				assert( m_nChunkLength != 0 );
				assert( m_nChunkLength != SIZE_UNKNOWN );

				if ( nLength > m_nChunkLength )
				{
					// m_nChunkLength must be smaller than nLength so this cast
					// is safe
					nLength = m_nChunkLength;
				}
				m_nChunkLength -= nLength;
				if ( m_nChunkLength == 0 )
				{
					// Whole chunk readed
					m_ChunkState = BodyEnd;
					m_nChunkLength = SIZE_UNKNOWN;
				}
				break;

			case BodyEnd:
				assert( m_nChunkLength == SIZE_UNKNOWN );

				// Looking for "<CR><LF>"
				if ( pInput->m_nLength >= 2 )
				{
					if ( pInput->m_pBuffer[ 0 ] == 0x0d &&
						 pInput->m_pBuffer[ 1 ] == 0x0a )
					{
						m_ChunkState = Header;
						
						// Cut <CR><LF>
						pInput->Remove( 2 );

						// Process rest of data
						continue;
					}
					else
					{
						// Bad Format
						pInput->Clear();
						Close( TRI_FALSE );
						return false;
					}
				}
				bBreak = true;
				break;

			case Footer:
				assert( m_nChunkLength == 0 );

				// Bypass footer
				pInput->Clear();
				bBreak = true;
				break;
			}
			if ( bBreak )
				break;
		}

		if ( m_bRecvBackwards )
		{
			std::vector< uint8_t > pBuffer( (size_t)nLength );
			if ( pBuffer.empty() )
			{
				// Out of memory
				Close( TRI_TRUE );
				return false;
			}
			CBuffer::ReverseBuffer( pInput->m_pBuffer, pBuffer.data(), (size_t)nLength );
			bSubmit = m_pDownload->SubmitData( m_nOffset + m_nLength - m_nPosition - nLength, pBuffer.data(), nLength );
		}
		else
		{
			bSubmit = m_pDownload->SubmitData(
				m_nOffset + m_nPosition, pInput->m_pBuffer, nLength );
		}

		if ( m_bChunked )
			pInput->Remove( (size_t)nLength );
		else
			pInput->Clear();

		m_nPosition += nLength;
		m_nDownloaded += nLength;

		if ( ! bSubmit )
		{
			bool bUseful = m_pDownload->IsRangeUsefulEnough( this,
				m_bRecvBackwards ? m_nOffset : m_nOffset + m_nPosition,
				m_nLength - m_nPosition );
			if ( /* m_bInitiated || */ ! bUseful )
			{
				Close( TRI_TRUE );
				return false;
			}
		}
	}

	if ( m_nPosition >= m_nLength )
	{
		m_pSource->AddFragment( m_nOffset, m_nLength );
		if ( ! m_bKeepAlive )
		{
			// Server declared Connection: close; reconnect to resume instead of
			// sending another GET on a socket that is about to be closed.
			Close( TRI_TRUE, HTTP_CONNECTION_CLOSE_RETRY );
			return false;
		}
		return StartNextFragment();
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read Metadata

bool CDownloadTransferHTTPBase::ReadMetadata()
{
	std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
	CBuffer* pInput = GetInput();

	if ( pInput->m_nLength < m_nLength ) return true;
	
	std::wstring strXML = pInput->ReadString( (uint32_t)m_nLength, RazaEncodingUtf8 );
	
	if ( CXMLElement* pXML = CXMLElement::FromString( strXML.c_str(), true ) )
	{
		m_pDownload->MergeMetadata( pXML );
		delete pXML;
	}
	
	pInput->Remove( (uint32_t)m_nLength );
	
	return StartNextFragment();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read tiger tree

bool CDownloadTransferHTTPBase::ReadTiger(bool bDropped)
{
    // It is a fix for very slow DIME uploads, they get dropped while downloading (e.g. LimeWire).
    m_tContent = m_mInput.tLast = uv_hrtime();

    // Fix for PHEX TTH which never tell content length for DIME block to get into DIME decoding 
    // until the connection drops, if no content length specified and not keep-alive.
    if ( !m_bKeepAlive && m_nContentLength == SIZE_UNKNOWN ) return true;

	std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
	CBuffer* pInput = GetInput();

    if ( pInput->m_nLength < m_nLength ) return true;
	
	if ( RazaStrICmp( m_sContentType.c_str(), L"application/tigertree-breadthfirst" ) == 0 )
	{
		if ( m_pDownload->SetTigerTree( pInput->m_pBuffer, (uint32_t)m_nLength ) )
			m_pDownload->FindZerosRangesTreeTiger();

		pInput->Remove( (uint32_t)m_nLength );
	}
	else if ( RazaStrICmp( m_sContentType.c_str(), L"application/dime" ) == 0 ||
			  RazaStrICmp( m_sContentType.c_str(), L"application/binary" ) == 0 )
	{
		std::wstring strID, strType, strUUID = L"x";
		uint32_t nFlags, nBody;
		
		while ( pInput->ReadDIME( &nFlags, &strID, &strType, &nBody ) )
		{
			
			if ( ( nFlags & 1 ) && RazaStrICmp( strType.c_str(), L"text/xml" ) == 0 && nBody < 1024*1024 )
			{
				bool bSize = false, bDigest = false, bEncoding = false;
				std::wstring strXML;
				
				strXML = pInput->ReadString( nBody, RazaEncodingUtf8 );
				
				if ( CXMLElement* pXML = CXMLElement::FromString( strXML.c_str() ) )
				{
					if ( pXML->IsNamed( L"hashtree" ) )
					{
						if ( CXMLElement* pxFile = pXML->GetElementByName( L"file" ) )
						{
							uint64_t nSize = 0;
							RazaParseU64( pxFile->GetAttributeValue( L"size" ).c_str(), &nSize );
							bSize = ( nSize == m_pDownload->m_nSize );
						}
						if ( CXMLElement* pxDigest = pXML->GetElementByName( L"digest" ) )
						{
							if ( RazaStrICmp( pxDigest->GetAttributeValue( L"type" ).c_str(), L"http://open-content.net/spec/digest/tiger" ) == 0 )
							{
								bDigest = ( pxDigest->GetAttributeValue( L"outputsize" ) == L"24" );
							}
						}
						if ( CXMLElement* pxTree = pXML->GetElementByName( L"serializedtree" ) )
						{
							bEncoding = ( RazaStrICmp( pxTree->GetAttributeValue( L"type" ).c_str(), L"http://open-content.net/spec/thex/breadthfirst" ) == 0 );
							strUUID = pxTree->GetAttributeValue( L"uri" );
						}
					}
					delete pXML;
				}
				
				if ( ! bSize || ! bDigest || ! bEncoding ) break;
			}
			else if ( ( strID == strUUID || strID.empty() ) && RazaStrICmp( strType.c_str(), L"http://open-content.net/spec/thex/breadthfirst" ) == 0 )
			{
				if ( m_pDownload->SetTigerTree( pInput->m_pBuffer, nBody ) )
					m_pDownload->FindZerosRangesTreeTiger();
			}
			else if ( RazaStrICmp( strType.c_str(), L"http://edonkey2000.com/spec/md4-hashset" ) == 0 )
			{
				if ( m_pDownload->SetHashset( pInput->m_pBuffer, nBody ) )
					m_pDownload->FindZerosRangesHashset();
			}
			
			pInput->Remove( ( nBody + 3 ) & ~3 );
		}
		
		pInput->Clear();
	}

    // m_bKeepAlive == FALSE means that it was not keep-alive, so should just get disconnected.
    // after reading of DIME message
    // This might be better with returning FALSE because it is not keep alive connection
    // need to disconnect after the business
    if ( bDropped || ! m_bKeepAlive )
		return true;

	return StartNextFragment();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase read flushing

bool CDownloadTransferHTTPBase::ReadFlush()
{
	std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
	CBuffer* pInput = GetInput();

	if ( m_nContentLength == SIZE_UNKNOWN ) m_nContentLength = 0;
	
	uint64_t nRemove = std::min( (uint64_t)pInput->m_nLength, m_nContentLength );
	m_nContentLength -= nRemove;
	
	pInput->Remove( (size_t)nRemove );
	
	if ( m_nContentLength == 0 )
	{
		if ( m_bQueueFlag )
		{
			SetState( dtsQueued );
			if ( ! m_pDownload->IsBoosted() )
				m_mInput.pLimit = m_mOutput.pLimit = &Settings.Bandwidth.Request;
			m_tRequest = uv_hrtime() + (uint64_t)m_nRetryDelay * 1000000ull;

		}
		else if ( m_bRangeFault && !m_bGotRanges )
        {
			/* we got a "requested range unavailable" error but the source doesn't
			advertise available ranges; don't start to guess, try again later */
			Close( TRI_TRUE );
			return false;
        }
		else if ( m_bRangeFault && m_bGotRanges && m_nRequests >= 2 )
		{
			/* we made two requests already and the source does advertise available
            ranges, but we still managed to request a wrong one */
			// TODO: find the reason why this is happening
			Close( TRI_TRUE );
			return false;
		}
		else
		{
			if ( ! m_bKeepAlive )
			{
				Close( TRI_TRUE, HTTP_CONNECTION_CLOSE_RETRY );
				return false;
			}
			return StartNextFragment();
		}
	}
	
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransferHTTPBase dropped connection handler

void CDownloadTransferHTTPBase::OnDropped()
{
	if ( m_nState == dtsConnecting )
	{
		if ( m_pSource != nullptr ) m_pSource->PushRequest();
		Close( TRI_UNKNOWN );
	}
	else if ( m_nState == dtsBusy )
	{
		Close( TRI_TRUE, m_nRetryAfter );
	}
	else if ( m_nState == dtsTiger )
    {
        // this is basically for PHEX DIME download
		// It was closed connection with no content length, so assume the content length is equal to the 
		// size of buffer when the connection gets cut. It is important to set it because the DIME decoding 
		// code check if the content length is equals to size of buffer.
		m_nLength = m_nContentLength = GetInputLength();
		ReadTiger( true );
		// CDownloadTransfer::Close will resume the closed connection
        if ( m_pSource )
			m_pSource->m_bCloseConn = true;
		Close( TRI_TRUE );
    }
	else if ( m_bBusyFault || m_bQueueFlag )
	{
		Close( TRI_TRUE, m_nRetryAfter );
	}
	else if ( m_nState == dtsDownloading && m_nContentLength == SIZE_UNKNOWN &&
		m_pDownload->m_nSize == SIZE_UNKNOWN )
	{
		// Set file size as is
		m_pDownload->SetSize( m_nDownloaded );
		m_pDownload->MakeComplete();
		Close( TRI_TRUE );
	}
	else
	{
		Close( m_nState >= dtsDownloading ? TRI_TRUE : TRI_UNKNOWN );
	}
}

#include "DownloadTransferHTTP.h"
#include "DownloadTransferHTTPS.h"

CDownloadTransferHTTP::CDownloadTransferHTTP(CDownloadSource* pSource)
	: CDownloadTransferHTTPBase( pSource, false )
{
}

CDownloadTransferHTTPS::CDownloadTransferHTTPS(CDownloadSource* pSource)
	: CDownloadTransferHTTPBase( pSource, true )
{
}
