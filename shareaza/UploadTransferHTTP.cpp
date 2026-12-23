#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "LibraryFolders.h"
#include "Uploads.h"
#include "UploadFile.h"
#include "UploadFiles.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "UploadTransferHTTP.h"
#include "TransferFile.h"
#include "Transfers.h"
#include "Remote.h"
#include "Statistics.h"
#include "Buffer.h"
#include "Schema.h"
#include "XML.h"
#include "VendorCache.h"

#include "Network.h"
#include "Library.h"
#include "SharedFile.h"
#include "Downloads.h"
#include "Download.h"

#include "LocalSearch.h"
#include "Neighbours.h"
#include "Neighbour.h"
#include "G2Packet.h"
#include "GProfile.h"
#include "Security.h"


//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP construction

CUploadTransferHTTP::CUploadTransferHTTP() :
	CUploadTransfer		( PROTOCOL_HTTP )
,	m_bHead				( FALSE )
,	m_bConnectHdr		( FALSE )
,	m_bKeepAlive		( TRUE )
,	m_nAccept			( 0 )
,	m_bDeflate			( FALSE )
,	m_bBackwards		( FALSE )
,	m_bRange			( FALSE )
,	m_bQueueMe			( FALSE )
,	m_bNotShareaza		( FALSE )
,	m_nGnutella			( 0 )
,	m_nReaskMultiplier	( 1 )
,	m_bTigerTree		( FALSE )
,	m_bHashset			( FALSE )
,	m_bMetadata			( FALSE )
{
}

