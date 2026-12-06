//
// VersionChecker.cpp
//
// Copyright (c) Shareaza Development Team, 2002-2011.
// This file is part of SHAREAZA (shareaza.sourceforge.net)
//
// Shareaza is free software; you can redistribute it
// and/or modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2 of
// the License, or (at your option) any later version.
//
// Shareaza is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Shareaza; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
//

#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DiscoveryServices.h"
#include "GProfile.h"
#include "Library.h"
#include "Network.h"
#include "SharedFile.h"
#include "Transfer.h"
#include "VersionChecker.h"


#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

CVersionChecker VersionChecker;

#define VERSIONCHECKER_FREQUENCY	7


//////////////////////////////////////////////////////////////////////
// CVersionChecker construction

CVersionChecker::CVersionChecker() :
	m_bVerbose( false )
{
}

CVersionChecker::~CVersionChecker()
{
	Stop();
}

void CVersionChecker::ForceCheck()
{
	m_bVerbose = true;
	Settings.VersionCheck.UpdateCheck = true;
	Settings.VersionCheck.NextCheck = 0;
	Start();
}

void CVersionChecker::ClearVersionCheck()
{
	Settings.VersionCheck.UpgradePrompt.Empty();
	Settings.VersionCheck.UpgradeFile.Empty();
	Settings.VersionCheck.UpgradeSHA1.Empty();
	Settings.VersionCheck.UpgradeTiger.Empty();
	Settings.VersionCheck.UpgradeSize.Empty();
	Settings.VersionCheck.UpgradeSources.Empty();
	Settings.VersionCheck.UpgradeVersion.Empty();
}

