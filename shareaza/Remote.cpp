#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Remote.h"

#include "Network.h"
#include "MatchObjects.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "VendorCache.h"
#include "SchemaCache.h"
#include "Schema.h"
#include "Transfers.h"
#include "Downloads.h"
#include "Download.h"
#include "DownloadGroups.h"
#include "DownloadGroup.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "Uploads.h"
#include "UploadQueues.h"
#include "UploadQueue.h"
#include "UploadFile.h"
#include "UploadTransfer.h"
#include "UploadTransferBT.h"
#include "Neighbours.h"
#include "G1Neighbour.h"
#include "G2Neighbour.h"
#include "EDNeighbour.h"
#include "EDPacket.h"
#include "GProfile.h"
#include "ShareazaURL.h"

CListCompat<int32_t> CRemote::m_pCookies;

static BOOL IsDownloadExpandable(CDownload* pDownload)
{
	return pDownload->GetSourceCount() > 0;
}

static BOOL IsDownloadFiltered(CDownload* /*pDownload*/)
{
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote construction

CRemote::CRemote(CConnection* pConnection)
{
	CTransfer::AttachTo( pConnection );
	m_mInput.pLimit = m_mOutput.pLimit = NULL;
	OnRead();
}

CRemote::~CRemote()
{
}

/////////////////////////////////////////////////////////////////////////////
// CRemote run event

BOOL CRemote::OnRun()
{
	uint32_t tNow = GetTickCount();
	
	// 3 minute timeout
	if ( ( tNow - m_mOutput.tLast > 3 * 60 * 1000 ) || ( ! Network.IsConnected() ) )
	{
		Close();
		delete this;
		return FALSE;
	}
	
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote dropped event

void CRemote::OnDropped()
{
	Close();
	delete this;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote read event

BOOL CRemote::OnRead()
{
	if ( ! CTransfer::OnRead() ) return FALSE;
	
	if ( m_sHandshake.empty() )
	{
		if ( GetInputLength() > 4096 || ! Settings.Remote.Enable )
		{
			Close();
			return FALSE;
		}
		
		Read( m_sHandshake );
	}
	
	if ( ! m_sHandshake.empty() )
	{
		wprintf( L"%s >> REMOTE REQUEST: %s\n", m_sAddress.c_str(), m_sHandshake.c_str() );

		return ReadHeaders();
	}
	
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote headers complete event

BOOL CRemote::OnHeadersComplete()
{
	if ( m_sHandshake.find(  L"GET /"  ) != 0 )
	{
		Close();
		delete this;
		return FALSE;
	}
	
	m_sHandshake = m_sHandshake.substr( (std::min)( size_t(  4  ), m_sHandshake.size() ) );
	m_sHandshake = m_sHandshake.substr( 0, m_sHandshake.find_first_of( L" \t" ) );
	
	const std::wstring strPath = m_sHandshake.substr( 0, m_sHandshake.find_first_of( L"?&" ) );
	
	m_sRedirect.clear();
	m_sHeader.clear();
	m_sResponse.clear();
	m_pResponse.Clear();
	
	if ( strPath == L"/" )
	{
		SendHTML( IDR_HTML_ABOUT );
	}
	else
		PageSwitch( strPath );

	if ( ! m_sRedirect.empty() )
	{
		Write( _P("HTTP/1.1 302 Found\r\n") );
		Write( _P("Content-Length: 0\r\n") );
		if ( ! m_sHeader.empty() ) Write( m_sHeader );
		Write( _P("Location: ") );
		Write( m_sRedirect );
		Write( _P("\r\n\r\n") );
		LogOutgoing();
	}
	else if ( ! m_sResponse.empty() )
	{
		std::wstring strLength;
		Prepare();
		Output( L"commonFooter" );
		int32_t nBytes = WideCharToMultiByte( CP_UTF8, 0, m_sResponse.c_str(), m_sResponse.length(), NULL, 0, NULL, NULL );
		strLength = std::format( L"Content-Length: {}\r\n",  nBytes  );
		Write( _P("HTTP/1.1 200 OK\r\n") );
		Write( _P("Content-Type: text/html; charset=UTF-8\r\n") );
		Write( strLength );
		if ( ! m_sHeader.empty() ) Write( m_sHeader );
		Write( _P("\r\n") );
		LogOutgoing();
		Write( m_sResponse, CP_UTF8 );
	}
	else if ( m_pResponse.m_nLength )
	{
		Write( _P("HTTP/1.1 200 OK\r\n") );
		std::wstring strLength;
		strLength = std::format( L"Content-Length: {}\r\n",  m_pResponse.m_nLength  );
		Write( strLength );
		if ( ! m_sHeader.empty() ) Write( m_sHeader );
		Write( _P("\r\n") );
		LogOutgoing();
		Write( &m_pResponse );
	}
	else
	{
		SendHTML( IDR_HTML_BROWSER );
	}

	m_sHandshake.clear();

	ClearHeaders();

	OnWrite();
	
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote get a query string key

// Tokenize helper: mimics the old CString::Tokenize semantics
// (skips leading delimiters, sets iPos to -1 when no more tokens exist)
static std::wstring TokenizeNext( const std::wstring& sText, const wchar_t* pszDelims, int32_t& iPos )
{
	if ( iPos < 0 || size_t( iPos ) >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nBegin = size_t( iPos );
	while ( nBegin < sText.length() && wcschr( pszDelims, sText[ nBegin ] ) != NULL )
		nBegin ++;
	if ( nBegin >= sText.length() )
	{
		iPos = -1;
		return std::wstring();
	}
	size_t nEnd = sText.find_first_of( pszDelims, nBegin );
	if ( nEnd == std::wstring::npos )
	{
		iPos = -1;
		return sText.substr( nBegin );
	}
	iPos = int32_t( nEnd ) + 1;
	return sText.substr( nBegin, nEnd - nBegin );
}

std::wstring CRemote::GetKey(const wchar_t* pszName)
{
	int32_t nStart = 0;
	std::wstring strPair = TokenizeNext( m_sHandshake, L"&?", nStart );

	while ( ! strPair.empty() )
	{
		std::wstring strName = strPair.substr( 0, strPair.find_first_of( L"=" ) );

		if ( _wcsicmp( strName.c_str(), pszName ) == 0 )
		{
			strName = strPair.substr( (std::min)( size_t(  strName.length() + 1  ), strPair.size() ) );
			return URLDecode( strName.c_str() );
		}

		strPair = TokenizeNext( m_sHandshake, L"&?", nStart );
	}
	
	strPair.clear();
	return strPair;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote check access cookie helper

BOOL CRemote::CheckCookie()
{
	for ( INT_PTR nHeader = 0 ; nHeader < (INT_PTR)m_pHeaderName.size() ; nHeader ++ )
	{
		if ( _wcsicmp( m_pHeaderName[ nHeader ].c_str(), L"Cookie" ) == 0 )
		{
			if ( const wchar_t* szPos = _tcsistr( m_pHeaderValue[ nHeader ].c_str(), L"shareazaremote=" ) )
			{
				int32_t nCookie = 0;
				_stscanf( szPos + 15, L"%i", &nCookie );
				if ( std::find( m_pCookies.begin(), m_pCookies.end(), nCookie ) != m_pCookies.end() ) return FALSE;
			}
		}
	}
	
	m_sRedirect = L"/remote/";
	return TRUE;
}

// Determines what session ID is currently being used by the logged in user
// and removes it from the cookie list.
BOOL CRemote::RemoveCookie()
{
	for ( INT_PTR nHeader = 0 ; nHeader < (INT_PTR)m_pHeaderName.size() ; nHeader ++ )
	{
		if ( _wcsicmp( m_pHeaderName[ nHeader ].c_str(), L"Cookie" ) == 0 )
		{
			if ( const wchar_t* szPos = _tcsistr( m_pHeaderValue[ nHeader ].c_str(), L"shareazaremote=" ) )
			{
				int32_t nCookie = 0;
				_stscanf( szPos + 15, L"%i", &nCookie );
				auto it = std::find( m_pCookies.begin(), m_pCookies.end(), nCookie );
				if ( it != m_pCookies.end() )
				{
					m_pCookies.erase( it );
					return FALSE;
				}
			}
		}
	}
	
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote prepare to output a HTML segment

void CRemote::Prepare(const wchar_t* pszPrefix)
{
	if ( pszPrefix == NULL )
	{
		m_pKeys.RemoveAll();
		if ( m_sResponse.empty() ) Output( L"commonHeader" );
	}
	else
	{
		for ( POSITION pos = m_pKeys.GetStartPosition() ; pos != NULL ; )
		{
			std::wstring strKey, strValue;
			m_pKeys.GetNextAssoc( pos, strKey, strValue );
			for ( auto& ch : strKey ) ch = towlower( ch );
			if ( strKey.find(  pszPrefix  ) == 0 ) m_pKeys.RemoveKey( strKey );
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// CRemote add a substitution key for the next HTML segment

void CRemote::Add(const wchar_t* pszKey, const wchar_t* pszValue)
{
	m_pKeys[  pszKey ] =  pszValue ;
}

/////////////////////////////////////////////////////////////////////////////
// CRemote output a HTML segment

void CRemote::Output(const wchar_t* pszName)
{
	std::wstring strBody, strValue;
	CRazaFile hFile;
	
	if ( _tcsstr( pszName, L".." ) || _tcschr( pszName, '/' ) ) return;
	strValue = Settings.General.Path + L"\\Remote\\" + pszName + L".htm";
	if ( ! hFile.Open( strValue.c_str(), CRazaFile::modeRead ) ) return;
	
	int32_t nBytes		= (int32_t)hFile.GetLength();
	CAutoVectorPtr< uint8_t > pBytes ( new uint8_t[ nBytes ] );
	hFile.Read( pBytes, nBytes );
	hFile.Close();
	const char* pBody = (const char*)(uint8_t*)pBytes;
	if ( nBytes > 3 && pBytes[0] == 0xEF && pBytes[1] == 0xBB && pBytes[2] == 0xBF )
	{
		// Skip BOM
		pBody += 3;
		nBytes -= 3;
	}
	strBody = UTF8Decode( pBody, nBytes );

	CListCompat<BOOL> pDisplayStack;
	
	for ( BOOL bDisplay = TRUE ; ; )
	{
		int32_t nStart = strBody.find(  L"<%"  );
		
		if ( nStart < 0 )
		{
			if ( bDisplay ) m_sResponse += strBody;
			break;
		}
		else if ( nStart >= 0 )
		{
			if ( bDisplay && nStart > 0 ) m_sResponse += strBody.substr( 0,  nStart  );
			strBody = strBody.substr( (std::min)( size_t(  nStart + 2  ), strBody.size() ) );
		}
		
		int32_t nEnd = strBody.find(  L"%>"  );
		if ( nEnd < 0 ) break;
		
		std::wstring strKey = strBody.substr( 0,  nEnd  );
		strBody = strBody.substr( (std::min)( size_t(  nEnd + 2  ), strBody.size() ) );
		
		strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) );
		strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
		
		if ( strKey.empty() )
		{
		}
		else if ( strKey[  0  ] == '=' && bDisplay )
		{
			strKey = strKey.substr( (std::min)( size_t(  1  ), strKey.size() ) );
			strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) ), strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( m_pKeys.Lookup( strKey, strValue ) ) m_sResponse += strValue;
		}
		else if ( strKey[  0  ] == '?' )
		{
			strKey = strKey.substr( (std::min)( size_t(  1  ), strKey.size() ) );
			strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) ), strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
			
			if ( strKey.empty() )
			{
				if ( ! pDisplayStack.empty() ) { bDisplay = pDisplayStack.back(); pDisplayStack.pop_back(); }
			}
			else
			{
				if ( strKey[  0  ] == '!' )
				{
					strKey = strKey.substr( (std::min)( size_t(  1  ), strKey.size() ) );
					strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) ), strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
					if ( ! m_pKeys.Lookup( strKey, strValue ) ) strValue.clear();
					pDisplayStack.push_back( bDisplay );
					bDisplay = bDisplay && strValue.empty();
				}
				else
				{
					if ( ! m_pKeys.Lookup( strKey, strValue ) ) strValue.clear();
					pDisplayStack.push_back( bDisplay );
					bDisplay = bDisplay && ! strValue.empty();
				}
			}
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page switch

void CRemote::PageSwitch(const std::wstring& strPath)
{
	if ( _wcsicmp( strPath.c_str(), L"/remote" ) == 0 )
	{
		m_sRedirect = L"/remote/";
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/" ) == 0 )
	{
		PageLogin();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/logout" ) == 0 )
	{
		PageLogout();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/home" ) == 0 )
	{
		PageHome();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/search" ) == 0 )
	{
		PageSearch();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/newsearch" ) == 0 )
	{
		PageNewSearch();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/downloads" ) == 0 )
	{
		PageDownloads();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/newdownload" ) == 0 )
	{
		PageNewDownload();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/uploads" ) == 0 )
	{
		PageUploads();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/network" ) == 0 )
	{
		PageNetwork();
	}
	else if ( _wcsicmp( strPath.c_str(), L"/remote/images/" ) == 0 )
	{
		PageImage( strPath );
	}
	else
	{
		PageBanner( strPath );
	}
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : login

void CRemote::PageLogin()
{
	std::wstring strPassword = GetKey( L"password" );
	
	if ( ! strPassword.empty() )
	{
		CSHA pSHA1;
		pSHA1.Add( strPassword.c_str(), strPassword.length() * sizeof(wchar_t) );
		pSHA1.Finish();
        Hashes::Sha1Hash tmp;
        pSHA1.GetHash( &tmp[ 0 ] );
		tmp.validate();
        strPassword = tmp.toString();
	}
	
	if ( GetKey( L"username" ) == Settings.Remote.Username &&
					  strPassword == Settings.Remote.Password &&
		 Settings.Remote.Username.length() > 0 &&
		 Settings.Remote.Password.length() > 0 )
	{
		int32_t nCookie = GetRandomNum( 0i32, _I32_MAX );
		m_pCookies.push_back( nCookie );
		m_sHeader = std::format( L"Set-Cookie: ShareazaRemote={}; path=/remote\r\n",  nCookie  );
		m_sRedirect = std::format( L"/remote/home?{}",  GetRandomNum( 0i32, _I32_MAX )  );
	}
	else
	{
		Prepare();
		if ( GetKey( L"submit" ).length() > 0 ) Add( L"failure", L"true" );
		Output( L"login" );
	}
}

void CRemote::PageLogout()
{
	// Clear the server-side session cookie
	RemoveCookie();
	// Clear the client-side session cookie
	m_sHeader = L"Set-Cookie: ShareazaRemote=0; path=/remote; Max-Age=0\r\n";
	m_sRedirect = L"/remote/";
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : home

void CRemote::PageHome()
{
	if ( CheckCookie() ) return;
	
	Prepare();
	Output( L"home" );
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : search

void CRemote::PageSearch()
{
	if ( CheckCookie() ) return;

	// 界面已剥离：不再有搜索窗口，仅提供新建搜索表单。
	std::wstring str;

	for ( POSITION pos = SchemaCache.GetIterator() ; pos != NULL ; )
	{
		CSchemaPtr pSchema = SchemaCache.GetNext( pos );
		if ( ! pSchema->m_bPrivate && pSchema->m_nType == CSchema::stFile )
		{
			str += L"<option value=\"" + pSchema->GetURI();
			str += L"\">" + pSchema->m_sTitle;
			str += L"</option>\r\n";
		}
	}

	Prepare();
	Output( L"searchHeader" );
	Prepare();
	Add( L"schema_option_list", str.c_str() );
	Output( L"searchNew" );
	Output( L"searchFooter" );
}

void CRemote::PageSearchHeaderColumn(int32_t nColumnID, const wchar_t* pszCaption, const wchar_t* pszAlign)
{
	std::wstring str;
	str = std::format( L"{}",  nColumnID  );
	Add( L"column_id", str.c_str() );
	Add( L"column_align", pszAlign );
	Add( L"column_caption", pszCaption );
	Output( L"searchColumn" );
	Prepare( L"column_" );
}

void CRemote::PageSearchRowColumn(int32_t nColumnID, CMatchFile* pFile, const wchar_t* pszValue, const wchar_t* pszAlign)
{
	std::wstring str;
	str = std::format( L"{}",  nColumnID  );
	Add( L"column_id", str.c_str() );
	Add( L"column_align", pszAlign );
	Add( L"row_urn", pFile->GetURN().c_str() );
	Add( L"row_value", pszValue );
	Output( L"searchRowColumn" );
	Prepare( L"column_" );
	Prepare( L"row_" );
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : newsearch

void CRemote::PageNewSearch()
{
	if ( CheckCookie() ) return;

	// 界面已剥离：没有搜索窗口，无法打开新搜索。
	m_sRedirect = L"home";
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : downloads

void CRemote::PageDownloads()
{
	if ( CheckCookie() ) return;
	
	CRazaSingleLock pLock( &DownloadGroups.m_pSection, TRUE );
	std::wstring str;
	
	Prepare();
	str = std::format( L"{}",  GetRandomNum( 0i32, _I32_MAX )  );
	Add( L"random", str.c_str() );
	Output( L"downloadsHeader" );
	
	BOOL bExclusive = ! GetKey( L"group_exclusive" ).empty();
	BOOL bReveal = ! GetKey( L"group_reveal" ).empty();
	
	for ( POSITION posGroup = DownloadGroups.GetIterator() ; posGroup != NULL ; )
	{
		CDownloadGroup* pGroup = DownloadGroups.GetNext( posGroup );
		
		std::wstring group_id;
		group_id = std::format( L"{}", (uintptr_t)pGroup );
		Add( L"group_id", group_id.c_str() );
		
		if ( bExclusive )
		{
			pGroup->m_bRemoteSelected = ( GetKey( L"group_exclusive" ) == group_id );
		}
		else
		{
			if ( bReveal )
				pGroup->m_bRemoteSelected = TRUE;
			else if ( GetKey( L"group_select" ) == group_id )
				pGroup->m_bRemoteSelected = TRUE;
			else if ( GetKey( L"group_deselect" ) == group_id )
				pGroup->m_bRemoteSelected = FALSE;
		}
		
		Add( L"group_caption", pGroup->m_sName.c_str() );
		if ( pGroup->m_bRemoteSelected ) Add( L"group_selected", L"true" );
		Output( L"downloadsTab" );
		Prepare( L"group_" );
	}
	
	if ( ! GetKey( L"filter_set" ).empty() )
	{
		Settings.Downloads.FilterMask &= ~( DLF_ACTIVE | DLF_QUEUED | DLF_SOURCES | DLF_PAUSED );
		if ( GetKey( L"filter_active" ) == L"1" ) Settings.Downloads.FilterMask |= DLF_ACTIVE;
		if ( GetKey( L"filter_queued" ) == L"1" ) Settings.Downloads.FilterMask |= DLF_QUEUED;
		if ( GetKey( L"filter_sources" ) == L"1" ) Settings.Downloads.FilterMask |= DLF_SOURCES;
		if ( GetKey( L"filter_paused" ) == L"1" ) Settings.Downloads.FilterMask |= DLF_PAUSED;
		Settings.Downloads.ShowSources = ( GetKey( L"filter_show_all" ) == L"1" );
	}
	
	Add( L"filter_active", ( Settings.Downloads.FilterMask & DLF_ACTIVE ) ? L"checked=\"checked\"" : L"" );
	Add( L"filter_queued", ( Settings.Downloads.FilterMask & DLF_QUEUED ) ? L"checked=\"checked\"" : L"" );
	Add( L"filter_sources", ( Settings.Downloads.FilterMask & DLF_SOURCES ) ? L"checked=\"checked\"" : L"" );
	Add( L"filter_paused", ( Settings.Downloads.FilterMask & DLF_PAUSED ) ? L"checked=\"checked\"" : L"" );
	Add( L"filter_show_all", Settings.Downloads.ShowSources ? L"checked=\"checked\"" : L"" );
	Output( L"downloadsTop" );
	
	for ( POSITION posDownload = Downloads.GetIterator() ; posDownload != NULL ; )
	{
		CDownload* pDownload = Downloads.GetNext( posDownload );

		std::wstring download_id;
		download_id = std::format( L"{}", (uintptr_t)pDownload );
		
		if ( GetKey( L"modify_id" ) == download_id )
		{
			const std::wstring action = GetKey( L"modify_action" );
			
			if ( _wcsicmp( action.c_str(), L"expand" ) == 0 && IsDownloadExpandable( pDownload ) )
			{
				pDownload->m_bExpanded = TRUE;
			}
			else if ( _wcsicmp( action.c_str(), L"collapse" ) == 0 && IsDownloadExpandable( pDownload ) )
			{
				pDownload->m_bExpanded = FALSE;
			}
			else if ( _wcsicmp( action.c_str(), L"resume" ) == 0 )
			{
				pDownload->Resume();
			}
			else if ( _wcsicmp( action.c_str(), L"pause" ) == 0 )
			{
				if ( ! pDownload->IsPaused() && ! pDownload->IsTasking() )
					pDownload->Pause();
			}
			else if ( _wcsicmp( action.c_str(), L"cancel" ) == 0 )
			{
				if ( ! pDownload->IsTasking() )
					pDownload->Remove();
				continue;
			}
			else if ( _wcsicmp( action.c_str(), L"clear" ) == 0 )
			{
				if ( pDownload->IsCompleted() )
				{
					pDownload->Remove();
					continue;
				}
			}
			// roo_koo_too improvement
			else if ( _wcsicmp( action.c_str(), L"more_sources" ) == 0 )
			{ 
				pDownload->FindMoreSources();
			}
		}
		
		if ( IsDownloadFiltered( pDownload ) ) continue;
		
		CDownloadGroup* pGroup = NULL;
		
		for ( POSITION posGroup = DownloadGroups.GetIterator() ; posGroup != NULL ; )
		{
			pGroup = DownloadGroups.GetNext( posGroup );
			if ( pGroup->m_bRemoteSelected && pGroup->Contains( pDownload ) ) break;
			pGroup = NULL;
		}
		
		if ( pGroup == NULL ) continue;
		
		Add( L"download_id", download_id.c_str() );
		Add( L"download_filename", pDownload->GetDisplayName().c_str() );
		Add( L"download_size", ( pDownload->m_nSize == SIZE_UNKNOWN ) ?
			LoadString( IDS_STATUS_UNKNOWN ).c_str() : Settings.SmartVolume( pDownload->m_nSize ).c_str() );
		int32_t nProgress = int32_t( pDownload->GetProgress() );
		str = std::format( L"{}",  nProgress  );
		Add( L"download_percent", str.c_str() );
		str = std::format( L"{}",  100 - nProgress  );
		Add( L"download_percent_inverse", str.c_str() );
		Add( L"download_speed", Settings.SmartSpeed( pDownload->GetMeasuredSpeed() ).c_str() );
		if ( IsDownloadExpandable( pDownload ) )
		{
			if ( pDownload->m_bExpanded ) Add( L"download_is_expanded", L"true" );
			else Add( L"download_is_collapsed", L"true" );
		}

		if ( pDownload->IsCompleted() )
		{
			Add( L"download_is_complete", L"true" );
		}
		else if ( pDownload->IsPaused() )
		{
			Add( L"download_is_paused", L"true" );
		}

		Add( L"download_status", pDownload->GetDownloadStatus().c_str() );
		Add( L"download_sources", pDownload->GetDownloadSources().c_str() );
		Output( L"downloadsDownload" );
		
		if ( pDownload->m_bExpanded && IsDownloadExpandable( pDownload ) )
		{
			for ( POSITION posSource = pDownload->GetIterator(); posSource ; )
			{
				CDownloadSource* pSource = pDownload->GetNext( posSource );

				assert( pSource->m_pDownload == pDownload );

				std::wstring source_id;
				source_id = std::format( L"{}", (uintptr_t)pSource );

				if ( GetKey( L"modify_id" ) == source_id )
				{
					const std::wstring modify_action = GetKey( L"modify_action" );

					if ( _wcsicmp( modify_action.c_str(), L"access" ) == 0 )
					{
						// Only create a new Transfer if there isn't already one
						if ( pSource->IsIdle()
							&& pSource->m_nProtocol != PROTOCOL_ED2K )
						{
							if ( pDownload->IsPaused() )
								pDownload->Resume();

							pDownload->Resume();

							if ( pSource->m_bPushOnly )
								pSource->PushRequest();
							else
							{
								CDownloadTransfer* pTransfer = pSource->CreateTransfer();
								if ( pTransfer )
									pTransfer->Initiate();
							}
						}
					}
					else if ( _wcsicmp( modify_action.c_str(), L"forget" ) == 0 )
					{
						pSource->Remove( TRUE, TRUE );
						continue;
					}
				}
				
				if ( Settings.Downloads.ShowSources || pSource->IsConnected() )
				{
					Add( L"source_id", source_id.c_str() );
					Add( L"source_agent", pSource->m_sServer.c_str() );
					Add( L"source_nick", pSource->m_sNick.c_str() );
					
					if ( ! pSource->IsIdle() )
					{
						Add( L"source_status", pSource->GetState( FALSE ).c_str() );
						Add( L"source_volume", Settings.SmartVolume( pSource->GetDownloaded() ).c_str() );
						uint32_t nSpeed = pSource->GetMeasuredSpeed();
						if ( nSpeed )
							Add( L"source_speed", Settings.SmartSpeed( nSpeed ).c_str() );
						Add( L"source_address", pSource->GetAddress().c_str() );
						Add( L"source_caption", ( pSource->GetAddress() + L" - " + pSource->m_sNick ).c_str() );
					}
					else
					{
						Add( L"source_address", WideFromAscii( inet_ntoa( pSource->m_pAddress  ) ).c_str() );
						Add( L"source_caption", ( WideFromAscii( inet_ntoa( pSource->m_pAddress  ) ) + L" - " + pSource->m_sNick ).c_str() );
						
						if ( pSource->m_tAttempt > 0 )
						{
							uint32_t tNow = GetTickCount();
							
							if ( pSource->m_tAttempt >= tNow )
							{
								tNow = ( pSource->m_tAttempt - tNow ) / 1000;
								std::wstring source_status;
								source_status = std::format( L"{:02}:{:02}",  tNow / 60,  tNow % 60  );
								Add( L"source_status", source_status.c_str() );
							}
						}
					}
					
					Output( L"downloadsSource" );
					Prepare( L"source_" );
				}
			}
		}
		
		Prepare( L"download_" );
	}
	
	Output( L"downloadsBottom" );
	Output( L"downloadsFooter" );
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : newDownload

void CRemote::PageNewDownload()
{
	if ( CheckCookie() ) return;
	
	CShareazaURL pURI;
	if ( pURI.Parse( GetKey( L"uri" ).c_str() ) ) Downloads.Add( pURI );
	
	m_sRedirect = L"downloads?group_reveal=all";
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : uploads

void CRemote::PageUploads()
{
	if ( CheckCookie() ) return;

	// 界面已剥离：上传列表控件已删除，无法展示上传队列。
	m_sRedirect = L"home";
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : network

void CRemote::PageNetwork()
{
	if ( CheckCookie() ) return;
	
	CRazaSingleLock pLock( &Network.m_pSection );
	if ( ! pLock.Lock( 1000 ) ) return;
	
	uint32_t nNeighbourID = 0;
	_stscanf( GetKey( L"drop" ).c_str(), L"%lu", &nNeighbourID );
	
	if ( nNeighbourID != 0 )
	{
		if ( CNeighbour* pNeighbour = Neighbours.Get( nNeighbourID ) )
		{
			pNeighbour->Close( IDS_CONNECTION_CLOSED );
		}
	}
	
	std::wstring str;
	
	Prepare();
	str = std::format( L"{}",  GetRandomNum( 0i32, _I32_MAX )  );
	Add( L"random", str.c_str() );
	Output( L"networkHeader" );
	
	PageNetworkNetwork( PROTOCOL_G2, &Settings.Gnutella2.EnableToday, protocolNames[ PROTOCOL_G2 ] );
	PageNetworkNetwork( PROTOCOL_G1, &Settings.Gnutella1.EnableToday, protocolNames[ PROTOCOL_G1 ] );
	PageNetworkNetwork( PROTOCOL_ED2K, &Settings.eDonkey.EnableToday, protocolNames[ PROTOCOL_ED2K ] );
	PageNetworkNetwork( PROTOCOL_BT, &Settings.BitTorrent.EnableToday, protocolNames[ PROTOCOL_BT ] );
	PageNetworkNetwork( PROTOCOL_DC, &Settings.DC.EnableToday, protocolNames[ PROTOCOL_DC ] );
	
	Output( L"networkFooter" );
}

void CRemote::PageNetworkNetwork(int32_t nID, bool* pbConnect, const wchar_t* pszName)
{
	std::wstring str;
	
	str = std::format( L"{}",  nID  );
	
	if ( GetKey( L"connect" ) == str )
	{
		*pbConnect = TRUE;
		Network.Connect( TRUE );
	}
	else if ( GetKey( L"disconnect" ) == str )
	{
		*pbConnect = FALSE;
		
		for ( POSITION pos = Neighbours.GetIterator() ; pos != NULL ; )
		{
			CNeighbour* pNeighbour = Neighbours.GetNext( pos );
			if ( pNeighbour->m_nProtocol == PROTOCOL_NULL ||
				 pNeighbour->m_nProtocol == nID )
				 pNeighbour->Close( IDS_CONNECTION_CLOSED );
		}
	}
	
	Add( L"network_id", str.c_str() );
	Add( L"network_caption", pszName );
	if ( *pbConnect ) Add( L"network_connected", L"true" );
	Output( L"networkNetStart" );
	
	for ( POSITION pos = Neighbours.GetIterator() ; pos != NULL ; )
	{
		CNeighbour* pNeighbour = Neighbours.GetNext( pos );
		if ( pNeighbour->m_nProtocol != nID ) continue;
		pNeighbour->Measure();
		
		str = std::format( L"{}", (uintptr_t)pNeighbour );
		Add( L"row_id", str.c_str() );
		Add( L"row_address", pNeighbour->m_sAddress.c_str() );
		Add( L"row_mode", Neighbours.GetName( pNeighbour ).c_str() );
		Add( L"row_agent", Neighbours.GetAgent( pNeighbour ).c_str() );
		Add( L"row_nick", Neighbours.GetNick( pNeighbour ).c_str() );
		str = std::format( L"{} -/- {}",  pNeighbour->m_nInputCount,  pNeighbour->m_nOutputCount  );
		Add( L"row_packets", str.c_str() );
		str = std::format( L"{} -/- {}", 
			Settings.SmartSpeed( pNeighbour->m_mInput.nMeasure ).c_str(), 
			Settings.SmartSpeed( pNeighbour->m_mOutput.nMeasure ).c_str()  );
		Add( L"row_bandwidth", str.c_str() );
		str = std::format( L"{} -/- {}", 
			Settings.SmartVolume( pNeighbour->m_mInput.nTotal ).c_str(), 
			Settings.SmartVolume( pNeighbour->m_mOutput.nTotal ).c_str()  );
		Add( L"row_total", str.c_str() );
		
		switch ( pNeighbour->m_nState )
		{
		case nrsConnecting:
			LoadString( str, IDS_NEIGHBOUR_CONNECTING );
			break;
		case nrsHandshake1:
		case nrsHandshake2:
		case nrsHandshake3:
			LoadString( str, IDS_NEIGHBOUR_HANDSHAKING );
			break;
		case nrsRejected:
			LoadString( str, IDS_NEIGHBOUR_REJECTED );
			break;
		case nrsClosing:
			LoadString( str, IDS_NEIGHBOUR_CLOSING );
			break;
		case nrsConnected:
			{
				uint32_t tNow = ( GetTickCount() - pNeighbour->m_tConnected ) / 1000;
				if ( tNow > 86400 )
					str = std::format( L"{}:{:02}:{:02}:{:02}",  tNow / 86400,  ( tNow / 3600 ) % 24,  ( tNow / 60 ) % 60,  tNow % 60  );
				else
					str = std::format( L"{}:{:02}:{:02}",  tNow / 3600,  ( tNow / 60 ) % 60,  tNow % 60  );
			}
			break;
		case nrsNull:
		default:
			LoadString( str, IDS_NEIGHBOUR_UNKNOWN );
			break;
		}
		Add( L"row_time", str.c_str() );

		if ( pNeighbour->GetUserCount() )
		{
			if ( pNeighbour->GetUserLimit() )
			{
				str = std::format( L"{}/{}",  pNeighbour->GetUserCount(),  pNeighbour->GetUserLimit()  );
			}
			else
			{
				str = std::format( L"{}",  pNeighbour->GetUserCount()  );
			}				
			Add( L"row_leaves", str.c_str() );
		}

		Add( L"row_caption", ( pNeighbour->m_sAddress + L" - " + Neighbours.GetNick( pNeighbour ) ).c_str() );
		
		Output( L"networkRow" );
		Prepare( L"row_" );
	}
	
	Output( L"networkNetEnd" );
	Prepare( L"network_" );
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : banner

void CRemote::PageBanner(const std::wstring& strPath)
{
	ResourceRequest( strPath, m_pResponse, m_sHeader );
}

/////////////////////////////////////////////////////////////////////////////
// CRemote page : image server

void CRemote::PageImage(const std::wstring& strPath)
{
	if ( CheckCookie() ) return;
	
	CRazaFile hFile;
	if ( hFile.Open( ( Settings.General.Path + L"\\Remote\\images\\" + SafeFilename( strPath.substr( (std::min)( size_t(  15  ), strPath.size() ) ).c_str() ) ).c_str(), CRazaFile::modeRead ) )
	{
		m_pResponse.EnsureBuffer( (uint32_t)hFile.GetLength() );
		hFile.Read( m_pResponse.m_pBuffer, (UINT)hFile.GetLength() );
		m_pResponse.m_nLength += (uint32_t)hFile.GetLength();
		hFile.Close();
	}
}
