
#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "HttpRequest.h"
#include "Buffer.h"

#include <openssl/ssl.h>


// Native HTTP/HTTPS client request driven by a per-request libuv loop and
// OpenSSL. No WinINet, no compatibility wrapper: the request thread owns one
// uv_loop_t and polls the non-blocking socket directly until the response is
// complete or the thread is cancelled.

#define HTTP_REQUEST_TIMEOUT_NS	( 30ull * 1000ull * 1000ull * 1000ull )
#define HTTP_MAX_REDIRECTS		5

namespace {

struct CHttpRequestState
{
	uv_loop_t			loop;
	uv_getaddrinfo_t	resolve;
	uv_tcp_t			tcp;
	uv_connect_t		connect;
	uv_poll_t			poll;
	uv_timer_t			timer;
	SSL_CTX*			ctx;
	SSL*				ssl;
	void*				pOwner;
	std::string			sHost;
	std::string			sService;
	std::string			sPath;
	std::string			sRequest;
	std::string			sRaw;
	size_t				nSent;
	uint64_t			tStart;
	uint32_t			nLimit;
	bool				bHttps;
	bool				bResolveInit;
	bool				bTcpInit;
	bool				bConnectInit;
	bool				bPollInit;
	bool				bTimerInit;
	bool				bHandshakeDone;
	bool				bSendDone;
	bool				bPollActive;
	bool				bFinished;
	int					nPollEvents;
};

std::string NarrowAscii(const std::wstring& sWide)
{
	std::string sOut;
	sOut.reserve( sWide.size() );
	for ( size_t i = 0 ; i < sWide.size() ; ++i )
	{
		sOut.push_back( (char)( sWide[ i ] & 0xFF ) );
	}
	return sOut;
}

std::wstring WidenAscii(const std::string& sNarrow)
{
	return std::wstring( sNarrow.begin(), sNarrow.end() );
}

std::wstring TrimAscii(const std::wstring& sText)
{
	size_t nFirst = sText.find_first_not_of( L" \t\r\n" );
	if ( nFirst == std::wstring::npos )
		return L"";
	size_t nLast = sText.find_last_not_of( L" \t\r\n" );
	return sText.substr( nFirst, nLast - nFirst + 1 );
}

bool ParseHttpUrl(const std::string& sURL, std::string& sHost, std::string& sService,
	std::string& sPath, bool& bHttps)
{
	size_t nScheme = sURL.find( "://" );
	if ( nScheme == std::string::npos )
		return false;

	bHttps = ( _strnicmp( sURL.c_str(), "https://", 8 ) == 0 );
	size_t nStart = nScheme + 3;
	size_t nSlash = sURL.find( '/', nStart );
	std::string sAuthority = ( nSlash == std::string::npos ) ? sURL.substr( nStart ) : sURL.substr( nStart, nSlash - nStart );
	sPath = ( nSlash == std::string::npos ) ? "/" : sURL.substr( nSlash );
	if ( sPath.empty() )
		sPath = "/";

	sHost.clear();
	sService.clear();

	if ( ! sAuthority.empty() && sAuthority[ 0 ] == '[' )
	{
		size_t nClose = sAuthority.find( ']' );
		if ( nClose == std::string::npos || nClose == 1 )
			return false;
		sHost = sAuthority.substr( 1, nClose - 1 );
		if ( nClose + 1 < sAuthority.size() )
		{
			if ( sAuthority[ nClose + 1 ] != ':' )
				return false;
			sService = sAuthority.substr( nClose + 2 );
		}
	}
	else
	{
		size_t nColon = sAuthority.rfind( ':' );
		if ( nColon != std::string::npos )
		{
			sHost = sAuthority.substr( 0, nColon );
			sService = sAuthority.substr( nColon + 1 );
		}
		else
		{
			sHost = sAuthority;
		}
	}

	if ( sHost.empty() )
		return false;
	if ( sService.empty() )
		sService = bHttps ? "443" : "80";

	return true;
}

std::string ResolveRelativeUrl(const std::string& sBase, const std::string& sLocation)
{
	if ( sLocation.empty() )
		return "";
	if ( sLocation.find( "://" ) != std::string::npos )
		return sLocation;

	size_t nScheme = sBase.find( "://" );
	size_t nSlash = ( nScheme == std::string::npos ) ? std::string::npos : sBase.find( '/', nScheme + 3 );
	std::string sOrigin = ( nSlash == std::string::npos ) ? sBase : sBase.substr( 0, nSlash );

	if ( sLocation[ 0 ] == '/' )
		return sOrigin + sLocation;
	if ( sLocation[ 0 ] == '?' || sLocation[ 0 ] == '#' )
		return sOrigin + "/" + sLocation;

	std::string sDir;
	if ( nSlash != std::string::npos )
	{
		size_t nQuery = sBase.find_first_of( "?#", nSlash );
		sDir = ( nQuery == std::string::npos ) ? sBase.substr( nSlash ) : sBase.substr( nSlash, nQuery - nSlash );
	}
	size_t nLastSlash = sDir.rfind( '/' );
	sDir = ( nLastSlash == std::string::npos ) ? "/" : sDir.substr( 0, nLastSlash + 1 );
	return sOrigin + sDir + sLocation;
}

bool IsResponseComplete(CHttpRequestState* pState)
{
	size_t nHeaderEnd = pState->sRaw.find( "\r\n\r\n" );
	if ( nHeaderEnd == std::string::npos )
		return false;
	if ( pState->nLimit == 0 )
		return false;
	size_t nBody = pState->sRaw.size() - ( nHeaderEnd + 4 );
	return nBody >= pState->nLimit;
}

void StartPoll(CHttpRequestState* pState, int nEvents);

void FinishRequest(CHttpRequestState* pState, int nError)
{
	if ( pState->bFinished )
		return;
	pState->bFinished = true;

	if ( pState->bResolveInit )
	{
		uv_cancel( (uv_req_t*)&pState->resolve );
		pState->bResolveInit = false;
	}
	if ( pState->bPollInit )
	{
		if ( pState->bPollActive )
			uv_poll_stop( &pState->poll );
		uv_close( (uv_handle_t*)&pState->poll, NULL );
		pState->bPollInit = false;
		pState->bPollActive = false;
	}
	if ( pState->bTcpInit )
	{
		uv_close( (uv_handle_t*)&pState->tcp, NULL );
		pState->bTcpInit = false;
	}
	if ( pState->bTimerInit )
	{
		uv_close( (uv_handle_t*)&pState->timer, NULL );
		pState->bTimerInit = false;
	}
	if ( pState->ssl )
	{
		SSL_free( pState->ssl );
		pState->ssl = NULL;
	}
	if ( pState->ctx )
	{
		SSL_CTX_free( pState->ctx );
		pState->ctx = NULL;
	}
	(void)nError;
}

void Advance(CHttpRequestState* pState);

void PollStep(uv_poll_t* pHandle, int nStatus, int nEvents)
{
	CHttpRequestState* pState = (CHttpRequestState*)pHandle->data;
	if ( pState->bFinished )
		return;
	if ( nStatus < 0 )
	{
		FinishRequest( pState, nStatus );
		return;
	}
	(void)nEvents;
	Advance( pState );
}

void StartPoll(CHttpRequestState* pState, int nEvents)
{
	if ( pState->bFinished )
		return;
	pState->nPollEvents = nEvents;
	pState->bPollActive = true;
	uv_poll_start( &pState->poll, nEvents, PollStep );
}

void Advance(CHttpRequestState* pState)
{
	if ( pState->bFinished )
		return;

	int nEvents = 0;
	bool bWantEvents = false;
	bool bProgress = true;

	for ( int i = 0 ; i < 16 && bProgress && ! pState->bFinished ; ++i )
	{
		bProgress = false;

		if ( pState->bHttps && ! pState->bHandshakeDone )
		{
			int nResult = SSL_do_handshake( pState->ssl );
			if ( nResult == 1 )
			{
				pState->bHandshakeDone = true;
				bProgress = true;
			}
			else
			{
				int nError = SSL_get_error( pState->ssl, nResult );
				if ( nError == SSL_ERROR_WANT_READ )
				{
					nEvents = UV_READABLE;
					bWantEvents = true;
				}
				else if ( nError == SSL_ERROR_WANT_WRITE )
				{
					nEvents = UV_WRITABLE;
					bWantEvents = true;
				}
				else
				{
					FinishRequest( pState, nError );
					return;
				}
				break;
			}
		}

		if ( ! pState->bSendDone )
		{
			int nLeft = (int)( pState->sRequest.size() - pState->nSent );
			int nResult = pState->bHttps
				? SSL_write( pState->ssl, pState->sRequest.data() + pState->nSent, nLeft )
				: ::send( (SOCKET)pState->tcp.socket, pState->sRequest.data() + pState->nSent, nLeft, 0 );

			if ( nResult > 0 )
			{
				pState->nSent += (size_t)nResult;
				if ( pState->nSent >= pState->sRequest.size() )
					pState->bSendDone = true;
				bProgress = true;
			}
			else
			{
				int nError = pState->bHttps ? SSL_get_error( pState->ssl, nResult ) : WSAGetLastError();
				if ( pState->bHttps )
				{
					if ( nError == SSL_ERROR_WANT_READ )
					{
						nEvents = UV_READABLE;
						bWantEvents = true;
						break;
					}
					if ( nError == SSL_ERROR_WANT_WRITE )
					{
						nEvents = UV_WRITABLE;
						bWantEvents = true;
						break;
					}
				}
				else if ( nError == WSAEWOULDBLOCK )
				{
					nEvents = UV_WRITABLE;
					bWantEvents = true;
					break;
				}
				FinishRequest( pState, nError );
				return;
			}
		}

		if ( pState->bSendDone )
		{
			char pBuffer[ 8192 ];
			int nResult = pState->bHttps
				? SSL_read( pState->ssl, pBuffer, sizeof( pBuffer ) )
				: ::recv( (SOCKET)pState->tcp.socket, pBuffer, sizeof( pBuffer ), 0 );

			if ( nResult > 0 )
			{
				pState->sRaw.append( pBuffer, (size_t)nResult );
				bProgress = true;
				if ( IsResponseComplete( pState ) )
				{
					FinishRequest( pState, 0 );
					return;
				}
			}
			else if ( nResult == 0 )
			{
				FinishRequest( pState, 0 );
				return;
			}
			else
			{
				int nError = pState->bHttps ? SSL_get_error( pState->ssl, nResult ) : WSAGetLastError();
				if ( pState->bHttps )
				{
					if ( nError == SSL_ERROR_WANT_READ )
					{
						nEvents = UV_READABLE;
						bWantEvents = true;
						break;
					}
					if ( nError == SSL_ERROR_WANT_WRITE )
					{
						nEvents = UV_WRITABLE;
						bWantEvents = true;
						break;
					}
				}
				else if ( nError == WSAEWOULDBLOCK )
				{
					nEvents = UV_READABLE;
					bWantEvents = true;
					break;
				}
				FinishRequest( pState, 0 );
				return;
			}
		}
	}

	if ( ! pState->bFinished )
	{
		if ( ! bWantEvents )
		{
			if ( ! pState->bSendDone )
				nEvents |= UV_WRITABLE;
			nEvents |= UV_READABLE;
		}
		StartPoll( pState, nEvents ? nEvents : UV_READABLE );
	}
}

void OnTimer(uv_timer_t* pHandle)
{
	CHttpRequestState* pState = (CHttpRequestState*)pHandle->data;
	if ( pState->bFinished )
		return;

	CHttpRequest* pOwner = (CHttpRequest*)pState->pOwner;
	if ( ! pOwner->IsThreadEnabled() || uv_hrtime() - pState->tStart > HTTP_REQUEST_TIMEOUT_NS )
		FinishRequest( pState, -1 );
}

void OnConnected(uv_connect_t* pReq, int nStatus)
{
	CHttpRequestState* pState = (CHttpRequestState*)pReq->data;
	if ( pState->bFinished )
		return;
	if ( nStatus < 0 )
	{
		FinishRequest( pState, nStatus );
		return;
	}

	uv_tcp_nodelay( &pState->tcp, 1 );

	if ( uv_poll_init_socket( &pState->loop, &pState->poll, pState->tcp.socket ) != 0 )
	{
		FinishRequest( pState, -1 );
		return;
	}
	pState->bPollInit = true;
	pState->poll.data = pState;

	if ( pState->bHttps )
	{
		SSL_library_init();
		SSL_load_error_strings();
		pState->ctx = SSL_CTX_new( TLS_client_method() );
		if ( pState->ctx == NULL )
		{
			FinishRequest( pState, -1 );
			return;
		}
		pState->ssl = SSL_new( pState->ctx );
		if ( pState->ssl == NULL )
		{
			FinishRequest( pState, -1 );
			return;
		}
		SSL_set_tlsext_host_name( pState->ssl, pState->sHost.c_str() );
		if ( SSL_set_fd( pState->ssl, (int)pState->tcp.socket ) != 1 )
		{
			FinishRequest( pState, -1 );
			return;
		}
		SSL_set_connect_state( pState->ssl );
	}

	Advance( pState );
}

void OnResolved(uv_getaddrinfo_t* pReq, int nStatus, addrinfo* pRes)
{
	CHttpRequestState* pState = (CHttpRequestState*)pReq->data;
	if ( pRes != NULL )
	{
		if ( ! pState->bFinished && nStatus == 0 )
		{
			for ( addrinfo* pAddr = pRes ; pAddr != NULL ; pAddr = pAddr->ai_next )
			{
				if ( uv_tcp_init( &pState->loop, &pState->tcp ) != 0 )
					continue;
				pState->bTcpInit = true;
				pState->connect.data = pState;
				if ( uv_tcp_connect( &pState->connect, &pState->tcp, pAddr->ai_addr, OnConnected ) == 0 )
				{
					pState->bConnectInit = true;
					break;
				}
				uv_close( (uv_handle_t*)&pState->tcp, NULL );
				pState->bTcpInit = false;
			}
		}
		uv_freeaddrinfo( pRes );
	}
	if ( ! pState->bFinished && ( nStatus < 0 || ! pState->bTcpInit ) )
		FinishRequest( pState, nStatus );
}

bool RunHttpOnce(CHttpRequest* pOwner, const std::string& sURL,
	const std::wstring& sHeaders, uint32_t nLimit, std::string& sRawOut)
{
	CHttpRequestState oState = {};
	oState.pOwner = pOwner;
	oState.nLimit = nLimit;

	if ( ! ParseHttpUrl( sURL, oState.sHost, oState.sService, oState.sPath, oState.bHttps ) )
		return false;

	std::string sHostHeader = oState.sHost;
	if ( oState.sHost.find( ':' ) != std::string::npos )
		sHostHeader = "[" + oState.sHost + "]";
	if ( ( ! oState.bHttps && oState.sService != "80" ) || ( oState.bHttps && oState.sService != "443" ) )
		sHostHeader += ":" + oState.sService;

	oState.sRequest = oState.bHttps ? "GET " : "GET ";
	oState.sRequest += oState.sPath;
	oState.sRequest += " HTTP/1.1\r\nHost: ";
	oState.sRequest += sHostHeader;
	oState.sRequest += "\r\n";

	const std::wstring sAgent = Settings.SmartAgent();
	if ( ! sAgent.empty() )
	{
		oState.sRequest += "User-Agent: ";
		oState.sRequest += NarrowAscii( sAgent );
		oState.sRequest += "\r\n";
	}

	oState.sRequest += NarrowAscii( sHeaders );
	oState.sRequest += "Connection: close\r\n\r\n";

	if ( uv_loop_init( &oState.loop ) != 0 )
		return false;
	if ( uv_timer_init( &oState.loop, &oState.timer ) != 0 )
	{
		uv_loop_close( &oState.loop );
		return false;
	}
	oState.bTimerInit = true;
	oState.timer.data = &oState;
	uv_timer_start( &oState.timer, OnTimer, 100, 100 );
	oState.tStart = uv_hrtime();

	addrinfo oHints = {};
	oHints.ai_family = AF_UNSPEC;
	oHints.ai_socktype = SOCK_STREAM;
	oHints.ai_protocol = IPPROTO_TCP;

	oState.resolve.data = &oState;
	oState.bResolveInit = true;
	int nResolve = uv_getaddrinfo( &oState.loop, &oState.resolve, OnResolved,
		oState.sHost.c_str(), oState.sService.c_str(), &oHints );
	if ( nResolve != 0 )
	{
		FinishRequest( &oState, nResolve );
	}
	else
	{
		uv_run( &oState.loop, UV_RUN_DEFAULT );
	}

	sRawOut = oState.sRaw;
	uv_loop_close( &oState.loop );
	return ! sRawOut.empty();
}

bool LookupHeader(const StringIMap& oHeaders, const std::wstring& sName, std::wstring& sValue)
{
	auto it = oHeaders.find( sName );
	if ( it == oHeaders.end() )
		return false;
	sValue = it->second;
	return true;
}

void ParseResponse(CHttpRequest* pOwner, const std::string& sRaw,
	int32_t& nStatusCode, std::wstring& sStatusString,
	StringIMap& oHeaders, CBuffer*& pResponse, std::string& sLocation)
{
	size_t nHeaderEnd = sRaw.find( "\r\n\r\n" );
	if ( nHeaderEnd == std::string::npos )
		nHeaderEnd = sRaw.find( "\n\n" );
	if ( nHeaderEnd == std::string::npos )
		return;

	size_t nLineEnd = sRaw.find( '\n' );
	if ( nLineEnd == std::string::npos || nLineEnd > nHeaderEnd )
		nLineEnd = nHeaderEnd;
	std::string sStatusLine = sRaw.substr( 0, nLineEnd );
	if ( ! sStatusLine.empty() && sStatusLine[ sStatusLine.size() - 1 ] == '\r' )
		sStatusLine.erase( sStatusLine.size() - 1 );

	// HTTP/1.1 200 OK
	size_t nSpace = sStatusLine.find( ' ' );
	if ( nSpace != std::string::npos )
	{
		size_t nSecond = sStatusLine.find( ' ', nSpace + 1 );
		std::string sCode = ( nSecond == std::string::npos )
			? sStatusLine.substr( nSpace + 1 ) : sStatusLine.substr( nSpace + 1, nSecond - nSpace - 1 );
		nStatusCode = (int32_t)atoi( sCode.c_str() );
		if ( nSecond != std::string::npos )
			sStatusString = WidenAscii( sStatusLine.substr( nSecond + 1 ) );
	}

	size_t nPos = nLineEnd + 1;
	while ( nPos < nHeaderEnd )
	{
		size_t nEnd = sRaw.find( '\n', nPos );
		if ( nEnd == std::string::npos || nEnd > nHeaderEnd )
			nEnd = nHeaderEnd;
		std::string sLine = sRaw.substr( nPos, nEnd - nPos );
		if ( ! sLine.empty() && sLine[ sLine.size() - 1 ] == '\r' )
			sLine.erase( sLine.size() - 1 );
		size_t nColon = sLine.find( ':' );
		if ( nColon > 0 )
		{
			std::wstring sName = TrimAscii( WidenAscii( sLine.substr( 0, nColon ) ) );
			std::wstring sValue = TrimAscii( WidenAscii( sLine.substr( nColon + 1 ) ) );
			std::wstring sExisting;
			while ( LookupHeader( oHeaders, sName, sExisting ) )
				sName += L'_';
			oHeaders[ sName ] = sValue;
			if ( _wcsicmp( sName.c_str(), L"Location" ) == 0 )
				sLocation = NarrowAscii( sValue );
		}
		nPos = nEnd + 1;
	}

	// Skip LF-only header terminators as well as CRLF ones.
	size_t nBodyStart = nHeaderEnd + 4;
	if ( sRaw.compare( nHeaderEnd, 2, "\r\n" ) != 0 )
		nBodyStart = nHeaderEnd + 2;
	if ( nBodyStart > sRaw.size() )
		nBodyStart = sRaw.size();
	std::string sBody = sRaw.substr( nBodyStart );

	// Decode HTTP/1.1 chunked transfer encoding when present.
	std::wstring sEncoding;
	if ( LookupHeader( oHeaders, L"Transfer-Encoding", sEncoding ) &&
		_wcsicmp( sEncoding.c_str(), L"chunked" ) == 0 )
	{
		std::string sDecoded;
		size_t nOff = 0;
		for ( ;; )
		{
			size_t nEol = sBody.find( "\r\n", nOff );
			if ( nEol == std::string::npos )
				break;
			std::string sSize = sBody.substr( nOff, nEol - nOff );
			size_t nSemi = sSize.find( ';' );
			if ( nSemi != std::string::npos )
				sSize = sSize.substr( 0, nSemi );
			uint32_t nChunk = (uint32_t)strtoul( sSize.c_str(), NULL, 16 );
			size_t nData = nEol + 2;
			if ( nChunk == 0 || nData + nChunk > sBody.size() )
				break;
			sDecoded.append( sBody, nData, nChunk );
			nOff = nData + nChunk + 2;
		}
		sBody = sDecoded;
	}

	if ( ! sBody.empty() )
	{
		CBuffer* pBuffer = new CBuffer();
		if ( pBuffer->EnsureBuffer( (uint32_t)sBody.size() ) )
		{
			memcpy( pBuffer->m_pBuffer, sBody.data(), sBody.size() );
			pBuffer->m_nLength = (uint32_t)sBody.size();
			pResponse = pBuffer;
			pBuffer = NULL;	// Ownership transferred to the caller
		}
		else
			delete pBuffer;
	}
}

} // namespace