BOOL CVersionChecker::IsVersionNewer()
{
	WORD nVersion[ 4 ];
	return ( _stscanf_s( Settings.VersionCheck.UpgradeVersion, _T("%hu.%hu.%hu.%hu"),
		&nVersion[ 0 ], &nVersion[ 1 ], &nVersion[ 2 ], &nVersion[ 3 ] ) == 4 ) &&
		( theApp.m_nVersion[ 0 ] < nVersion[ 0 ] ||
		( theApp.m_nVersion[ 0 ] == nVersion[ 0 ] &&
		( theApp.m_nVersion[ 1 ] < nVersion[ 1 ] ||
		( theApp.m_nVersion[ 1 ] == nVersion[ 1 ] &&
		( theApp.m_nVersion[ 2 ] < nVersion[ 2 ] ||
		( theApp.m_nVersion[ 2 ] == nVersion[ 2 ] &&
		( theApp.m_nVersion[ 3 ] < nVersion[ 3 ] ) ) ) ) ) ) );
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker time check

BOOL CVersionChecker::NeedToCheck()
{
	if ( ! IsVersionNewer() ) // user manually upgraded
	{
		ClearVersionCheck();
	}

	if ( ! Settings.VersionCheck.UpdateCheck ) return FALSE;
	if ( ! Settings.VersionCheck.NextCheck ) return TRUE;
	if ( Settings.VersionCheck.NextCheck == 0xFFFFFFFF ) return FALSE;

	return (DWORD)CTime::GetCurrentTime().GetTime() >= Settings.VersionCheck.NextCheck;
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker start

BOOL CVersionChecker::Start()
{
	if ( IsThreadAlive() )
		return TRUE;

	m_pRequest.Clear();

	return BeginThread( "VersionChecker" );
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker stop

void CVersionChecker::Stop()
{
	if ( IsThreadAlive() )
	{
		m_pRequest.Cancel();
		CloseThread();
	}
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker thread run

void CVersionChecker::OnRun()
{
	if ( NeedToCheck() )
	{
		if ( ExecuteRequest() )
		{
			ProcessResponse();
		}
		else
		{
			SetNextCheck( VERSIONCHECKER_FREQUENCY );
		}

		if ( IsThreadEnabled() )
			PostMainWndMessage( WM_VERSIONCHECK, VC_MESSAGE_AND_CONFIRM );
	}
}

static bool IsJsonSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static void AppendUtf8(std::string& out, unsigned int cp)
{
	if ( cp < 0x80 )
		out += static_cast<char>( cp );
	else if ( cp < 0x800 )
	{
		out += static_cast<char>( 0xC0 | ( cp >> 6 ) );
		out += static_cast<char>( 0x80 | ( cp & 0x3F ) );
	}
	else if ( cp < 0x10000 )
	{
		out += static_cast<char>( 0xE0 | ( cp >> 12 ) );
		out += static_cast<char>( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
		out += static_cast<char>( 0x80 | ( cp & 0x3F ) );
	}
	else
	{
		out += static_cast<char>( 0xF0 | ( cp >> 18 ) );
		out += static_cast<char>( 0x80 | ( ( cp >> 12 ) & 0x3F ) );
		out += static_cast<char>( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
		out += static_cast<char>( 0x80 | ( cp & 0x3F ) );
	}
}

static unsigned int ParseHex4(const std::string& s, size_t pos)
{
	unsigned int v = 0;
	for ( int i = 0; i < 4 && pos < s.size(); ++i, ++pos )
	{
		char c = s[ pos ];
		v <<= 4;
		if ( c >= '0' && c <= '9' ) v |= c - '0';
		else if ( c >= 'a' && c <= 'f' ) v |= c - 'a' + 10;
		else if ( c >= 'A' && c <= 'F' ) v |= c - 'A' + 10;
	}
	return v;
}

static bool ReadJsonString(const std::string& s, size_t& pos, std::string& out)
{
	if ( pos >= s.size() || s[ pos ] != '"' )
		return false;
	++pos;
	out.clear();
	while ( pos < s.size() )
	{
		char c = s[ pos++ ];
		if ( c == '"' )
			return true;
		if ( c != '\\' )
		{
			out += c;
			continue;
		}
		if ( pos >= s.size() )
			return false;
		char e = s[ pos++ ];
		switch ( e )
		{
		case '"': out += '"'; break;
		case '\\': out += '\\'; break;
		case '/': out += '/'; break;
		case 'b': out += '\b'; break;
		case 'f': out += '\f'; break;
		case 'n': out += '\n'; break;
		case 'r': out += '\r'; break;
		case 't': out += '\t'; break;
		case 'u':
			{
				unsigned int cp = ParseHex4( s, pos );
				pos += 4;
				if ( cp >= 0xD800 && cp <= 0xDBFF && pos + 1 < s.size() &&
					s[ pos ] == '\\' && s[ pos + 1 ] == 'u' )
				{
					unsigned int low = ParseHex4( s, pos + 2 );
					pos += 6;
					cp = 0x10000 + ( ( cp - 0xD800 ) << 10 ) + ( low - 0xDC00 );
				}
				AppendUtf8( out, cp );
				break;
			}
		default: out += e; break;
		}
	}
	return false;
}

// Extract all JSON string key/value pairs into the response map.  Array items
// share the same key name, so duplicates get a numeric suffix.
static void JsonToStringIMap(const std::string& s, CStringIMap& map)
{
	size_t pos = 0;
	while ( pos < s.size() )
	{
		if ( s[ pos ] != '"' )
		{
			++pos;
			continue;
		}

		std::string key;
		if ( ! ReadJsonString( s, pos, key ) )
			break;

		size_t p = pos;
		while ( p < s.size() && IsJsonSpace( s[ p ] ) ) ++p;
		if ( p >= s.size() || s[ p ] != ':' )
		{
			pos = p;
			continue;
		}
		++p;
		while ( p < s.size() && IsJsonSpace( s[ p ] ) ) ++p;
		if ( p >= s.size() || s[ p ] != '"' )
		{
			pos = p;
			continue;
		}

		pos = p;
		std::string value;
		if ( ! ReadJsonString( s, pos, value ) )
			break;

		CString strKey( (LPCTSTR)CA2W( key.c_str(), CP_UTF8 ) );
		CString strValue( (LPCTSTR)CA2W( value.c_str(), CP_UTF8 ) );
		CString strUnique = strKey;
		CString strExisting;
		int n = 1;
		while ( map.Lookup( strUnique, strExisting ) )
			strUnique.Format( _T("%s.%d"), (LPCTSTR)strKey, n++ );
		map[ strUnique ] = strValue;
	}
}




//////////////////////////////////////////////////////////////////////
// CVersionChecker undertake request

BOOL CVersionChecker::ExecuteRequest()
{
	CString strURL = Settings.VersionCheck.UpdateCheckURL;

	if ( ! m_pRequest.SetURL( strURL ) )
		return FALSE;
	
	theApp.Message( MSG_DEBUG | MSG_FACILITY_OUTGOING, _T("[VersionChecker] Request: %s"), (LPCTSTR)strURL );

	if ( ! m_pRequest.Execute( false ) )
		return FALSE;

	int nStatusCode = m_pRequest.GetStatusCode();
	if ( nStatusCode < 200 || nStatusCode > 299 )
		return FALSE;

	CString strOutput = m_pRequest.GetResponseString();

	theApp.Message( MSG_DEBUG | MSG_FACILITY_INCOMING, _T("[VersionChecker] Response: %s"), (LPCTSTR)strOutput );

	CT2CA pszConvertedAnsiString( strOutput, CP_UTF8 );
	std::string jsonResponse( pszConvertedAnsiString );

	// Parse the JSON
	JsonToStringIMap( jsonResponse, m_pResponse );
	
	return TRUE;

}

// Find URI Asset
CString FindAssetURI(const CStringIMap& map, const CString platform, const CString buildtype) {
	POSITION pos = map.GetStartPosition();
	while (pos != NULL) {
		CString key, value;
		map.GetNextAssoc(pos, key, value);

		if ( key.Find(_T("browser_download_url")) != -1 && value.Find(platform) != -1 && value.Find(buildtype) != -1 ) {
			return value;
		}
	}
	return _T("");  // Return an empty string if no matching value is found
}

// Extract File Name from URI
CString ExtractFileNameFromURI(const CString& URI) {
	int pos = URI.ReverseFind(_T('/'));
	if (pos != -1) {
		return URI.Mid(pos + 1);
	}
	return _T("");  // Return an empty string if no slash is found
}


//////////////////////////////////////////////////////////////////////
// CVersionChecker process response

void CVersionChecker::ProcessResponse()
{
	int nDays = VERSIONCHECKER_FREQUENCY;
	CString strValue;
	
	if ( m_pResponse.Lookup( _T("Message"), strValue ) ||
		 m_pResponse.Lookup( _T("MessageBox"), strValue ) )
	{
		m_sMessage = strValue;
	}
	
	if ( m_pResponse.Lookup( _T("Quote"), strValue ) )
	{
		Settings.VersionCheck.Quote = strValue;
	}
	
	//SystemMsg
	if ( m_pResponse.Lookup( _T("body"), strValue ) )
	{
		for ( strValue += '\n' ; strValue.GetLength() ; )
		{
			CString strLine	= strValue.SpanExcluding( _T("\r\n") );
			strValue		= strValue.Mid( strLine.GetLength() + 1 );
			if ( strLine.GetLength() ) theApp.Message( MSG_NOTICE, strLine );
		}
	}
	
	//UpgradePrompt
	if ( m_pResponse.Lookup( _T("name"), strValue ) )
	{
		CString versionString;
		for (int i = 0; i < strValue.GetLength(); ++i) {
			if (isdigit(strValue[i])) {
				versionString = strValue.Mid(i);
				break;
			}
		}
//		versionString = strValue;

		Settings.VersionCheck.UpgradePrompt = _T("New version available: ") + versionString;
		Settings.VersionCheck.UpgradePrompt.Append(_T("\r\nRelease date: "));
		m_pResponse.Lookup(_T("published_at"), strValue);
		Settings.VersionCheck.UpgradePrompt.Append(strValue);
		Settings.VersionCheck.UpgradePrompt.Append(_T("\r\nChangelog: "));
		m_pResponse.Lookup(_T("body"), strValue);
		Settings.VersionCheck.UpgradePrompt.Append(strValue);


		CString s_platform =
#ifdef _WIN64
			_T("x64");
#else
			_T("Win32");
#endif

		CString s_buildType =
#ifdef DEBUG
			_T("Debug");
#else
			_T("Release");
#endif 


		CString s_UriAsset = FindAssetURI(m_pResponse, s_platform, s_buildType);

		Settings.VersionCheck.UpgradeFile = ExtractFileNameFromURI(s_UriAsset);
//		m_pResponse.Lookup( _T("UpgradeFile"), Settings.VersionCheck.UpgradeFile );
		m_pResponse.Lookup( _T("UpgradeSHA1"), Settings.VersionCheck.UpgradeSHA1 );
		m_pResponse.Lookup( _T("UpgradeTiger"), Settings.VersionCheck.UpgradeTiger );
		m_pResponse.Lookup( _T("UpgradeSize"), Settings.VersionCheck.UpgradeSize );
		Settings.VersionCheck.UpgradeSources = s_UriAsset;
//		m_pResponse.Lookup( _T("UpgradeSources"), Settings.VersionCheck.UpgradeSources );
		//m_pResponse.Lookup( _T("name"), Settings.VersionCheck.UpgradeVersion );
		Settings.VersionCheck.UpgradeVersion = versionString;

		// Old name
		if ( ! Settings.VersionCheck.UpgradeSHA1.GetLength() )
			m_pResponse.Lookup( _T("UpgradeHash"), Settings.VersionCheck.UpgradeSHA1 );
	}
	else
	{
		ClearVersionCheck();
	}

	if ( ! IsVersionNewer() )
	{
		ClearVersionCheck();
	}
	
	if ( m_pResponse.Lookup( _T("AddDiscovery"), strValue ) )
	{
		strValue.Trim();
		theApp.Message( MSG_DEBUG, _T("[VersionChecker] %s = %s"), _T("AddDiscovery"), (LPCTSTR)strValue );
		DiscoveryServices.Add( strValue, CDiscoveryService::dsWebCache );
	}

	if ( m_pResponse.Lookup( _T("AddDiscoveryUHC"), strValue ) )
	{
		strValue.Trim();
		theApp.Message( MSG_DEBUG, _T("[VersionChecker] %s = %s"), _T("AddDiscoveryUHC"), (LPCTSTR)strValue );
		DiscoveryServices.Add( strValue, CDiscoveryService::dsGnutella, PROTOCOL_G1 );
	}

	if ( m_pResponse.Lookup( _T("AddDiscoveryKHL"), strValue ) )
	{
		strValue.Trim();
		theApp.Message( MSG_DEBUG, _T("[VersionChecker] %s = %s"), _T("AddDiscoveryKHL"), (LPCTSTR)strValue );
		DiscoveryServices.Add( strValue, CDiscoveryService::dsGnutella, PROTOCOL_G2 );
	}

	if ( m_pResponse.Lookup( _T("NextCheck"), strValue ) )
	{
		strValue.Trim();
		theApp.Message( MSG_DEBUG, _T("[VersionChecker] %s = %s"), _T("NextCheck"), (LPCTSTR)strValue );
		_stscanf( strValue, _T("%d"), &nDays );
	}
	
	SetNextCheck( nDays );

	m_pResponse.RemoveAll();
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker NextCheck update

void CVersionChecker::SetNextCheck(int nDays)
{
	CTimeSpan tPeriod( nDays, 0, 0, 0 );
	CTime tNextCheck = CTime::GetCurrentTime() + tPeriod;
	Settings.VersionCheck.NextCheck = (DWORD)tNextCheck.GetTime();
}

//////////////////////////////////////////////////////////////////////
// CVersionChecker check if a download is an upgrade

BOOL CVersionChecker::CheckUpgradeHash(const CLibraryFile* pFile)
{
	if ( IsUpgradeAvailable() )
	{
		CShareazaFile oFilter;
		if ( oFilter.m_oSHA1.fromString( Settings.VersionCheck.UpgradeSHA1 ) )
		{
			oFilter.m_nSize = _tstoi64( Settings.VersionCheck.UpgradeSize );

			CQuickLock oLock( Library.m_pSection );
			if ( ! pFile )
				pFile = LibraryMaps.LookupFileByHash( &oFilter, FALSE, TRUE );

			if ( pFile &&
				validAndEqual( pFile->m_oSHA1, oFilter.m_oSHA1 ) &&
				 pFile->m_nSize == oFilter.m_nSize &&
				_tcsicmp( PathFindExtension( pFile->GetPath() ), _T(".exe") ) == 0 )
			{
				m_sUpgradePath = pFile->GetPath();
				PostMainWndMessage( WM_VERSIONCHECK, VC_UPGRADE );
				return TRUE;
			}
		}
	}
	return FALSE;
}
