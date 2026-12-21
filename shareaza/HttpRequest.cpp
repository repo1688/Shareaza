

#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "HttpRequest.h"
#include "Network.h"
#include "Buffer.h"


//////////////////////////////////////////////////////////////////////
// CHttpRequest construction

CHttpRequest::CHttpRequest() :
	m_hInternet( NULL ),
	m_nLimit( 0 ),
	m_nStatusCode( 0 ),
//	m_pPost( NULL ),
	m_pResponse( NULL ),
	m_hNotifyWnd( NULL ),
	m_nNotifyMsg( NULL ),
	m_nNotifyParam( NULL ),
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
	m_pResponseHeaders.RemoveAll();
	
//	if ( m_pPost != NULL ) delete m_pPost;
//	m_pPost = NULL;
	
	if ( m_pResponse != NULL ) delete m_pResponse;
	m_pResponse = NULL;
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest request attributes

BOOL CHttpRequest::SetURL(const wchar_t* pszURL)
{
	if ( IsPending() ) 
		return FALSE;
	if ( pszURL == NULL || !(_tcsncmp(pszURL, L"http", 4) == 0 || _tcsncmp(pszURL, L"https", 5) == 0)) return FALSE;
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

/*void CHttpRequest::SetPostData(LPCVOID pBody, DWORD nBody)
{
	if ( IsPending() ) return;
	
	if ( m_pPost != NULL ) delete m_pPost;
	m_pPost = NULL;
	
	if ( pBody != NULL && nBody > 0 )
	{
		m_pPost = new CBuffer();
		m_pPost->Add( pBody, nBody );
	}
}*/

void CHttpRequest::LimitContentLength(uint32_t nLimit)
{
	if ( IsPending() ) return;
	m_nLimit = nLimit;
}

void CHttpRequest::SetNotify(HWND hWnd, UINT nMsg, WPARAM wParam)
{
	if ( IsPending() ) return;
	m_hNotifyWnd	= hWnd;
	m_nNotifyMsg	= nMsg;
	m_nNotifyParam	= wParam;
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
	return ( ! IsPending() && m_pResponseHeaders.Lookup( pszName, strOut ) ) ? strOut : L"";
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

	m_hInternet = NULL;
	m_nStatusCode = 0;
	m_sStatusString.clear();
	m_pResponseHeaders.RemoveAll();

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

BOOL CHttpRequest::IsFinished() const
{
	return ! IsPending() && m_nStatusCode;
}

void CHttpRequest::Cancel()
{
	if ( ! IsPending() ) return;

	if ( m_hInternet )
	{
		InternetCloseHandle( m_hInternet );
		m_hInternet = NULL;
	}

	CloseThread();
}

//////////////////////////////////////////////////////////////////////
// CHttpRequest thread run

void CHttpRequest::OnRun()
{
	assert( m_sURL.length() );
	assert( m_pResponse == NULL );

	m_hInternet = CNetwork::InternetOpen();
	if ( m_hInternet )
	{
		HINTERNET hURL = CNetwork::InternetOpenUrl( m_hInternet, m_sURL.c_str(),
			m_sRequestHeaders.c_str(), (uint32_t)m_sRequestHeaders.length(),
			INTERNET_FLAG_KEEP_CONNECTION | INTERNET_FLAG_RELOAD |
			INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_CACHE_WRITE |
			( m_bUseCookie ? 0 : INTERNET_FLAG_NO_COOKIES ) );
		if ( hURL )
		{
			uint32_t nLength = 255;
			uint8_t nNull = 0;
			if ( ! IsThreadEnabled() || ! HttpQueryInfo( hURL, HTTP_QUERY_STATUS_TEXT,
				( m_sStatusString.resize( (std::max)( size_t( nLength ), m_sStatusString.size() ) ), &m_sStatusString[0] ), (LPDWORD)&nLength, 0 ) ) nLength = 0;
			m_sStatusString.resize( nLength );
			if ( m_sStatusString.length() )
			{
				m_pResponse = new CBuffer();
				uint32_t nRemaining = 0;
				for ( ; IsThreadEnabled() &&
					InternetQueryDataAvailable( hURL, (LPDWORD)&nRemaining, 0, 0 ) &&
					nRemaining > 0 &&
					m_pResponse->EnsureBuffer( nRemaining ); )
				{
					if ( ! InternetReadFile( hURL, m_pResponse->m_pBuffer +
						m_pResponse->m_nLength, nRemaining, (LPDWORD)&nRemaining ) ) break;
					m_pResponse->m_nLength += nRemaining;
					if ( m_nLimit > 0 && m_pResponse->m_nLength > m_nLimit ) break;
				}
				if ( IsThreadEnabled() && nRemaining == 0 )
				{
					nLength = 0;
					HttpQueryInfo( hURL, HTTP_QUERY_RAW_HEADERS, &nNull, (LPDWORD)&nLength, 0 );
					if ( nLength )
					{
						wchar_t* pszHeaders = new wchar_t[ nLength + 1 ];
						pszHeaders[ 0 ] = pszHeaders[ 1 ] = 0;
						HttpQueryInfo( hURL, HTTP_QUERY_RAW_HEADERS, pszHeaders, (LPDWORD)&nLength, 0 );
						for ( wchar_t* pszHeader = pszHeaders ; *pszHeader ; )
						{
							std::wstring strHeader( pszHeader );
							pszHeader += strHeader.length() + 1;
							int32_t nColon = strHeader.find(  ':'  );
							if ( nColon > 0 )
							{
								std::wstring strValue, strName = strHeader.substr( 0,  nColon  );
								strName.erase( 0, strName.find_first_not_of( L" \t\r\n" ) ), strName.erase( strName.find_last_not_of( L" \t\r\n" ) + 1 );
								while ( m_pResponseHeaders.Lookup( strName, strValue ) )
									strName += L'_';
								strValue = strHeader.substr( (std::min)( size_t(  nColon + 1  ), strHeader.size() ) );
								strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) ), strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );
								m_pResponseHeaders[  strName ] =  strValue ;
							}
						}
						delete [] pszHeaders;

						nLength = 4;
						HttpQueryInfo( hURL, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER,
							&m_nStatusCode, (LPDWORD)&nLength, 0 );
					}
				}
			}
			InternetCloseHandle( hURL );
		}
		if ( m_hInternet )
		{
			InternetCloseHandle( m_hInternet );
			m_hInternet = NULL;
		}
	}

	if ( m_hNotifyWnd )
	{
		PostMessage( m_hNotifyWnd, m_nNotifyMsg, m_nNotifyParam, 0 );
	}
}

void CHttpRequest::EnableCookie(bool bEnable)
{
	m_bUseCookie = bEnable;
}