//////////////////////////////////////////////////////////////////////
// CHttpRequest construction

CHttpRequest::CHttpRequest() :
	m_bCancelled( false ),
	m_nLimit( 0 ),
	m_nStatusCode( 0 ),
	m_pResponse( NULL ),
	m_bUseCookie( true )
{
}

CHttpRequest::~CHttpRequest()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest clear

void CHttpRequest::Clear()
{
	Cancel();

	m_sURL.clear();
	m_sRequestHeaders.clear();

	m_nLimit		= 0;
	m_nStatusCode	= 0;

	m_sStatusString.clear();
	m_pResponseHeaders.clear();

	if ( m_pResponse != NULL ) delete m_pResponse;
	m_pResponse = NULL;
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest request attributes

BOOL CHttpRequest::SetURL(const wchar_t* pszURL)
{
	if ( IsPending() )
		return FALSE;
	if ( pszURL == NULL || !(wcsncmp(pszURL, L"http", 4) == 0 || wcsncmp(pszURL, L"https", 5) == 0)) return FALSE;
	m_sURL = pszURL;
	return TRUE;
}

std::wstring CHttpRequest::GetURL() const
{
	return m_sURL;
}

void CHttpRequest::AddHeader(const wchar_t* pszKey, const wchar_t* pszValue)
{
	if ( IsPending() ) return;

	m_sRequestHeaders += pszKey;
	m_sRequestHeaders += L": ";
	m_sRequestHeaders += pszValue;
	m_sRequestHeaders += L"\r\n";
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest response attributes

int32_t CHttpRequest::GetStatusCode() const
{
	return IsPending() ? 0 : m_nStatusCode;
}

bool CHttpRequest::GetStatusSuccess() const
{
	return ! IsPending() && m_nStatusCode >= 200 && m_nStatusCode < 300;
}

std::wstring CHttpRequest::GetStatusString() const
{
	return IsPending() ? L"" : m_sStatusString;
}

std::wstring CHttpRequest::GetHeader(const wchar_t* pszName) const
{
	std::wstring strOut;
	if ( IsPending() ) return L"";
	auto it = m_pResponseHeaders.find( pszName );
	return ( it != m_pResponseHeaders.end() ) ? it->second : L"";
}

std::wstring CHttpRequest::GetResponseString(UINT nCodePage) const
{
	return ( ! IsPending() && m_pResponse ) ?
		m_pResponse->ReadString( m_pResponse->m_nLength, nCodePage ) : L"";
}

CBuffer* CHttpRequest::GetResponseBuffer() const
{
	return IsPending() ? NULL : m_pResponse;
}

BOOL CHttpRequest::InflateResponse()
{
	if ( IsPending() || m_pResponse == NULL )
		return FALSE;

	std::wstring strEncoding( GetHeader( L"Content-Encoding" ) );

	if ( _wcsicmp( strEncoding.c_str(), L"deflate" ) == 0 )
	{
		return RazaCompression::Inflate( *m_pResponse );
	}
	else if ( _wcsicmp( strEncoding.c_str(), L"gzip" ) == 0 )
	{
		return RazaCompression::Ungzip( *m_pResponse );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest process control

bool CHttpRequest::Execute(bool bBackground)
{
	if ( IsPending() || m_sURL.empty() )
		return false;

	m_bCancelled.store( false );
	m_nStatusCode = 0;
	m_sStatusString.clear();
	m_pResponseHeaders.clear();

	if ( m_pResponse )
		delete m_pResponse;
	m_pResponse = NULL;

	if ( ! BeginThread( "HTTPRequest" ) )
		return false;

	if ( bBackground )
	{
		return true;
	}
	else
	{
		Wait();
		return GetStatusSuccess();
	}
}

BOOL CHttpRequest::IsPending() const
{
	return IsThreadAlive();
}

void CHttpRequest::Cancel()
{
	if ( ! IsPending() ) return;

	m_bCancelled.store( true );
	CloseThread();
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest thread run

void CHttpRequest::OnRun()
{
	assert( m_sURL.length() );
	assert( m_pResponse == NULL );

	std::string sCurrent = NarrowAscii( m_sURL );
	std::string sRaw;

	for ( int nRedirect = 0 ; nRedirect <= HTTP_MAX_REDIRECTS ; ++nRedirect )
	{
		sRaw.clear();
		if ( ! RunHttpOnce( this, sCurrent, m_sRequestHeaders, m_nLimit, sRaw ) || sRaw.empty() )
			break;

		int32_t nCode = 0;
		std::wstring sStatus;
		StringIMap oHeaders;
		CBuffer* pBody = NULL;
		std::string sLocation;
		ParseResponse( this, sRaw, nCode, sStatus, oHeaders, pBody, sLocation );

		m_nStatusCode = nCode;
		m_sStatusString = sStatus;
		m_pResponseHeaders = oHeaders;
		m_pResponse = pBody;

		if ( ( nCode == 301 || nCode == 302 || nCode == 303 || nCode == 307 || nCode == 308 ) &&
			! sLocation.empty() && nRedirect < HTTP_MAX_REDIRECTS )
		{
			std::string sNext = ResolveRelativeUrl( sCurrent, sLocation );
			if ( sNext.empty() || sNext == sCurrent )
				break;
			sCurrent = sNext;
			delete m_pResponse;
			m_pResponse = NULL;
			continue;
		}
		break;
	}
}

void CHttpRequest::EnableCookie(bool bEnable)
{
	m_bUseCookie = bEnable;
}