CUploadTransferHTTP::~CUploadTransferHTTP()
{
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP attach to connection

void CUploadTransferHTTP::AttachTo(CConnection* pConnection)
{
	CUploadTransfer::AttachTo( pConnection );

	wprintf( L"Incoming connection from %s is a HTTP upload request.\n", m_sAddress.c_str() );

	m_mInput.pLimit		= &Settings.Bandwidth.Request;
	m_mOutput.pLimit	= &m_nBandwidth;

	m_nState	= upsRequest;
	m_tRequest	= m_tConnected;

	OnRead();
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP read handler

BOOL CUploadTransferHTTP::OnRead()
{
	CUploadTransfer::OnRead();

	switch ( m_nState )
	{
	case upsRequest:
	case upsQueued:
		if ( ! ReadRequest() ) return FALSE;
		if ( m_nState != upsHeaders ) break;

	case upsHeaders:
		return ReadHeaders();

	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP read : request line

BOOL CUploadTransferHTTP::ReadRequest()
{
	std::wstring strLine;

	if ( ! Read( strLine ) ) return TRUE;
	if ( strLine.length() > HTTP_HEADER_MAX_LINE ) strLine = L"#LINE_TOO_LONG#";

	wprintf( L"%s >> UPLOAD REQUEST: %s\n", m_sAddress.c_str(), strLine.c_str() );

	if ( m_nState == upsQueued && m_pQueue != NULL )
	{
		uint32_t tLimit = Settings.Uploads.QueuePollMin;

		tLimit *= m_nReaskMultiplier;

		if ( GetTickCount() - m_tRequest < tLimit )
		{
			Close( IDS_UPLOAD_BUSY_FAST );
			return FALSE;
		}
	}

	int32_t nChar = strLine.find(  L" HTTP/"  );

	if ( strLine.length() < 14 || nChar < 5 ||
		 ( strLine.substr( 0,  4  ) != L"GET " && strLine.substr( 0,  5  ) != L"HEAD " ) )
	{
		Close( IDS_UPLOAD_NOHTTP );
		return FALSE;
	}

	ClearRequest();

	m_bHead			= ( strLine.substr( 0,  5  ) == L"HEAD " );
	m_bConnectHdr	= FALSE;
	m_bKeepAlive	= TRUE;
	m_nAccept		= 0;
	m_bDeflate		= FALSE;
	m_bBackwards	= FALSE;
	m_bRange		= FALSE;
	m_bQueueMe		= FALSE;
	m_bNotShareaza  = FALSE;
	m_bMetadata		= FALSE;
	m_bTigerTree	= FALSE;
	m_bHashset		= FALSE;

	m_sLocations.clear();
	m_sRanges.clear();

	std::wstring strRequest = strLine.substr( (std::min)( size_t(  m_bHead ? 5 : 4 ), strLine.size() ),  nChar - ( m_bHead ? 5 : 4 )  );

	if ( strRequest.length() > 5 && strRequest.substr( strRequest.size() - (std::min)( size_t(  1  ), strRequest.size() ) ) == L"/" )
	{
		strRequest = strRequest.substr( 0,  strRequest.length() - 1  );
	}

	strRequest = URLDecode( strRequest.c_str() );

	if ( strRequest != m_sRequest )
	{
		if ( m_sRequest.find(  L"/gnutella/tigertree/"  ) == std::wstring::npos &&
			 strRequest.find(  L"/gnutella/tigertree/"  ) == std::wstring::npos &&
			 m_sRequest.find(  L"/gnutella/thex/"  ) == std::wstring::npos &&
			 strRequest.find(  L"/gnutella/thex/"  ) == std::wstring::npos &&
			 m_sRequest.find(  L"/gnutella/metadata/"  ) == std::wstring::npos &&
			 strRequest.find(  L"/gnutella/metadata/"  ) == std::wstring::npos )
		{
			UploadQueues.Dequeue( this );
		}

		m_sRequest = strRequest;
	}

	m_nState	= upsHeaders;
	m_tRequest	= GetTickCount();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP read : headers

BOOL CUploadTransferHTTP::OnHeaderLine(std::wstring& strHeader, std::wstring& strValue)
{
	if ( ! CUploadTransfer::OnHeaderLine( strHeader, strValue ) )
		return FALSE;

	if ( _wcsicmp( strHeader.c_str(), L"Connection" ) == 0 )
	{
		if ( _wcsicmp( strValue.c_str(), L"Keep-Alive" ) == 0 ) m_bKeepAlive = TRUE;
		if ( _wcsicmp( strValue.c_str(), L"close" ) == 0 ) m_bKeepAlive = FALSE;
		m_bConnectHdr = TRUE;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Accept" ) == 0 )
	{
		if ( _tcsistr( strValue.c_str(), L"application/x-gnutella-packets" ) ) m_nAccept = 1;
		if ( _tcsistr( strValue.c_str(), L"application/x-gnutella2" ) ) m_nAccept = 2;
		if ( _tcsistr( strValue.c_str(), L"application/x-shareaza" ) ) m_nAccept = 2;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Accept-Encoding" ) == 0 )
	{
		if ( _tcsistr( strValue.c_str(), L"deflate" ) ) m_bDeflate = TRUE;
		if ( Settings.Uploads.AllowBackwards && _tcsistr( strValue.c_str(), L"backwards" ) ) m_bBackwards = TRUE;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Range" ) == 0 )
	{
		QWORD nFrom = 0, nTo = 0;

		if ( _stscanf( strValue.c_str(), L"bytes=%I64u-%I64u", &nFrom, &nTo ) == 2 )
		{
			m_nOffset	= nFrom;
			m_nLength	= nTo + 1 - nFrom;
			m_bRange	= TRUE;
		}
		else if ( _stscanf( strValue.c_str(), L"bytes=%I64u-", &nFrom ) == 1 )
		{
			m_nOffset	= nFrom;
			m_nLength	= SIZE_UNKNOWN;
			m_bRange	= TRUE;
		}
	}
	else if (	_wcsicmp( strHeader.c_str(), L"X-Gnutella-Content-URN" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"X-Content-URN" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"Content-URN" ) == 0 )
	{
		HashesFromURN( strValue.c_str() );
		m_nGnutella |= 1;
	}
	else if (	_wcsicmp( strHeader.c_str(), L"X-Gnutella-Alternate-Location" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"Alt-Location" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"X-Alt" ) == 0 )
	{
		if ( Settings.Library.SourceMesh )
			m_sLocations = strValue;
		m_nGnutella |= 1;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"X-NAlt" ) == 0 )
	{
		// Dead alt-sources
		const wchar_t* pszURN = m_sRequest.c_str() + 13;

		if ( CDownload* pDownload = Downloads.FindByURN( pszURN ) )
		{
			if ( Settings.Library.SourceMesh )
			{
				if ( strValue.find(  L"://"  ) == std::wstring::npos )
				{
					pDownload->AddSourceURLs( strValue.c_str(), TRUE );
				}
			}
		}
		m_nGnutella |= 1;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"X-Node" ) == 0 )
	{
		m_bNotShareaza = TRUE; // Shareaza doesn't send this header
	}
	else if ( _wcsicmp( strHeader.c_str(), L"X-Queue" ) == 0 )
	{
		m_bQueueMe = TRUE;
		m_nGnutella |= 1;
		if ( strValue == L"1.0" ) m_bNotShareaza = TRUE;			// Shareaza doesn't send this value
	}
	else if (	_wcsicmp( strHeader.c_str(), L"X-Nick" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"X-Name" ) == 0 ||
				_wcsicmp( strHeader.c_str(), L"X-UserName" ) == 0 )
	{
		m_sRemoteNick = URLDecode( strValue.c_str() );
	}
	else if ( _wcsicmp( strHeader.c_str(), L"X-Features" ) == 0 )
	{
		if ( _tcsistr( strValue.c_str(), L"g2/" ) != NULL ) m_nGnutella |= 2;
		if ( _tcsistr( strValue.c_str(), L"gnet2/" ) != NULL ) m_nGnutella |= 2;
		if ( _tcsistr( strValue.c_str(), L"gnutella2/" ) != NULL ) m_nGnutella |= 2;
		if ( m_nGnutella == 0 ) m_nGnutella = 1;
	}
	else if ( _wcsicmp( strHeader.c_str(), L"X-PAlt" ) == 0 ||
			  _wcsicmp( strHeader.c_str(), L"FP-1a" ) == 0 ||
			  _wcsicmp( strHeader.c_str(), L"FP-Auth-Challenge" ) == 0 )
	{
		m_nGnutella |= 1;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP process request

BOOL CUploadTransferHTTP::OnHeadersComplete()
{
	BOOL bBusy = FALSE;

	if ( Uploads.EnforcePerHostLimit( this, TRUE ) )
	{
		// Too many connections from same host
		SendResponse( IDR_HTML_BUSY, TRUE );
		wprintf( L"Refusing upload of \"%s\" to %s (%s), too many concurrent from host.\n", m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );
		return TRUE;
	}
	else if ( Security.IsClientBanned( m_sUserAgent ) )
	{
		SendResponse( IDR_HTML_BROWSER );
		Remove( FALSE, IDS_SECURITY_BANNED_USERAGENT );
		return FALSE;
	}
	else if ( m_bClientExtended )
	{
		// Check for non-shareaza clients spoofing a Shareaza user agent
		if ( m_bNotShareaza )
		{
			SendResponse( IDR_HTML_FILENOTFOUND );
			Remove( FALSE, IDS_SECURITY_BANNED_USERAGENT );
			return FALSE;
		}

		// Assume certain capabilities for various Shareaza versions
		m_nGnutella |= 3;
		if ( m_sUserAgent == L"Shareaza 1.4.0.0" ) m_bQueueMe = TRUE;
	}
	else if ( _tcsistr( m_sUserAgent.c_str(), L"limewire" ) != NULL || // LimeWire(FrostWire)
			  _tcsistr( m_sUserAgent.c_str(), L"phex" ) != NULL )
	{
		// Assume Gnutella1 ONLY capability for certain user-agents
		m_nGnutella = 1;
	}
	else if ( _tcsistr( m_sUserAgent.c_str(), L"trustyfiles" ) != NULL ||
			  _tcsistr( m_sUserAgent.c_str(), L"gnucdna" ) != NULL ||
			  _tcsistr( m_sUserAgent.c_str(), L"adagio" ) != NULL )
	{
		// Assume Gnutella2 capability for certain user-agents
		m_nGnutella |= 3;
	}

	CBuffer pResponse;
	std::wstring sHeader;
	if ( ResourceRequest( m_sRequest, pResponse, sHeader ) )
	{
		m_nBandwidth = 0;

		Write( _P("HTTP/1.1 200 OK\r\n") );
		SendDefaultHeaders();
		std::wstring strLength;
		strLength = std::format( L"Content-Length: {}\r\n",  pResponse.m_nLength  );
		Write( strLength );
		if ( ! sHeader.empty() )
			Write( sHeader );
		Write( _P("\r\n") );

		LogOutgoing();

		Write( &pResponse );

		StartSending( upsResponse );

		return TRUE;
	}
	else if ( m_sRequest == L"/" || m_sRequest == L"/gnutella/browse/v1" )
	{
		// Requests for "/" or the browse path are handled the same way

		if ( m_nAccept == 0 && m_sRequest == L"/" )
		{
			SendResponse( IDR_HTML_ABOUT );
			wprintf( L"Sending default HTML response to upload host %s (%s).\n", m_sAddress.c_str(), m_sUserAgent.c_str() );
		}
		else if ( ( m_nAccept == 0 && ! Settings.Community.ServeFiles ) ||
				  ( m_nAccept == 1 && ! Settings.Community.ServeFiles ) ||
				  ( m_nAccept == 2 && ! Settings.Community.ServeProfile && ! Settings.Community.ServeFiles ) ||
				  ( ! RequestHostBrowse() ) )
		{
			SendResponse( IDR_HTML_ABOUT );
			wprintf( L"Denied browse user request from %s.\n", m_sAddress.c_str() );
		}

		return TRUE;
	}
	else if ( ::StartsWith( m_sRequest, _PT("/remote") ) )
	{
		// A web client can start requesting remote pages on the same keep-alive
		// connection after previously requesting other system objects

		if ( Settings.Remote.Enable )
		{
			Prefix( _P("GET /remote/ HTTP/1.1\r\n\r\n") );
			new CRemote( this );
			Remove( FALSE );
			return FALSE;
		}
	}
	else if ( ::StartsWith( m_sRequest, _PT("/gnutella/metadata/v1?urn:") ) && Settings.Uploads.ShareMetadata )
	{
		const wchar_t* pszURN = m_sRequest.c_str() + 22;

		{
			CRazaSingleLock oLock( &Library.m_pSection );
			if ( oLock.Lock( 1000 ) )
			{
				if ( CLibraryFile* pShared = LibraryMaps.LookupFileByURN( pszURN, TRUE, TRUE ) )
				{
					if ( pShared->m_pMetadata != NULL )
					{
						m_sName	= pShared->m_sName;
						if ( CXMLElement* pMetadata	= pShared->m_pSchema->Instantiate( TRUE ) )
						{
							pMetadata->AddElement( pShared->m_pMetadata->Clone() );
							return RequestMetadata( pMetadata );
						}
					}
				}
			}
			else
				bBusy = TRUE;
		}

		if ( CDownload* pDownload = Downloads.FindByURN( pszURN ) )
		{
			if ( pDownload->HasMetadata() )
			{
				m_sName	= pDownload->m_sName;
				if ( CXMLElement* pMetadata	= pDownload->m_pXML->Clone() )
					return RequestMetadata( pMetadata );
			}
		}
	}
	else if ( Security.IsAgentBlocked( m_sUserAgent ) )
	{
		if ( m_sName.empty() ) m_sName = L"file";
		SendResponse( IDR_HTML_BROWSER );
		wprintf( L"Upload host %s is on the user-agent block list, denying request.\n", m_sAddress.c_str(), m_sName.c_str() );
		Security.Complain( &m_pHost.sin_addr );
		if ( m_sUserAgent.find(  L"Mozilla"  ) != std::wstring::npos ) return TRUE;
		Remove( FALSE );
		return FALSE;
	}
	else if ( IsNetworkDisabled() )
	{
		// Network isn't active- Check if we should send 404 or 403

		if ( ::StartsWith( m_sRequest, _PT("/uri-res/N2R?urn:") ) )
		{
			const wchar_t* pszURN = m_sRequest.c_str() + 13;

			CRazaSingleLock oLock( &Library.m_pSection );
			if ( oLock.Lock( 1000 ) )
			{
				if ( CLibraryFile* pFile = LibraryMaps.LookupFileByURN( pszURN, TRUE, TRUE ) )
					SendResponse( IDR_HTML_DISABLED );
				else
					// Network is disabled, but we don't have the file anyway.
					SendResponse( IDR_HTML_FILENOTFOUND );
			}
			else
				SendResponse( IDR_HTML_BUSY );
		}
		else
			SendResponse( IDR_HTML_DISABLED );

		wprintf( L"Refusing upload to %s (%s), network disabled.\n", m_sAddress.c_str(), m_sUserAgent.c_str() );
		if ( IsIPv6Host() )
			Security.Ban( &m_pHostIPv6.sin6_addr, ban30Mins, FALSE );
		else
			Security.Ban( &m_pHost.sin_addr, ban30Mins, FALSE ); // Anti-hammer protection if client doesn't understand 403
		Remove( FALSE );
		return FALSE;
	}
	else if ( ::StartsWith( m_sRequest, _PT("/gnutella/tigertree/v3?urn:") ) && Settings.Uploads.ShareTiger )
	{
		const wchar_t* pszURN = m_sRequest.c_str() + 23;

		{
			CRazaSingleLock oLock( &Library.m_pSection );
			if ( oLock.Lock( 1000 ) )
			{
				if ( CLibraryFile* pShared = LibraryMaps.LookupFileByURN( pszURN, TRUE, TRUE ) )
				{
					const CTigerTree* pTigerTree = pShared->GetTigerTree();
					m_sName = pShared->m_sName;
					return RequestTigerTreeRaw( pTigerTree, TRUE );
				}
			}
			else
				bBusy = TRUE;
		}

		if ( const CDownload* pDownload = Downloads.FindByURN( pszURN ) )
		{
			const CTigerTree* pTigerTree = pDownload->GetTigerTree();
			m_sName = pDownload->m_sName;
			return RequestTigerTreeRaw( pTigerTree, FALSE );
		}
	}
	else if ( ::StartsWith( m_sRequest, _PT("/gnutella/thex/v1?urn:") ) && ( Settings.Uploads.ShareTiger || Settings.Uploads.ShareHashset ) )
	{
		const wchar_t* pszURN	= m_sRequest.c_str() + 18;
		uint32_t nDepth	= 0;

		if ( const wchar_t* pszDepth = _tcsistr( m_sRequest.c_str(), L"depth=" ) )
		{
			_stscanf( pszDepth + 6, L"%lu", &nDepth );
		}

		const bool bTigerTree = Settings.Uploads.ShareTiger;
		const bool bHashset = ( _tcsistr( m_sRequest.c_str(), L"ed2k=1" ) != NULL ) && Settings.Uploads.ShareHashset;

		{
			CRazaSingleLock oLock( &Library.m_pSection );
			if ( oLock.Lock( 1000 ) )
			{
				if ( CLibraryFile* pShared = LibraryMaps.LookupFileByURN( pszURN, TRUE, TRUE ) )
				{
					const CTigerTree* pTigerTree = bTigerTree ? pShared->GetTigerTree() : NULL;
					const CED2K* pHashset = bHashset ? pShared->GetED2K() : NULL;
					m_sName = pShared->m_sName;
					m_nSize = pShared->GetSize();
					return RequestTigerTreeDIME( pTigerTree, nDepth, pHashset, TRUE );
				}
			}
			else
				bBusy = TRUE;
		}

		if ( const CDownload* pDownload = Downloads.FindByURN( pszURN ) )
		{
			const CTigerTree* pTigerTree = bTigerTree ? pDownload->GetTigerTree() : NULL;
			const CED2K* pHashset = bHashset ? pDownload->GetHashset() : NULL;
			m_sName = pDownload->m_sName;
			m_nSize = pDownload->m_nSize;
			return RequestTigerTreeDIME( pTigerTree, nDepth, pHashset, FALSE );
		}
	}
	else if ( ::StartsWith( m_sRequest, _PT("/uri-res/N2R?urn:") ) )
	{
		const wchar_t* pszURN = m_sRequest.c_str() + 13;

		{
			CRazaSingleLock oLock( &Library.m_pSection );
			if ( oLock.Lock( 1000 ) )
			{
				if ( CLibraryFile* pShared = LibraryMaps.LookupFileByURN( pszURN, TRUE, TRUE ) )
					return RequestSharedFile( pShared, oLock );
			}
			else
				bBusy = TRUE;
		}

		CDownload* pDownload = Downloads.FindByURN( pszURN );
		if ( pDownload != NULL && pDownload->IsShared() && pDownload->IsStarted() )
			return RequestPartialFile( pDownload );
	}
	else if ( ::StartsWith( m_sRequest, _PT("/get/") ) )
	{
		uint32_t nIndex = 0;
		std::wstring strFile	= m_sRequest.substr( (std::min)( size_t(  5  ), m_sRequest.size() ) );
		int32_t nChar = strFile.find(  '/'  );
		bool bByIndex = ( _stscanf( strFile.c_str(), L"%lu/", &nIndex ) == 1 &&
			nChar > 0 && nChar < strFile.length() - 1 );
		strFile = strFile.substr( (std::min)( size_t(  nChar + 1  ), strFile.size() ) );

		CRazaSingleLock oLock( &Library.m_pSection );
		if ( oLock.Lock( 1000 ) )
		{
			CLibraryFile* pFile = NULL;
			if ( bByIndex )
			{
				pFile = Library.LookupFile( nIndex, TRUE, TRUE );
				if ( pFile && _wcsicmp( pFile->m_sName.c_str(), strFile.c_str() ) )
					pFile = NULL;
			}
			if ( ! pFile )
				pFile = LibraryMaps.LookupFileByName( strFile.c_str(), m_nSize, TRUE, TRUE );
			if ( pFile )
				return RequestSharedFile( pFile, oLock );
		}
		else
			bBusy = TRUE;
	}
	else
	{
		std::wstring strFile = m_sRequest.substr( (std::min)( size_t(  1  ), m_sRequest.size() ) );

		CRazaSingleLock oLock( &Library.m_pSection );
		if ( oLock.Lock( 1000 ) )
		{
			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByName( strFile.c_str(), m_nSize, TRUE, TRUE ) )
				return RequestSharedFile( pFile, oLock );
		}
		else
			bBusy = TRUE;
	}

	if ( m_sName.empty() )
	{
		if ( m_oSHA1 )
			m_sName = m_oSHA1.toUrn();
		else
			m_sName = m_sRequest;
	}

	if ( bBusy )
	{
		SendResponse( IDR_HTML_BUSY );
		wprintf( L"Refusing upload of \"%s\" to %s, Library is busy.\n", m_sName.c_str(), m_sAddress.c_str() );
	}
	else
	{
		SendResponse( IDR_HTML_FILENOTFOUND );
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
	}

	return TRUE;
}

BOOL CUploadTransferHTTP::IsNetworkDisabled()
{
	if ( !Network.IsConnected() ) return TRUE;
	if ( Settings.Connection.RequireForTransfers == FALSE ) return FALSE;
	if ( ( m_nGnutella & 2 ) && Settings.Gnutella2.EnableToday ) return FALSE;
	if ( ( m_nGnutella & 1 ) && Settings.Gnutella1.EnableToday ) return FALSE;
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request a shared file

BOOL CUploadTransferHTTP::RequestSharedFile(CLibraryFile* pFile, CRazaSingleLock& oLibraryLock)
{
	assert( pFile != NULL );

	if ( ! RequestComplete( pFile ) )
	{
		oLibraryLock.Unlock();
		SendResponse( IDR_HTML_HASHMISMATCH );
		wprintf( L"Upload host %s requested \"%s\" with different SHA1.\n", m_sAddress.c_str(), m_sName.c_str() );
		return TRUE;
	}

	if ( IsNetworkDisabled() )
	{
		oLibraryLock.Unlock();
		SendResponse( IDR_HTML_DISABLED );
		wprintf( L"Refusing upload to %s (%s), network disabled.\n", m_sAddress.c_str(), m_sName.c_str() );
		return TRUE;
	}

	if ( ! UploadQueues.CanUpload( PROTOCOL_HTTP, pFile ) )
	{
		// File is not uploadable. (No queue, is a ghost, etc)
		if ( m_sName.empty() ) m_sName = m_oSHA1.toUrn();

		oLibraryLock.Unlock();
		SendResponse( IDR_HTML_FILENOTFOUND );
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
		return TRUE;
	}

	m_bTigerTree	= bool( m_oTiger );
	m_bHashset		= bool( m_oED2K );
	m_bMetadata		= ( pFile->m_pMetadata != NULL && ( pFile->m_bMetadataAuto == FALSE || pFile->m_nVirtualSize > 0 ) );

	if ( ! HasHash() )
		m_sLocations.clear();

	if ( m_nOffset == SIZE_UNKNOWN )
		m_nOffset = 0;
	if ( m_nLength == SIZE_UNKNOWN )
		m_nLength = m_nSize - m_nOffset;

	if ( m_nOffset >= m_nSize || m_nOffset + m_nLength > m_nSize )
	{
		oLibraryLock.Unlock();
		SendResponse( IDR_HTML_BADRANGE );
		wprintf( L"Upload host %s requested an unsatisfiable range of file \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
		return TRUE;
	}

	if ( m_sLocations.length() )
	{
		pFile->AddAlternateSources( m_sLocations.c_str() );
		m_sLocations.clear();
	}

	if ( Settings.Library.SourceMesh && m_nGnutella > 1 )
	{
		m_sLocations = pFile->GetAlternateSources( &m_pSourcesSent, 15,
			PROTOCOL_HTTP );
	}

	oLibraryLock.Unlock();

	return QueueRequest();
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request a partial file

BOOL CUploadTransferHTTP::RequestPartialFile(CDownload* pDownload)
{
	assert( pDownload != NULL );
	assert( pDownload->IsStarted() );

	if ( ! RequestPartial( pDownload ) )
	{
		SendResponse( IDR_HTML_HASHMISMATCH );
		wprintf( L"Upload host %s requested \"%s\" with different SHA1.\n", m_sAddress.c_str(), m_sName.c_str() );
		return TRUE;
	}

	assert( m_nFileBase == 0 );

	m_bTigerTree	= ( m_oTiger && pDownload->GetTigerTree() != NULL );
	m_bHashset		= ( m_oED2K && pDownload->GetHashset() != NULL );
	m_bMetadata		= pDownload->HasMetadata();

	if ( m_sLocations.length() )
	{
		pDownload->AddSourceURLs( m_sLocations.c_str() );
		m_sLocations.clear();
	}

	if ( Settings.Library.SourceMesh )
	{
		m_sLocations = pDownload->GetSourceURLs( &m_pSourcesSent, 15,
			( m_nGnutella < 2 ) ? PROTOCOL_G1 : PROTOCOL_HTTP, NULL );
	}

	pDownload->GetAvailableRanges( m_sRanges );

	if ( ! m_bRange || ( m_nOffset == 0 && m_nLength == SIZE_UNKNOWN ) )
		pDownload->GetRandomRange( m_nOffset, m_nLength );

	if ( m_nOffset == SIZE_UNKNOWN )
		m_nOffset = 0;
	if ( m_nLength == SIZE_UNKNOWN )
		m_nLength = m_nSize - m_nOffset;

	if ( pDownload->ClipUploadRange( m_nOffset, m_nLength ) )
		return QueueRequest();

	if ( pDownload->IsMoving() )
	{
		if ( GetTickCount() - pDownload->m_tCompleted < 60 * 60 * 1000 ) // 1 hour
		{
			Write( _P("HTTP/1.1 503 Range Temporarily Unavailable\r\n") );
			Write( _P("Retry-After: 60\r\n") ); // 1 min
		}
		else
		{
			SendResponse( IDR_HTML_FILENOTFOUND );
			wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
			return TRUE;
		}
	}
	else if ( pDownload->HasActiveTransfers() )
	{
		Write( _P("HTTP/1.1 503 Range Temporarily Unavailable\r\n") );
	}
	else
	{
		Write( _P("HTTP/1.1 416 Requested Range Unavailable\r\n") );
	}

	SendDefaultHeaders();
	SendFileHeaders();

	Write( _P("Content-Length: 0\r\n") );
	Write( _P("\r\n") );

	LogOutgoing();

	StartSending( upsResponse );

	wprintf( L"Upload host %s requested an unsatisfiable range of file \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP queue the request if necessary

BOOL CUploadTransferHTTP::QueueRequest()
{
	if ( m_bHead ) return OpenFileSendHeaders();

	AllocateBaseFile();

	UINT nError		= 0;
	int32_t nPosition	= 0;

	if ( m_bStopTransfer )
	{

		m_tRotateTime = 0;
		m_bStopTransfer	= FALSE;

		CUploadQueue* pQueue = m_pQueue;
		if ( pQueue ) pQueue->Dequeue( this );
	}


	if ( Uploads.CanUploadFileTo( &m_pHost.sin_addr, this ) )	//if ( Uploads.AllowMoreTo( &m_pHost.sin_addr ) )
	{
		if ( ( nPosition = UploadQueues.GetPosition( this, TRUE ) ) >= 0 )
		{
			assert( m_pQueue != NULL );

			// If the queue can't accept this file
			if ( ! m_pQueue->CanAccept( m_nProtocol, m_sName.c_str(), m_nSize,
				( m_bFilePartial ? CUploadQueue::ulqPartial: CUploadQueue::ulqLibrary ), m_sFileTags.c_str() ) )
			{	// This is probably a partial that has completed
				wprintf( L"File queue error- Partial may have recently completed\n" );

				// Might as well allow the upload... so don't do anything.
				//assert( FALSE );
			}

			if ( nPosition == 0 )
			{
				// Queued, and ready to send
				return OpenFileSendHeaders();
			}
			else
			{
				// Queued, but must wait
			}
		}
		else if ( UploadQueues.Enqueue( this ) )
		{
			assert( m_pQueue != NULL );
			assert( m_pQueue->CanAccept( m_nProtocol, m_sName.c_str(), m_nSize,
				( m_bFilePartial ? CUploadQueue::ulqPartial : CUploadQueue::ulqLibrary ), m_sFileTags.c_str() ) );

			nPosition = UploadQueues.GetPosition( this, TRUE );
			if ( nPosition == 0 )
			{
				// Queued, and ready to send
				return OpenFileSendHeaders();
			}
			else if ( nPosition > 0 && m_bQueueMe )
			{
				// Queued, but must wait
			}
			else
			{
				// Client can't queue, so dequeue and return busy
				UploadQueues.Dequeue( this );
				assert( m_pQueue == NULL );
			}
		}
		else
		{
			// Unable to queue anywhere
		}
	}
	else
	{
		// Too many from this host

		UploadQueues.Dequeue( this );
		assert( m_pQueue == NULL );

		nError = IDS_UPLOAD_BUSY_HOST;
	}

	if ( m_pQueue != NULL )
	{
		std::wstring strHeader, strName;

		Write( _P("HTTP/1.1 503 Busy Queued\r\n") );

		SendDefaultHeaders();
		SendFileHeaders();

		m_nReaskMultiplier=( nPosition <= 9 ) ? ( (nPosition+1) / 2 ) : 5;
		uint32_t nTimeScale = 1000 / m_nReaskMultiplier;

		CRazaSingleLock pLock( &UploadQueues.m_pSection, TRUE );

		if ( UploadQueues.Check( m_pQueue ) )
		{
			strName = m_pQueue->m_sName;
			/* Replace */ for ( size_t rpos = 0; ( rpos = strName.find(  L"\"", rpos ) ) != std::wstring::npos; ) { strName.replace( rpos, wcslen(  L"\"" ),  L"'"  ); rpos += wcslen(  L"'"  ); };

			strHeader = std::format( L"X-Queue: position={},length={},limit={},pollMin={},pollMax={},id=\"{}\"\r\n", 
				nPosition, 
				m_pQueue->GetQueuedCount(), 
				m_pQueue->GetTransferCount( TRUE ), 
				Settings.Uploads.QueuePollMin / nTimeScale, 
				Settings.Uploads.QueuePollMax / nTimeScale, 
				strName.c_str()  );

			wprintf( L"Too busy to upload \"%s\" to %s, queued at #%i of %i (\"%s\").\n", m_sName.c_str(), m_sAddress.c_str(), nPosition, m_pQueue->GetQueuedCount(), strName.c_str() );

		}

		pLock.Unlock();

		Write( strHeader );
		Write( _P("Content-Length: 0\r\n\r\n") );

		LogOutgoing();

		StartSending( upsPreQueue );
	}
	else
	{
		// wprintf( ( nError ? nError : ( m_bQueueMe ?
		// 		IDS_UPLOAD_BUSY_QUEUE : IDS_UPLOAD_BUSY_OLD ) ), m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );  // 日志 API 已随 MFC 日志系统移除
		SendResponse( IDR_HTML_BUSY, TRUE );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP default response headers

void CUploadTransferHTTP::SendDefaultHeaders()
{
	std::wstring strLine = Settings.SmartAgent();

	if ( strLine.length() )
	{
		strLine = L"Server: " + strLine + L"\r\n";
		Write( strLine );
	}

	if ( ! m_bInitiated )
	{
		if ( IsIPv6Host() )
		{
			strLine = std::format( L"Remote-IP: {}\r\n",  HostToString( &m_pHostIPv6 ).c_str()  );
			Write( strLine );
		}
		else
		{
			// Tell the remote computer what IP address it has from here with a header like "Remote-IP: 81.103.192.245"
			strLine = std::format( L"Remote-IP: {}:{}\r\n",  WideFromAscii( inet_ntoa( m_pHost.sin_addr  ) ).c_str(),  htons( m_pHost.sin_port )  );
			Write( strLine );
		}
	}

	if ( IsNetworkDisabled() )
	{
		// Ask to retry after some delay in seconds
		Write( _P("Retry-After: 3600\r\n") ); // 1 hour
	}

	if ( m_bKeepAlive )
	{
		Write( _P("Connection: Keep-Alive\r\n") );
	}
	else
	{
		Write( _P("Connection: close\r\n") );
	}

	Write( _P("Accept-Ranges: bytes\r\n") );

	if ( m_nRequests <= 1 )
	{
		if ( m_bInitiated ) SendMyAddress();
		strLine = std::format( L"X-PerHost: {}\r\n",  Settings.Uploads.MaxPerHost  );
		Write( strLine );

		strLine = MyProfile.GetNick().substr( 0,  255  );

		if ( strLine.length() > 0 )
		{
			strLine = L"X-Nick: " + URLEncode( strLine.c_str() ) + L"\r\n";
			Write( strLine );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP file response headers

void CUploadTransferHTTP::SendFileHeaders()
{
	if ( ! m_sName.empty() )
	{
		Write( _P("Content-Disposition: attachment; filename=\"") );
		Write( URLEncode( PathFindFileName( m_sName.c_str() ) ) );
		Write( _P("\"\r\n") );
	}

	if ( m_oSHA1 || m_oTiger )
	{
		Write( _P("X-Content-URN: ") );
		Write( GetBitprint() );
		Write( _P("\r\n") );
	}

	if ( m_oED2K )
	{
		Write( _P("X-Content-URN: ") );
		Write( m_oED2K.toUrn() );
		Write( _P("\r\n") );
	}

	if ( m_oBTH )
	{
		Write( _P("X-Content-URN: ") );
		Write( m_oBTH.toUrn() );
		Write( _P("\r\n") );
	}

	if ( m_oMD5 )
	{
		Write( _P("X-Content-URN: ") );
		Write( m_oMD5.toUrn() );
		Write( _P("\r\n") );
	}

	if ( m_bTigerTree && Settings.Uploads.ShareTiger )
	{
		std::wstring strTigerURL;
		strTigerURL = std::format( L"X-Thex-URI: /gnutella/thex/v1?{}&depth={}&ed2k={};{}\r\n", 
			m_oTiger.toUrn().c_str(),  Settings.Library.TigerHeight,  ( ( m_bHashset && Settings.Uploads.ShareHashset ) ? 1 : 0 ),  m_oTiger.toString().c_str()  );
		Write( strTigerURL );
	}
	else if ( m_bHashset && Settings.Uploads.ShareHashset )
	{
		std::wstring strTigerURL;
		strTigerURL = std::format( L"X-Thex-URI: /gnutella/thex/v1?{}&ed2k=1;{}\r\n", 
			m_oED2K.toUrn().c_str(),  m_oED2K.toString().c_str()  );
		Write( strTigerURL );
	}

	if ( m_bMetadata )
	{
		Write( _P("X-Metadata-Path: /gnutella/metadata/v1?") );
		Write( m_oTiger ? m_oTiger.toUrn() : m_oED2K.toUrn() );
		Write( _P("\r\n") );
	}

	if ( m_sRanges.length() )
	{
		Write( _P("X-Available-Ranges: ") );
		Write( m_sRanges );
		Write( _P("\r\n") );
	}

	if ( m_sLocations.length() )
	{
		if ( m_sLocations.find(  L"://"  ) == std::wstring::npos )
			Write( _P("X-Alt: ") );
		else
			Write( _P("Alt-Location: ") );
		Write( m_sLocations );
		Write( _P("\r\n") );
	}

	if ( m_nGnutella < 2 )
	{
		const wchar_t* pszURN = m_sRequest.c_str() + 13;

		// Send X-NAlt for partial transfers only
		if ( CDownload* pDownload = Downloads.FindByURN( pszURN ) )
		{
			Write( _P("X-NAlt: ") );
			Write( pDownload->GetTopFailedSources( 15, PROTOCOL_G1 ) );
			Write( _P("\r\n") );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP open file and send headers

BOOL CUploadTransferHTTP::OpenFileSendHeaders()
{
	if ( ! OpenFile() )
	{
		SendResponse( IDR_HTML_FILENOTFOUND );

		return TRUE;
	}

	CRazaSingleLock pLock( &UploadQueues.m_pSection, TRUE );

	if ( m_pQueue != NULL && UploadQueues.Check( m_pQueue ) && m_pQueue->m_bRotate )
	{
		uint32_t nLimit = m_pQueue->m_nRotateChunk;
		if ( nLimit == 0 ) nLimit = Settings.Uploads.RotateChunkLimit;

		if ( nLimit > 0 && m_nLength > nLimit )
		{
			if ( m_bBackwards )
				m_nOffset += m_nLength - nLimit;

			m_nLength = nLimit;
		}
	}

	pLock.Unlock();

	if ( m_nLength != m_nSize )
		Write( _P("HTTP/1.1 206 OK\r\n") );
	else
		Write( _P("HTTP/1.1 200 OK\r\n") );

	SendDefaultHeaders();
	SendFileHeaders();

	Write( L"Content-Type: application/x-binary\r\n" );

	std::wstring strResponse;
	strResponse = std::format( L"Content-Length: {}\r\n",  m_nLength  );
	Write( strResponse );

	if ( m_nLength != m_nSize )
	{
		strResponse = std::format( L"Content-Range: bytes={}-{}/{}\r\n",  m_nOffset,  m_nOffset + m_nLength - 1,  m_nSize  );
		Write( strResponse );
	}

	if ( ! m_bHead && m_bBackwards )
	{
		Write( _P("Content-Encoding: backwards\r\n") );
	}

	Write( _P("\r\n") );

	LogOutgoing();

	if ( m_bHead )
	{
		wprintf( L"Sending upload headers from \"%s\" to host %s (%s).\n", m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );

		StartSending( upsResponse );
	}
	else
	{
		if ( m_pBaseFile->m_nRequests++ == 0 )
		{
			wprintf( L"Uploading file \"%s\" to host %s...\n", m_sName.c_str(), m_sAddress.c_str() );

			PostMainWndMessage( WM_NOWUPLOADING, 0, (LPARAM)new std::wstring( m_pBaseFile->m_sPath ) );
		}

		// wprintf( m_sRanges.length() ? IDS_UPLOAD_PARTIAL_CONTENT : IDS_UPLOAD_CONTENT, m_nOffset, m_nOffset + m_nLength - 1, m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );  // 日志 API 已随 MFC 日志系统移除

		StartSending( upsUploading );
	}

	OnWrite();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP write handler

BOOL CUploadTransferHTTP::OnWrite()
{
	if ( m_nState == upsUploading && IsFileOpen() && GetOutputLength() == 0 )
	{
		if ( m_nPosition >= m_nLength )
		{
			OnCompleted();
			CUploadTransfer::OnWrite();
			return TRUE;
		}

		QWORD nPacket = min( m_nLength - m_nPosition, 1024000ull ); // 1000 KB
		auto_array< uint8_t > pBuffer( new uint8_t[ (size_t)nPacket ] );

		if ( m_bBackwards )
		{
			QWORD nRead = 0;
			if ( ! ReadFile( m_nFileBase + m_nOffset + m_nLength -
				m_nPosition - nPacket, pBuffer.get(), nPacket, &nRead ) ||
				nRead != nPacket )
				return TRUE;
			WriteReversed( pBuffer.get(), (uint32_t)nPacket );
		}
		else
		{
			if ( ! ReadFile( m_nFileBase + m_nOffset + m_nPosition,
				pBuffer.get(), nPacket, &nPacket ) ||
				nPacket == 0 )
				return TRUE;
			Write( pBuffer.get(), (uint32_t)nPacket );
		}

		m_nPosition += nPacket;
		m_nUploaded += nPacket;

		Statistics.Current.Uploads.Volume += ( nPacket / 1024 );
	}

	CUploadTransfer::OnWrite();

	if ( m_nState >= upsResponse && GetOutputLength() == 0 )
	{
		m_nState	= ( m_nState == upsPreQueue ) ? upsQueued : upsRequest;
		m_tRequest	= GetTickCount();
	}

	return TRUE;
}

void CUploadTransferHTTP::OnCompleted()
{
	Uploads.SetStable( GetAverageSpeed() );

	m_nState	= upsRequest;
	m_tRequest	= GetTickCount();

	m_pBaseFile->AddFragment( m_nOffset, m_nLength );
	// m_pBaseFile = NULL;

	wprintf( L"Finished uploading part of \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP run handler

BOOL CUploadTransferHTTP::OnRun()
{
	CUploadTransfer::OnRun();

	uint32_t tNow = GetTickCount();

	switch ( m_nState )
	{
	case upsRequest:
		if ( ! m_bKeepAlive && GetOutputLength() == 0 )
		{
			Close( IDS_UPLOAD_DROPPED );
			return FALSE;
		}

	case upsHeaders:
		if ( tNow - m_tRequest > Settings.Connection.TimeoutHandshake )
		{
			Close( IDS_UPLOAD_REQUEST_TIMEOUT );
			return FALSE;
		}
		break;

	case upsQueued:
		if ( tNow - m_tRequest > ( Settings.Uploads.QueuePollMax * m_nReaskMultiplier ) )
		{
			Close( IDS_UPLOAD_REQUEST_TIMEOUT );
			return FALSE;
		}
		break;

	case upsUploading:
	case upsResponse:
	case upsBrowse:
	case upsTigerTree:
	case upsMetadata:
	case upsPreQueue:
		if ( tNow - m_mOutput.tLast > Settings.Connection.TimeoutTraffic )
		{
			Close( IDS_UPLOAD_TRAFFIC_TIMEOUT );
			return FALSE;
		}
		break;

	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP dropped handler

void CUploadTransferHTTP::OnDropped()
{
	if ( m_nState == upsUploading && m_pBaseFile != NULL )
	{
		if ( m_bBackwards )
		{
			m_pBaseFile->AddFragment( m_nOffset + m_nLength - m_nPosition, m_nPosition );
		}
		else
		{
			m_pBaseFile->AddFragment( m_nOffset, m_nPosition );
		}

		m_pBaseFile = NULL;
	}

	Close( IDS_UPLOAD_DROPPED );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request metadata

BOOL CUploadTransferHTTP::RequestMetadata(CXMLElement* pMetadata)
{
	assert( pMetadata != NULL );
	std::string strXML = UTF8Encode( pMetadata->ToString( TRUE, TRUE ) );
	delete pMetadata;

	Write( _P("HTTP/1.1 200 OK\r\n") );
	SendDefaultHeaders();
	Write( _P("Content-Type: text/xml\r\n") );

	std::wstring strHeader;
	strHeader = std::format( L"Content-Length: {}\r\n",  strXML.length()  );
	Write( strHeader );
	Write( _P("\r\n") );

	LogOutgoing();

	if ( ! m_bHead ) Write( strXML.c_str(), strXML.length() );

	StartSending( upsMetadata );

	wprintf( L"Uploading metadata for \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request a tiger tree hash, raw format

BOOL CUploadTransferHTTP::RequestTigerTreeRaw(const CTigerTree* pTigerTree, BOOL bDelete)
{
	uint8_t* pSerialTree = NULL;
	uint32_t nSerialTree = 0;

	if ( ! pTigerTree || ! pTigerTree->ToBytes( &pSerialTree, &nSerialTree ) )
	{
		ClearHashes();
		m_sLocations.clear();

		SendResponse( IDR_HTML_FILENOTFOUND, TRUE );
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );

		return TRUE;
	}

	if ( bDelete )
		delete pTigerTree;

	if ( m_bRange )
	{
		if ( m_nOffset >= nSerialTree ) m_nLength = SIZE_UNKNOWN;
		else m_nLength = min( m_nLength, nSerialTree - m_nOffset );
	}
	else
	{
		m_nOffset = 0;
		m_nLength = nSerialTree;
	}

	if ( m_nLength <= nSerialTree )
	{
		std::wstring strHeader;

		if ( m_nLength != nSerialTree )
			Write( _P("HTTP/1.1 206 OK\r\n") );
		else
			Write( _P("HTTP/1.1 200 OK\r\n") );

		SendDefaultHeaders();

		Write( _P("Content-Type: application/tigertree-breadthfirst\r\n") );
		strHeader = std::format( L"Content-Length: {}\r\n",  m_nLength  );
		Write( strHeader );

		if ( m_nLength != nSerialTree )
		{
			strHeader = std::format( L"Content-Range: {}-{}\r\n",  m_nOffset,  m_nOffset + m_nLength - 1  );
			Write( strHeader );
		}

		Write( _P("\r\n") );

		LogOutgoing();

		if ( ! m_bHead ) Write( pSerialTree + m_nOffset, (uint32_t)m_nLength );

		StartSending( upsTigerTree );

		wprintf( L"Uploading tiger-tree data for \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );
	}
	else
	{
		m_sRanges = std::format( L"0-{}",  (QWORD)nSerialTree - 1  );
		ClearHashes();
		m_sLocations.clear();

		SendResponse( IDR_HTML_BADRANGE, TRUE );
		wprintf( L"Upload host %s requested an unsatisfiable range of file \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
	}

	GlobalFree( pSerialTree );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request a tiger tree hash, DIME format

BOOL CUploadTransferHTTP::RequestTigerTreeDIME(const CTigerTree* pTigerTree, int32_t nDepth, const CED2K* pHashset, BOOL bDelete)
{
	uint32_t nSerialTree = 0;
	uint8_t* pSerialTree = NULL;
	BOOL  bSendDIME   = FALSE;
	CBuffer pDIME;

	if ( pTigerTree && pTigerTree->ToBytes( &pSerialTree, &nSerialTree, nDepth ) )
	{
		std::wstring strUUID, strXML;
		Hashes::Guid oGUID;
		Network.CreateID( oGUID );
		GUID pUUID;
		std::memcpy( &pUUID, &oGUID[ 0 ], sizeof( pUUID ) );
		strUUID = std::format( L"uuid:{:08x}-{:04x}-{:04x}-{:02x}{:02x}-{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}", 
			pUUID.Data1,  pUUID.Data2,  pUUID.Data3, 
			pUUID.Data4[0],  pUUID.Data4[1],  pUUID.Data4[2],  pUUID.Data4[3], 
			pUUID.Data4[4],  pUUID.Data4[5],  pUUID.Data4[6],  pUUID.Data4[7]  );

		if ( nDepth < 1 || nDepth > (int32_t)pTigerTree->GetHeight() )
			nDepth = pTigerTree->GetHeight();

		strXML = std::format( L"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<!DOCTYPE hashtree SYSTEM \"http://open-content.net/spec/thex/thex.dtd\">\r\n<hashtree>\r\n\t<file size=\"{}\" segmentsize=\"1024\"/>\r\n\t<digest algorithm=\"http://open-content.net/spec/digest/tiger\" outputsize=\"24\"/>\r\n\t<serializedtree depth=\"{}\" type=\"http://open-content.net/spec/thex/breadthfirst\" uri=\"{}\"/>\r\n</hashtree>", 
						m_nSize,  nDepth,  strUUID.c_str()  );

		std::string strXMLUTF8 = UTF8Encode( strXML );

		int32_t nUUID = WideCharToMultiByte( CP_ACP, 0, strUUID.c_str(), -1, NULL, 0, NULL, NULL );
		char* pszUUID = new CHAR[ nUUID ];
		WideCharToMultiByte( CP_ACP, 0, strUUID.c_str(), -1, pszUUID, nUUID, NULL, NULL );

		pDIME.WriteDIME( 1, "", 0, "text/xml", 8, strXMLUTF8.c_str(), strXMLUTF8.length() );
		pDIME.WriteDIME( pHashset ? 0 : 2, pszUUID, nUUID - 1,
			"http://open-content.net/spec/thex/breadthfirst", ( sizeof( "http://open-content.net/spec/thex/breadthfirst" ) - 1 ), pSerialTree, nSerialTree );
		GlobalFree( pSerialTree );

		delete [] pszUUID;

		bSendDIME = TRUE;
	}

	if ( bDelete )
		delete pTigerTree;

	if ( pHashset && pHashset->ToBytes( &pSerialTree, &nSerialTree ) )
	{
		pDIME.WriteDIME( 2, "", 0,
			"http://edonkey2000.com/spec/md4-hashset", ( sizeof( "http://edonkey2000.com/spec/md4-hashset" ) - 1 ), pSerialTree, nSerialTree );
		GlobalFree( pSerialTree );

		bSendDIME = TRUE;
	}

	if ( bDelete )
		delete pHashset;

	if ( ! bSendDIME )
	{
		ClearHashes();
		m_sLocations.clear();

		SendResponse( IDR_HTML_FILENOTFOUND, TRUE );
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );

		return TRUE;
	}

	if ( m_bRange )
	{
		if ( m_nOffset >= (QWORD)pDIME.m_nLength ) m_nLength = SIZE_UNKNOWN;
		else m_nLength = min( m_nLength, pDIME.m_nLength - m_nOffset );
	}
	else
	{
		m_nOffset = 0;
		m_nLength = (QWORD)pDIME.m_nLength;
	}

	if ( m_nLength <= pDIME.m_nLength )
	{
		std::wstring strHeader;

		if ( m_nLength != pDIME.m_nLength )
			Write( _P("HTTP/1.1 206 OK\r\n") );
		else
			Write( _P("HTTP/1.1 200 OK\r\n") );

		SendDefaultHeaders();

		Write( _P("Content-Type: application/dime\r\n") );
		strHeader = std::format( L"Content-Length: {}\r\n",  m_nLength  );
		Write( strHeader );

		if ( m_nLength != pDIME.m_nLength )
		{
			strHeader = std::format( L"Content-Range: {}-{}\r\n",  m_nOffset,  m_nOffset + m_nLength - 1  );
			Write( strHeader );
		}

		Write( _P("\r\n") );

		LogOutgoing();

		if ( ! m_bHead )
		{
			Write( pDIME.m_pBuffer + m_nOffset, (uint32_t)m_nLength );
		}

		StartSending( upsTigerTree );

		wprintf( L"Uploading tiger-tree data for \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );
	}
	else
	{
		m_sRanges = std::format( L"0-{}",  (QWORD)pDIME.m_nLength - 1  );
		ClearHashes();
		m_sLocations.clear();

		SendResponse( IDR_HTML_BADRANGE, TRUE );
		wprintf( L"Upload host %s requested an unsatisfiable range of file \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP request host browse

BOOL CUploadTransferHTTP::RequestHostBrowse()
{
	CBuffer pBuffer;

	if ( m_nAccept == 0 )
	{
		// Create library file list
		std::unique_ptr< CXMLElement > pXML( LibraryFolders.CreateXML( L"/", TRUE, xmlDefault ) );
		if ( ! pXML )
			// Out of memory
			return FALSE;

		pBuffer.Print( pXML->ToString( TRUE, TRUE, TRUE, TRI_TRUE ), CP_UTF8 );
	}
	else if ( m_nAccept == 1 )
	{
		if ( Settings.Community.ServeFiles )
		{
			CLocalSearch pSearch( &pBuffer, PROTOCOL_G1 );
			pSearch.Execute( 0 );
		}
	}
	else if ( m_nAccept == 2 )
	{
		if ( Settings.Community.ServeProfile && MyProfile.IsValid() )
		{
			CG2Packet* pProfile = CG2Packet::New( G2_PACKET_PROFILE_DELIVERY, TRUE );
			std::wstring strXML = MyProfile.GetXML()->ToString( TRUE );
			pProfile->WritePacket( G2_PACKET_XML, pProfile->GetStringLen( strXML.c_str() ) );
			pProfile->WriteString( strXML.c_str(), FALSE );
			pProfile->ToBuffer( &pBuffer );
			pProfile->Release();
		}

		if ( Settings.Community.ServeFiles )
		{
			CLocalSearch pSearch( &pBuffer, PROTOCOL_G2 );
			pSearch.Execute( 0 );
		}

		if ( Settings.Community.ServeProfile && MyProfile.IsValid() )
		{
			if ( CG2Packet* pAvatar = MyProfile.CreateAvatar() )
			{
				pAvatar->ToBuffer( &pBuffer );
				pAvatar->Release();
			}
		}
	}

	Write( _P("HTTP/1.1 200 OK\r\n") );
	SendDefaultHeaders();

	if ( m_nAccept == 0 )
	{
		Write( _P("Content-Type: text/xml\r\n") );
	}
	else if ( m_nAccept == 1 )
	{
		Write( _P("Content-Type: application/x-gnutella-packets\r\n") );
	}
	else if ( m_nAccept == 2 )
	{
		Write( _P("Content-Type: application/x-gnutella2\r\n") );
	}

	m_bDeflate = m_bDeflate && RazaCompression::Deflate( pBuffer, TRUE );

	if ( m_bDeflate ) Write( _P("Content-Encoding: deflate\r\n") );

	std::wstring strLength;
	strLength = std::format( L"Content-Length: {}\r\n\r\n",  pBuffer.m_nLength  );
	Write( strLength );

	LogOutgoing();

	CTransfer::OnWrite();

	if ( ! m_bHead ) Write( &pBuffer );

	StartSending( upsBrowse );

	wprintf( L"Upload host %s (%s) sent a browse user request, responding...\n", m_sAddress.c_str(), m_sUserAgent.c_str() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransferHTTP formatted response

void CUploadTransferHTTP::SendResponse(UINT nResourceID, BOOL bFileHeaders)
{
	m_nBandwidth = 0;

	std::wstring strResponse;
	std::wstring strBody = LoadRichHTML( nResourceID, strResponse, this );

	if ( strResponse.empty() )
		Write( _P("HTTP/1.1 200 OK\r\n") );
	else
		Write( L"HTTP/1.1 " + strResponse );

	SendDefaultHeaders();

	if ( bFileHeaders )
		SendFileHeaders();

	if ( nResourceID == IDR_HTML_BUSY )
		Write( _P("Retry-After: 30\r\n") );

	Write( _P("Content-Type: text/html\r\n") );

	std::string strBodyUTF8 = UTF8Encode( strBody );

	std::wstring strLength;
	strLength = std::format( L"Content-Length: {}\r\n\r\n",  strBodyUTF8.length()  );
	Write( strLength );

	LogOutgoing();

	if ( ! m_bHead ) Write( strBodyUTF8.c_str(), strBodyUTF8.length() );

	StartSending( upsResponse );
}
