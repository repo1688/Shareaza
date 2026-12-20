#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Datagrams.h"
#include "DiscoveryServices.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "GProfile.h"
#include "HostCache.h"
#include "Kademlia.h"
#include "Neighbour.h"
#include "Neighbours.h"
#include "Network.h"
#include "Packet.h"
#include "Security.h"
#include "VendorCache.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CDiscoveryServices DiscoveryServices;

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices construction

CDiscoveryServices::CDiscoveryServices() :
	m_pWebCache		( NULL ),
	m_nWebCache		( wcmHosts ),
	m_pSubmit		( NULL ),
	m_nLastQueryProtocol ( PROTOCOL_NULL ),
	m_tUpdated		( 0 ),
	m_nLastUpdateProtocol ( PROTOCOL_NULL ),
	m_bFirstTime	( TRUE ),
	m_tExecute		( 0 ),
	m_tQueried		( 0 )
{
}

CDiscoveryServices::~CDiscoveryServices()
{
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices list access

POSITION CDiscoveryServices::GetIterator() const
{
	ASSUME_LOCK( Network.m_pSection );

	return m_pList.GetHeadPosition();
}

CDiscoveryService* CDiscoveryServices::GetNext(POSITION& pos) const
{
	ASSUME_LOCK( Network.m_pSection );

	return m_pList.GetNext( pos );
}

BOOL CDiscoveryServices::Check(const CDiscoveryService* pService, CDiscoveryService::Type nType) const
{
	ASSUME_LOCK( Network.m_pSection );

	return pService && m_pList.Find( const_cast< CDiscoveryService* >( pService ) ) &&
		( ( nType == CDiscoveryService::dsNull ) || ( pService->m_nType == nType ) );
}

uint32_t CDiscoveryServices::GetCount(CDiscoveryService::Type nType, PROTOCOLID nProtocol) const
{
	ASSUME_LOCK( Network.m_pSection );

	uint32_t nCount = 0;
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		const CDiscoveryService* ptr = m_pList.GetNext( pos );
		if ( ( nType == CDiscoveryService::dsNull ) || ( ptr->m_nType == nType ) )	// If we're counting all types, or it matches
		{
			if ( ( nProtocol == PROTOCOL_NULL ) ||									// If we're counting all protocols
			   ( ( nProtocol == PROTOCOL_G1   ) && ptr->m_bGnutella1 ) ||			// Or we're counting G1 and it matches
			   ( ( nProtocol == PROTOCOL_G2   ) && ptr->m_bGnutella2 ) )			// Or we're counting G2 and it matches
			{
			   nCount++;
			}
		}
	}
	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices list modification

BOOL CDiscoveryServices::Add(LPCTSTR pszAddress, CDiscoveryService::Type nType, PROTOCOLID nProtocol)
{
	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	CString strAddress( pszAddress );

	// Trim any excess whitespace.
	// Trim garbage on the end- sometimes you get "//", "./", "./." etc. (Bad caches)
	bool bEndSlash = strAddress.GetAt( strAddress.GetLength() - 1 ) == '/';
	strAddress.TrimLeft();
	strAddress.TrimRight();
	strAddress.TrimRight( L"./" );

	if ( bEndSlash ) strAddress.Append( L"/" );

	if ( strAddress.GetLength() < 8 )
		// Reject impossibly short services
		return FALSE;

	if ( GetByAddress( strAddress ) != NULL )
		// Already in list
		return TRUE;

	CDiscoveryService* pService = NULL;

	switch ( nType )
	{
	case CDiscoveryService::dsWebCache:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress );
		break;

	case CDiscoveryService::dsServerMet:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress );
		break;

	case CDiscoveryService::dsDCHubList:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress );
		break;

	case CDiscoveryService::dsGnutella:
		if ( CheckWebCacheValid( pszAddress ) )
		{
			pService = new CDiscoveryService( nType, strAddress );

			if ( _tcsnicmp( strAddress, _PT( DSGnutellaTCP ) ) == 0 )
			{
				nProtocol = PROTOCOL_G1;
				pService->m_nSubType = CDiscoveryService::dsGnutellaTCP;
			}
			else if ( _tcsnicmp( strAddress, _PT( DSGnutella2TCP ) ) == 0 )
			{
				nProtocol = PROTOCOL_G2;
				pService->m_nSubType = CDiscoveryService::dsGnutella2TCP;
			}
			else if ( _tcsnicmp( strAddress, _PT( DSGnutellaUDPHC ) )  == 0 )
			{
				nProtocol = PROTOCOL_G1;
				pService->m_nSubType = CDiscoveryService::dsGnutellaUDPHC;
			}
			else if ( _tcsnicmp( strAddress, _PT( DSGnutella2UDPKHL ) )  == 0 )
			{
				nProtocol = PROTOCOL_G2;
				pService->m_nSubType = CDiscoveryService::dsGnutella2UDPKHL;
			}
		}
		break;

	case CDiscoveryService::dsBlocked:
		pService = new CDiscoveryService( nType, strAddress );
		for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
		{
			CDiscoveryService* pItem = m_pList.GetNext( pos );

			if ( _tcsistr( pItem->m_sAddress, pService->m_sAddress ) != NULL )
			{
				if ( pItem->m_nType != CDiscoveryService::dsBlocked )
				{
					pItem->m_nType = CDiscoveryService::dsBlocked;
					delete pService;
					return FALSE;
				}
			}
		}
		break;

	case CDiscoveryService::dsNull:
		assert( nType != CDiscoveryService::dsNull );
		break;
	}

	if ( pService == NULL )
		return FALSE;

	// Set the appropriate protocol flags
	switch( nProtocol )
	{
	case PROTOCOL_ED2K:
	case PROTOCOL_DC:
		pService->m_bGnutella2 = FALSE;
		pService->m_bGnutella1 = FALSE;
		break;
	case PROTOCOL_G2:
		pService->m_bGnutella2 = TRUE;
		pService->m_bGnutella1 = FALSE;
		break;
	case PROTOCOL_G1:
		pService->m_bGnutella2 = FALSE;
		pService->m_bGnutella1 = TRUE;
		break;
	default:
		pService->m_bGnutella2 = TRUE;
		pService->m_bGnutella1 = TRUE;
		break;
	}

	return Add( pService );
}

BOOL CDiscoveryServices::Add(CDiscoveryService* pService)
{
	if ( pService == NULL )
		// Can't add a null
		return FALSE;

	// If it's a webcache with no protocols set, assume it's for both.
	if ( ( pService->m_bGnutella2 == FALSE ) &&
		 ( pService->m_bGnutella1 == FALSE ) &&
		 ( pService->m_nType == CDiscoveryService::dsWebCache ) )
	{
		pService->m_bGnutella2 = TRUE;
		pService->m_bGnutella1 = TRUE;
	}

	CQuickLock pLock( Network.m_pSection );

	// Stop if we already have enough caches
	if ( ( pService->m_bGnutella2 && ( GetCount( pService->m_nType, PROTOCOL_G2 ) >= Settings.Discovery.CacheCount ) ) ||
		 ( pService->m_bGnutella1 && ( GetCount( pService->m_nType, PROTOCOL_G1 ) >= Settings.Discovery.CacheCount ) ) )
	{
		// Check if the service is already in the list.
		if ( m_pList.Find( pService ) == NULL )
		{
			// It's a new service, but we don't want more. We should delete it.
			theApp.Message( MSG_DEBUG, _T("[DiscoveryServices] Maximum discovery service count reached, %s not added"), (LPCTSTR)pService->m_sAddress );
			delete pService;
			return FALSE;
		}
		else
		{
			// We already had this service on the list. Do nothing.
			return TRUE;
		}
	}

	// Add the service to the list if it's not there already
	if ( m_pList.Find( pService ) == NULL )
	{
		m_pList.push_back( pService );
		MergeURLs();
	}

	return TRUE;
}

void CDiscoveryServices::Remove(CDiscoveryService* pService, BOOL bCheck)
{
	ASSUME_LOCK( Network.m_pSection );

	if ( POSITION pos = m_pList.Find( pService ) ) m_pList.RemoveAt( pos );
	delete pService;

	if ( bCheck )
		CheckMinimumServices();
}

BOOL CDiscoveryServices::CheckWebCacheValid(LPCTSTR pszAddress)
{
	// Check it's long enough
	if ( _tcsclen( pszAddress ) < 12 )
		return FALSE;

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	// Check it's not blocked
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );

		if ( pService->m_nType == CDiscoveryService::dsBlocked )
		{
			if ( _tcsistr( pszAddress, pService->m_sAddress ) != NULL )
				return FALSE;
		}
	}

	// Check it has a valid protocol
	if (	  _tcsnicmp( pszAddress, _PT( "http://" ) ) == 0 )
		pszAddress += 7;
	else if ( _tcsnicmp( pszAddress, _PT( "https://" ) ) == 0 )
		pszAddress += 8;
	else if ( _tcsnicmp( pszAddress, _PT( DSGnutellaTCP ) ) == 0 )
		return TRUE;
	else if ( _tcsnicmp( pszAddress, _PT( DSGnutella2TCP ) ) == 0 )
		return TRUE;
	else if ( _tcsnicmp( pszAddress, _PT( DSGnutellaUDPHC ) ) == 0 )
		return TRUE;
	else if ( _tcsnicmp( pszAddress, _PT( DSGnutella2UDPKHL ) ) == 0 )
		return TRUE;
	else
		return FALSE;

	// Scan through, make sure there are some '.' in there.
	pszAddress = _tcschr( pszAddress, '.' );
	if ( pszAddress == NULL ) return FALSE;

	// And check we have a '/' as well
	pszAddress = _tcschr( pszAddress, '/' );
	if ( pszAddress == NULL ) return FALSE;

	// Probably okay
	return TRUE;
}

BOOL CDiscoveryServices::CheckMinimumServices()
{
	// Add the default services if we don't have enough
	if ( ! EnoughServices() )
	{
		AddDefaults();
		return FALSE;
	}

	return TRUE;
}

//DWORD CDiscoveryServices::MetQueried() const
//{
//	return m_tMetQueried;
//}

uint32_t CDiscoveryServices::LastExecute() const
{
	return m_tExecute;
}

CDiscoveryService* CDiscoveryServices::GetByAddress(LPCTSTR pszAddress) const
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );

		int32_t nLen = pService->m_sAddress.GetLength();
		if ( nLen > 45 )
		{
			// If it's a long webcache address, ignore the last few characters when checking
			if ( _tcsnicmp( pService->m_sAddress, pszAddress, nLen - 2 ) == 0 )
				return pService;
		}
		else
		{
			if ( pService->m_sAddress.CompareNoCase( pszAddress ) == 0 )
				return pService;
		}
	}

	return NULL;
}

CDiscoveryService* CDiscoveryServices::GetByAddress(const IN_ADDR* pAddress, uint16_t nPort, CDiscoveryService::SubType nSubType)
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );

			if ( pService->m_nSubType == nSubType && pService->m_pAddress.S_un.S_addr == pAddress->S_un.S_addr &&
				pService->m_nPort == nPort )
				return pService;
	}

	return NULL;
}

void CDiscoveryServices::Clear()
{
	CQuickLock pLock( Network.m_pSection );

	Stop();

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		delete m_pList.GetNext( pos );
	}

	m_pList.clear();
}

void CDiscoveryServices::Stop()
{
	if ( IsThreadAlive() )
	{
		m_pRequest.Cancel();
		CloseThread();
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices load and save

BOOL CDiscoveryServices::Load()
{
	CString strFile = Settings.General.UserPath + _T("\\Data\\Discovery.dat");

	if ( PathFileExists( strFile ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( CStringA( CString( strFile ) ) ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			try
			{
				CQuickLock pLock( Network.m_pSection );
				FromXML( pDoc->RootElement() );
			}
			catch ( CRazaException* pException )
			{
				pException->Delete();
				theApp.Message( MSG_ERROR, _T("Failed to load discovery service list: %s"), (LPCTSTR)strFile );
			}
			delete pDoc;
		}
	}

	// Check we have the minimum number of services (in case of file corruption, etc)
	if ( ! EnoughServices() )
	{
		AddDefaults();	// Re-add the default list
		Save();			// And save it
	}

	return TRUE;
}

BOOL CDiscoveryServices::Save()
{
	CString strTemp = Settings.General.UserPath + _T("\\Data\\Discovery.tmp");
	CString strFile = Settings.General.UserPath + _T("\\Data\\Discovery.dat");

	tinyxml2::XMLDocument oDoc;
	oDoc.Clear();
	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "discovery" );
	oDoc.InsertEndChild( pRoot );

	try
	{
		CQuickLock pLock( Network.m_pSection );
		ToXML( pRoot );
	}
	catch ( CRazaException* pException )
	{
		pException->Delete();
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save discovery service list: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CFile pXmlFile; if ( ! pXmlFile.Open( strTemp, CFile::modeWrite | CFile::modeCreate | CFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( CRazaException* pException ) { pXmlFile.Abort(); pException->Delete(); return false; } return true; }() ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save discovery service list: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp, strFile, MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save discovery service list: %s"), (LPCTSTR)strFile );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices Check we have the minimum number of services
// Returns TRUE if there are enough services, or FALSE if there are not.

BOOL CDiscoveryServices::EnoughServices() const
{
	int32_t nWebCacheCount = 0, nServerMetCount = 0, nDCHubList = 0;	// Types of services
	int32_t nG1Count = 0, nG2Count = 0;					// Protocols

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return TRUE;

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );
		if ( pService->m_nType == CDiscoveryService::dsWebCache )
		{
			nWebCacheCount++;

			if ( pService->m_bGnutella1 ) nG1Count++;
			if ( pService->m_bGnutella2 ) nG2Count++;
		}
		else if ( pService->m_nType == CDiscoveryService::dsServerMet )
		{
			nServerMetCount++;
		}
		else if ( pService->m_nType == CDiscoveryService::dsDCHubList )
		{
			nDCHubList++;
		}
		else if ( pService->m_nType == CDiscoveryService::dsGnutella )
		{
			if ( pService->m_nSubType == CDiscoveryService::dsGnutellaUDPHC ) nG1Count++;
			if ( pService->m_nSubType == CDiscoveryService::dsGnutella2UDPKHL ) nG2Count++;
		}
	}

	return ( ( nWebCacheCount   >= 1 ) &&	// At least 1 webcache
			 ( nG2Count			>= 5 ) &&	// At least 5 G2 services
			 ( nG1Count			>= 3 ) &&	// At least 3 G1 services
			 ( nServerMetCount  >= 2 ) &&	// At least 2 server.met
			 ( nDCHubList		>= 1 ) );	// At least 1 DC++ hub list
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices defaults

void CDiscoveryServices::AddDefaults()
{
	CString strFile = Settings.General.Path + _T("\\Data\\DefaultServices.dat");
	int32_t nCount = 0;

	auto AddServiceByType = [&]( TCHAR chType, const CString& strService ) -> void
	{
		switch ( chType )
		{
		case '1':
			if ( Add( strService, CDiscoveryService::dsWebCache, PROTOCOL_G1 ) )	// G1 service
				nCount ++;
			break;
		case '2':
			if ( Add( strService, CDiscoveryService::dsWebCache, PROTOCOL_G2 ) )	// G2 service
				nCount ++;
			break;
		case 'M':
			if ( Add( strService, CDiscoveryService::dsWebCache ) )					// Multi-network service
				nCount ++;
			break;
		case 'D':
			if ( Add( strService, CDiscoveryService::dsServerMet, PROTOCOL_ED2K ) )	// eDonkey service
				nCount ++;
			break;
		case 'C':
			if ( Add( strService, CDiscoveryService::dsDCHubList, PROTOCOL_DC ) )	// DC++ service
				nCount ++;
			break;
		case 'U':
			if ( Add( strService, CDiscoveryService::dsGnutella ) )					// Bootstrap and UDP Discovery Service
				nCount ++;
			break;
		case 'X':
			if ( Add( strService, CDiscoveryService::dsBlocked ) )					// Blocked service
				nCount ++;
			break;
		case '#':																	// Comment line
			break;
		default:
			theApp.Message( MSG_ERROR, _T("Error line in discovery service list: %s"), (LPCTSTR)strService );
		}
	};

	// New format: semantic XML document
	if ( PathFileExists( strFile ) )
	{
		tinyxml2::XMLDocument oDoc;
		if ( oDoc.LoadFile( CStringA( strFile ) ) == tinyxml2::XML_SUCCESS )
		{
			const tinyxml2::XMLElement* pRoot = oDoc.RootElement();
			if ( pRoot != NULL && _stricmp( pRoot->Name(), "discoveryServices" ) == 0 )
			{
				theApp.Message( MSG_NOTICE, _T("Loading default discovery service list: %s"), (LPCTSTR)strFile );

				for ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "service" ) ; pElem ; pElem = pElem->NextSiblingElement( "service" ) )
				{
					const char* pszType = pElem->Attribute( "type" );
					const char* pszUrl = pElem->Attribute( "url" );
					if ( pszUrl == NULL )
						pszUrl = pElem->GetText();
					if ( pszType == NULL || !*pszType || pszUrl == NULL || !*pszUrl )
						continue;

					AddServiceByType( (TCHAR)pszType[ 0 ], Conv::Wide( pszUrl ) );
				}

				theApp.Message( MSG_DEBUG, _T( "[DiscoveryServices] Loaded %d services." ), nCount );
				return;
			}
		}
	}

	// Legacy text format
	CFile pFile;
	if ( pFile.Open( strFile, CFile::modeRead ) )			// Load default list from file if possible
	{
		theApp.Message( MSG_NOTICE, _T("Loading default discovery service list: %s"), (LPCTSTR)strFile );

		try
		{
			CBuffer pBuffer;
			pBuffer.EnsureBuffer( (uint32_t)pFile.GetLength() );
			pBuffer.m_nLength = (uint32_t)pFile.GetLength();
			pFile.Read( pBuffer.m_pBuffer, pBuffer.m_nLength );

			CString strLine;
			while ( pBuffer.ReadLine( strLine ) )
			{
				strLine.Trim( _T( " \t\r\n" ) );
				if ( strLine.IsEmpty() )
					// Blank comment line
					continue;

				const CString strService = strLine.Right( strLine.GetLength() - 2 );
				AddServiceByType( strLine.GetAt( 0 ), strService );
			}

			theApp.Message( MSG_DEBUG, _T( "[DiscoveryServices] Loaded %d services." ), nCount );
		}
		catch ( CRazaException* pException )
		{
			pFile.Abort();
			pException->Delete();
			theApp.Message( MSG_ERROR, _T("Failed to load discovery service list: %s"), (LPCTSTR)strFile );
		}
	}
	else
		theApp.Message( MSG_ERROR, _T("Failed to load discovery service list: %s"), (LPCTSTR)strFile );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices Merge URLs

void CDiscoveryServices::MergeURLs()
{
	ASSUME_LOCK( Network.m_pSection );

	std::vector< CDiscoveryService* > G1URLs, G2URLs, MultiURLs, OtherURLs;

	//Building the arrays...
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );
		if ( pService->m_nType == CDiscoveryService::dsWebCache )
		{
			if ( pService->m_bGnutella1 && pService->m_bGnutella2 )
			{
				MultiURLs.push_back( pService );	//Multi-network array
			}
			else if ( pService->m_bGnutella1 )
			{
				G1URLs.push_back( pService );	//Gnutella array
			}
			else if ( pService->m_bGnutella2 )
			{
				G2URLs.push_back( pService );	//Gnutella2 array
			}
		}
		else
		{
			OtherURLs.push_back( pService );	//Ignore anything other than a GWC and pass off into the 'otherURLs array'.
		}
	}

	if ( !MultiURLs.empty() )
	{
		for ( int32_t index = 0; index < MultiURLs.size(); index++ )
		{
			for ( int32_t dup_index = 0; dup_index < MultiURLs.size(); dup_index++ )
			{
				//Checking for identical duplicate.
				if ( MultiURLs[index]->m_sAddress == MultiURLs[dup_index]->m_sAddress && index != dup_index )
				{
					MultiURLs.erase( MultiURLs.begin() + dup_index );
				}
			}
			if ( !G1URLs.empty() )
			{
				//Remove G1 service if it matches that of a multi.
				for ( int32_t index2 = 0; index2 < G1URLs.size(); index2++ )
				{
					if ( MultiURLs[index]->m_sAddress == G1URLs[index2]->m_sAddress )
					{
						G1URLs.erase( G1URLs.begin() + index2 );
					}
				}
			}
			if ( !G2URLs.empty() )
			{
				//Remove G2 service if it matches that of a multi.
				for ( int32_t index3 = 0; index3 < G2URLs.size(); index3++ )
				{
					if ( MultiURLs[index]->m_sAddress == G2URLs[index3]->m_sAddress )
					{
						G2URLs.erase( G2URLs.begin() + index3 );
					}
				}
			}
		}
	}
	if ( !G1URLs.empty() )
	{
		for (int32_t index4 = 0; index4 < G1URLs.size(); index4++)
		{
			for ( int32_t dup_index2 = 0; dup_index2 < G1URLs.size(); dup_index2++ )
			{
				//Checking for identical duplicate.
				if ( G1URLs[index4]->m_sAddress == G1URLs[dup_index2]->m_sAddress && index4 != dup_index2 )
				{
					G1URLs.erase( G1URLs.begin() + dup_index2 );
				}
			}
			if ( !G2URLs.empty() )
			{
				//If G1 and G2 of the same URL exist, drop one and upgrade the other to multi status.
				for ( int32_t index5 = 0; index5 < G2URLs.size(); index5++ )
				{
					if ( G1URLs[index4]->m_sAddress == G2URLs[index5]->m_sAddress )
					{
						CDiscoveryService* pService = G1URLs[index4];
						pService->m_bGnutella2 = true;
						G1URLs[index4] = pService;
						G2URLs.erase( G2URLs.begin() + index5 );
					}
				}
			}
		}
	}
	if ( !G2URLs.empty() )
	{
		for (int32_t index6 = 0; index6 < G2URLs.size(); index6++)
		{
			for ( int32_t dup_index3 = 0; dup_index3 < G2URLs.size(); dup_index3++ )
			{
				//Checking for identical duplicate
				if ( G2URLs[index6]->m_sAddress == G2URLs[dup_index3]->m_sAddress && index6 != dup_index3 )
				{
					G2URLs.erase( G2URLs.begin() + dup_index3 );
				}
			}
		}
	}

	if ( !G1URLs.empty() || !G2URLs.empty() || !MultiURLs.empty() || !OtherURLs.empty() )
	{
		//Updating the list...
		m_pList.clear();
		if ( !G1URLs.empty() )
		{
			for ( int32_t g1_index = 0; g1_index < G1URLs.size(); g1_index++ )
			{
				m_pList.push_back( G1URLs[g1_index] );
			}
		}
		if ( !G2URLs.empty() )
		{
			for ( int32_t g2_index = 0; g2_index < G2URLs.size(); g2_index++ )
			{
				m_pList.push_back( G2URLs[g2_index] );
			}
		}
		if ( !MultiURLs.empty() )
		{
			for ( int32_t multi_index = 0; multi_index < MultiURLs.size(); multi_index++ )
			{
				m_pList.push_back( MultiURLs[multi_index] );
			}
		}
		if ( !OtherURLs.empty() )
		{
			for ( int32_t other_index = 0; other_index < OtherURLs.size(); other_index++ )
			{
				m_pList.push_back( OtherURLs[other_index] );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices update

BOOL CDiscoveryServices::Update()
{
	// Don't update too frequently
	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( tNow < Settings.Discovery.DefaultUpdate + m_tUpdated )
		return FALSE;

	// Must be up for two hours
	if ( Network.GetStableTime() < 2 * 60 * 60 )
		return FALSE;

	// Determine which network/protocol to update
	PROTOCOLID nProtocol;
	if ( Neighbours.IsG2Hub() )						// G2 hub mode is active
	{
		if ( Neighbours.IsG1Ultrapeer() )			// G2 and G1 are active
		{
			// Update the one we didn't update last time
			if ( m_nLastUpdateProtocol == PROTOCOL_G2 )
				nProtocol = PROTOCOL_G1;
			else
				nProtocol = PROTOCOL_G2;
		}
		else										// Only G2 is active
			nProtocol = PROTOCOL_G2;
	}
	else if ( Neighbours.IsG1Ultrapeer() )			// Only G1 active
		nProtocol = PROTOCOL_G1;
	else											// No protocols active- no updates
		return FALSE;

	// TODO: Ultrapeer mode hasn't been updated or tested in a long time

	// Must have at least 4 peers
#ifndef LAN_MODE
	if ( Neighbours.GetCount( nProtocol, -1, ntNode ) < 4 ) return FALSE;
#endif // LAN_MODE

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( m_pRequest.IsPending() )
		// Don't run concurrent request
		return FALSE;

	Stop();

	// Select a random webcache of the appropriate sort
	CDiscoveryService* pService = GetRandomWebCache( nProtocol, TRUE, NULL, TRUE );
	if ( pService == NULL ) return FALSE;

	// Make the update request
	return RequestWebCache( FALSE, pService, wcmUpdate, nProtocol );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute

// This is called when trying to connect to a network, and at intervals while connected.
// Makes sure you have hosts available to connect to. Be very careful not to be aggressive here.
// You should never query server.met files, because of the load it would create.
// This is public, and will be called quite regularly.

BOOL CDiscoveryServices::Execute(PROTOCOLID nProtocol, USHORT nForceDiscovery)
{
	/*
		nProtocol:
			PROTOCOL_NULL	- Auto Detection
		nForceDiscovery:
			FALSE - Normal discovery. There is a time limit and a check if it is needed
			1 - Forced discovery. Partial time limit and withOUT check if it is needed ( Used inside CNeighboursWithConnect::Maintain() )
			2 - Unlimited discovery. No time limit but there is the check if it is needed ( Only from QuickStart Wizard )
	*/

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( m_pRequest.IsPending() )
		return FALSE;

	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( m_tExecute != 0 && tNow - m_tExecute < 10 && nForceDiscovery < 2 ) return FALSE;
	if ( m_tQueried != 0 && tNow - m_tQueried < 60 && nForceDiscovery == 0 ) return FALSE;
	if ( nForceDiscovery > 0 && nProtocol == PROTOCOL_NULL ) return FALSE;

	m_tExecute = tNow;

#ifdef LAN_MODE
	BOOL	bG1Required = FALSE;

	BOOL	bG2Required = Settings.Gnutella2.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G2 ) &&
		( nForceDiscovery == 1 || HostCache.Gnutella2.CountHosts( TRUE ) == 0 );

	BOOL	bEdRequired = FALSE;
	BOOL	bDCRequired = FALSE;
#else // LAN_MODE
	BOOL	bG1Required = Settings.Gnutella1.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G1 ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_G1 ) );

	BOOL	bG2Required = Settings.Gnutella2.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G2 ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_G2 ) );

	BOOL	bEdRequired = Settings.eDonkey.EnableToday && Settings.eDonkey.AutoDiscovery &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_ED2K ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_ED2K ) );

	BOOL	bDCRequired = Settings.DC.EnableToday && Settings.DC.AutoDiscovery &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_DC ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_DC ) );
#endif // LAN_MODE

	// Broadcast discovery
	if ( Settings.Connection.EnableBroadcast )
	{
		static bool bBroadcast = true;	// test, broadcast, cache, broadcast, cache, ...
		bBroadcast = ! bBroadcast;
		if ( bBroadcast && bG2Required )
		{
			theApp.Message( MSG_NOTICE, IDS_DISCOVERY_QUERY, _T("BROADCAST") );
			SOCKADDR_IN addr = { AF_INET, Network.m_pHost.sin_port };
			addr.sin_addr.S_un.S_addr = INADDR_BROADCAST;
			return Datagrams.Send( &addr, CG2Packet::New( G2_PACKET_DISCOVERY ), TRUE, 0, FALSE );
		}
	}

	if ( nProtocol == PROTOCOL_NULL )	// All hosts are wanted
		return  ( ! bG1Required || RequestRandomService( PROTOCOL_G1 ) ) &&
				( ! bG2Required || RequestRandomService( PROTOCOL_G2 ) ) &&
				( ! bEdRequired || RequestRandomService( PROTOCOL_ED2K ) ) &&
				( ! bDCRequired || RequestRandomService( PROTOCOL_DC ) );
	else if ( bG1Required )	// Only G1
		return RequestRandomService( PROTOCOL_G1 );
	else if ( bG2Required )	// Only G2
		return RequestRandomService( PROTOCOL_G2 );
	else if ( bEdRequired )	// Only Ed
		return RequestRandomService( PROTOCOL_ED2K );
	else if ( bDCRequired )	// Only DC++
		return RequestRandomService( PROTOCOL_DC );
	else
		return TRUE;	// No Discovery needed

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices resolve N gnutella bootstraps

void CDiscoveryServices::ExecuteBootstraps(PROTOCOLID nProtocol)
{
	theApp.Message( MSG_NOTICE, IDS_DISCOVERY_BOOTSTRAP );

	// TCP bootstraps
	if ( Settings.Gnutella1.EnableToday && Settings.Gnutella2.EnableToday && nProtocol == PROTOCOL_NULL )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, FALSE, PROTOCOL_NULL );
	else if ( Settings.Gnutella2.EnableToday && nProtocol == PROTOCOL_G2 )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, FALSE, PROTOCOL_G2 );
	else if ( Settings.Gnutella1.EnableToday && nProtocol == PROTOCOL_G1 )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, FALSE, PROTOCOL_G1 );
}

int32_t CDiscoveryServices::ExecuteBootstraps(int32_t nCount, BOOL bUDP, PROTOCOLID nProtocol)
{
	std::vector< CDiscoveryService* > pRandom;
	int32_t nSuccess;
	BOOL bGnutella1, bGnutella2;
	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	switch(nProtocol)
	{
		case PROTOCOL_G1:
			bGnutella1 = TRUE;
			bGnutella2 = FALSE;
			break;
		case PROTOCOL_G2:
			bGnutella1 = FALSE;
			bGnutella2 = TRUE;
			break;
		default:
			bGnutella1 = TRUE;
			bGnutella2 = TRUE;
	}

	if ( nCount < 1 )
		return 0;

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return 0;

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );
		if ( pService->m_nType == CDiscoveryService::dsGnutella &&
			( ( bGnutella1 && bGnutella2 ) || ( bGnutella1 == pService->m_bGnutella1 && bGnutella2 == pService->m_bGnutella2 ) ) &&
			( ( ( pService->m_nSubType == CDiscoveryService::dsGnutellaUDPHC || pService->m_nSubType == CDiscoveryService::dsGnutella2UDPKHL ) && bUDP && ( tNow >= 300 + pService->m_tAccessed ) ) ||
			( ( pService->m_nSubType == CDiscoveryService::dsOldBootStrap || pService->m_nSubType == CDiscoveryService::dsGnutellaTCP || pService->m_nSubType == CDiscoveryService::dsGnutella2TCP ) && ! bUDP ) ) )
				pRandom.push_back( pService );
	}

	for ( nSuccess = 0 ; nCount > 0 && pRandom.size() > 0 ; )
	{
		INT_PTR nRandom = GetRandomNum< INT_PTR >( 0, pRandom.size() - 1 );
		CDiscoveryService* pService = pRandom[nRandom];
		pRandom.erase( pRandom.begin() + nRandom );

		if ( pService->ResolveGnutella( FALSE ) )
		{
			++nSuccess;
			--nCount;
		}
	}

	return nSuccess;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices RequestRandomService

// Execute a random service (of any type) for any given protocol. Used to find more
// hosts (to connect to a network).

BOOL CDiscoveryServices::RequestRandomService(PROTOCOLID nProtocol)
{
	if ( CDiscoveryService* pService = GetRandomService( nProtocol ) )
	{
		switch ( pService->m_nType )
		{
		case CDiscoveryService::dsGnutella:
			return pService->ResolveGnutella( FALSE );

		case CDiscoveryService::dsServerMet:
			return RequestWebCache( FALSE, pService, wcmServerMet );

		case CDiscoveryService::dsDCHubList:
			return RequestWebCache( FALSE, pService, wcmDCHubList );

		default:
			return RequestWebCache( FALSE, pService, wcmHosts, nProtocol );
		}
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices GetRandomService

// Selects a random discovery service of any type for any given protocol. Called by
// RequestRandomService(), and used when finding more hosts (to connect to a network).

CDiscoveryService* CDiscoveryServices::GetRandomService(PROTOCOLID nProtocol)
{
	ASSUME_LOCK( Network.m_pSection );

	std::vector< CDiscoveryService* > pServices;
	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	// Loops through all services
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );

		switch ( nProtocol )
		{
		case PROTOCOL_G1:
			if ( ( pService->m_nType == CDiscoveryService::dsWebCache ) && ( pService->m_bGnutella1 ) &&
				( tNow > pService->m_nAccessPeriod + pService->m_tAccessed ) )
				pServices.push_back( pService );
			else if ( ( pService->m_nType == CDiscoveryService::dsGnutella ) && ( pService->m_nSubType == CDiscoveryService::dsGnutellaUDPHC ) &&
				tNow >= 300 + pService->m_tAccessed )
				pServices.push_back( pService );
			break;

		case PROTOCOL_G2:
			if ( ( pService->m_nType == CDiscoveryService::dsWebCache ) && ( pService->m_bGnutella2 ) &&
				( tNow > pService->m_nAccessPeriod + pService->m_tAccessed ) )
				pServices.push_back( pService );
			else if ( ( pService->m_nType == CDiscoveryService::dsGnutella ) && ( pService->m_nSubType == CDiscoveryService::dsGnutella2UDPKHL ) &&
				tNow >= 300 + pService->m_tAccessed )
				pServices.push_back( pService );
			break;

		case PROTOCOL_ED2K:
			if ( pService->m_nType == CDiscoveryService::dsServerMet  &&
				( tNow > pService->m_nAccessPeriod + pService->m_tAccessed ) )
				pServices.push_back( pService );
			break;

		case PROTOCOL_DC:
			if ( pService->m_nType == CDiscoveryService::dsDCHubList &&
				( tNow > pService->m_nAccessPeriod + pService->m_tAccessed ) )
				pServices.push_back( pService );
			break;

		default:
			;
		}
	}

	// Select a random service from the list of possible ones.
	if ( pServices.size() > 0 )	// If the list of possible ones isn't empty
	{
		// return a random service
		return pServices[ GetRandomNum< INT_PTR >( 0, (INT_PTR)pServices.size() - 1 ) ];
	}
	else							// else (No services available)
	{
		// return NULL to indicate none available
		return NULL;
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices select a random webcache (For updates, etc)

CDiscoveryService* CDiscoveryServices::GetRandomWebCache(PROTOCOLID nProtocol, BOOL bWorkingOnly, CDiscoveryService* pExclude, BOOL bForUpdate)
{
	ASSUME_LOCK( Network.m_pSection );

	// Select a random webcache (G1/G2 only)
	std::vector< CDiscoveryService* > pWebCaches;
	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CDiscoveryService* pService = m_pList.GetNext( pos );

		if ( pService->m_nType == CDiscoveryService::dsWebCache && pService != pExclude )
		{
			if ( ! bWorkingOnly || ( pService->m_nAccesses > 0 && pService->m_nFailures == 0 ) )
			{
				if ( tNow > pService->m_nAccessPeriod + pService->m_tAccessed )
				{
					if ( ! bForUpdate || tNow > pService->m_nUpdatePeriod + pService->m_tUpdated )
					{
						switch ( nProtocol )
						{
							case PROTOCOL_G1:
								if ( ( pService->m_nType == CDiscoveryService::dsWebCache ) && ( pService->m_bGnutella1 ) )
									pWebCaches.push_back( pService );
								break;
							case PROTOCOL_G2:
								if ( ( pService->m_nType == CDiscoveryService::dsWebCache ) && ( pService->m_bGnutella2 ) )
									pWebCaches.push_back( pService );
								break;
							default:
								assert( FALSE );
								return NULL;
						}
					}
				}
			}
		}
	}

	// If there are any available web caches
	if ( pWebCaches.size() > 0 )
	{
		// Select a random one
		return pWebCaches[ GetRandomNum< INT_PTR >( 0, (INT_PTR)pWebCaches.size() - 1 ) ];
	}
	else
	{
		// return null to indicate none available
		return NULL;
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices webcache request control

BOOL CDiscoveryServices::RequestWebCache(BOOL bForced, CDiscoveryService* pService, Mode nMode, PROTOCOLID nProtocol)
{
	assert( pService != NULL );
	if ( pService == NULL )
		return FALSE;

	Stop();

	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	uint32_t nHosts = 0;

	if ( nMode == wcmServerMet )
		nProtocol = PROTOCOL_ED2K;
	else if ( nMode == wcmDCHubList )
		nProtocol = PROTOCOL_DC;

	switch ( nProtocol )
	{
	case PROTOCOL_G1:
		nHosts = HostCache.Gnutella1.GetCount();
		assert( nMode != wcmServerMet && nMode != wcmDCHubList );
		break;

	case PROTOCOL_G2:
		nHosts = HostCache.Gnutella2.GetCount();
		assert( nMode != wcmServerMet && nMode != wcmDCHubList );
		break;

	case PROTOCOL_ED2K:
		nHosts = HostCache.eDonkey.GetCount();
		break;

	case PROTOCOL_DC:
		nHosts = HostCache.DC.GetCount();
		break;

	default:
		assert( FALSE );
		return FALSE;
	}

	if ( ! bForced && nHosts && ( tNow < pService->m_nAccessPeriod + pService->m_tAccessed ) )
		return FALSE;

	m_nWebCache	= nMode;

	switch ( nMode )
	{
	case wcmHosts:
	case wcmCaches:
	case wcmServerMet:
	case wcmDCHubList:
		m_pWebCache	= pService;
		theApp.Message( MSG_NOTICE, IDS_DISCOVERY_QUERY, (LPCTSTR)pService->m_sAddress );
		// Update the 'last queried' settings
		m_tQueried = tNow;
		m_nLastQueryProtocol = nProtocol;
		break;

	case wcmUpdate:
		m_pSubmit = GetRandomWebCache( nProtocol, TRUE, pService, FALSE );
		m_pWebCache	= pService;
		theApp.Message( MSG_NOTICE, IDS_DISCOVERY_UPDATING, (LPCTSTR)pService->m_sAddress );
		// Update the 'last updated' settings
		m_tUpdated = tNow;
		m_nLastUpdateProtocol = nProtocol;
		break;

	case wcmSubmit:
		m_pSubmit = pService;
		m_pWebCache = GetRandomWebCache( nProtocol, FALSE, pService, TRUE );
		if ( m_pWebCache == NULL )
				return FALSE;
		theApp.Message( MSG_NOTICE, IDS_DISCOVERY_SUBMIT, (LPCTSTR)pService->m_sAddress );
		// Update the 'last updated' settings
		m_tUpdated = tNow;
		m_nLastUpdateProtocol = nProtocol;
		break;

	default:
		assert( FALSE );
		return FALSE;
	}

	m_pRequest.Clear();

	return BeginThread( "Discovery" );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices thread run

void CDiscoveryServices::OnRun()
{
	if ( m_pRequest.IsPending() )
		return;

	BOOL bSuccess = TRUE;

	switch ( m_nWebCache )
	{
	case wcmHosts:
		bSuccess = RunWebCacheGet( FALSE );
		if ( bSuccess )
		{
			CRazaSingleLock pLock( &Network.m_pSection, FALSE );
			if ( pLock.Lock( 250 ) )
			{
				if ( m_bFirstTime || ( GetCount( CDiscoveryService::dsWebCache ) < Settings.Discovery.Lowpoint ) )
				{
					m_bFirstTime = FALSE;
					pLock.Unlock();

					bSuccess = RunWebCacheGet( TRUE );
				}
			}
		}
		break;

	case wcmCaches:
		bSuccess = RunWebCacheGet( TRUE );
		break;

	case wcmUpdate:
		bSuccess = RunWebCacheUpdate();
		break;

	case wcmSubmit:
		bSuccess = RunWebCacheUpdate();
		break;

	case wcmServerMet:
	case wcmDCHubList:
		bSuccess = RunWebCacheFile();
		break;
	}

	if ( ! bSuccess )
	{
		if ( m_nWebCache == wcmUpdate )
		{
			m_tUpdated = 0;
			m_nLastUpdateProtocol = PROTOCOL_NULL;
		}
		else
		{
			m_tQueried = 0;
			m_nLastQueryProtocol = PROTOCOL_NULL;
		}

		CRazaSingleLock pLock( &Network.m_pSection );
		if ( pLock.Lock( 250 ) && Check( m_pWebCache ) )
			m_pWebCache->OnFailure();
	}

	m_pRequest.Clear();
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute hosts request

BOOL CDiscoveryServices::RunWebCacheGet(BOOL bCaches)
{
	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( ! Check( m_pWebCache ) )
		return FALSE;

	m_pWebCache->OnAccess();
	m_pWebCache->OnGivenHosts();

	CString strURL;
	if ( bCaches )
		strURL = m_pWebCache->m_sAddress + _T("?get=1&urlfile=1");
	else
		strURL = m_pWebCache->m_sAddress + _T("?get=1&hostfile=1");

	//strURL += _T("&support=1");	// GWC network and status - todo : Use this parameter's output to check GWCs for self-network support relay.
	//strURL += _T("&info=1");		// Maintainer Info - todo : Use this parameter's output to add info (about the maintainer, etc.) into new columns inside the Discovery window.

	if ( m_nLastQueryProtocol == PROTOCOL_G2 )
	{
		strURL += _T("&net=gnutella2&ping=1&pv=4");
		strURL += _T("&client=")_T(VENDOR_CODE);	//Version number is combined with client parameter for spec2
		strURL += theApp.m_sVersion;
	}
	else
	{
		//gnutella assumed
		strURL += _T("&net=gnutella");	//Some gnutella GWCs that serve specification 1 will not serve right on host/url requests combined with the ping request.
		strURL += _T("&client=")_T(VENDOR_CODE)_T("&version=");	//Version parameter is spec1
		strURL += theApp.m_sVersion;
	}

	strURL += _T("&getleaves=1&getnetworks=1&getclusters=0&getvendors=1&getuptime=1");	//Specification 2.1 additions... (cluster output disabled, as clustering concept was vague)

	pLock.Unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return FALSE;

	CString strOutput = m_pRequest.GetResponseString();
	theApp.Message( MSG_DEBUG | MSG_FACILITY_INCOMING, _T( "[DiscoveryServices] Response:\n%s" ), (LPCTSTR)strOutput );

	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( ! Check( m_pWebCache ) )
		return FALSE;

	int32_t nHosts = 0, nCaches = 0;

	// Split answer to lines
	while ( strOutput.GetLength() )
	{
		CString strLine = strOutput.SpanExcluding( _T("\r\n") );
		strOutput = strOutput.Mid( strLine.GetLength() + 1 );
		strLine.Trim( _T("\r\n \t") );
		if ( strLine.IsEmpty() )
			continue;

		// Split line to parts
		std::vector< CString > oParts;
		for ( CString strTmp = strLine; ! strTmp.IsEmpty(); )
		{
			CString sPart = strTmp.SpanExcluding( _T("|") );
			strTmp = strTmp.Mid( sPart.GetLength() + 1 );
			oParts.push_back( sPart.Trim() );
		}

		if ( ! oParts[ 0 ].CompareNoCase( _T("h") ) )
		{
			// Hosts: "h|Host:Port|Age|Cluster|CurrentLeaves|VendorCode|Uptime|LeafLimit"
			if ( oParts.size() >= 3 )
			{
				// Get host and age fields
				uint32_t nAddress = INADDR_NONE;
				int32_t nPort = 0, nSeconds = 0;
				int32_t nPos = oParts[ 1 ].Find( _T(':') );
				if ( nPos > 6 &&
					( nAddress = inet_addr( CT2CA( (LPCTSTR)oParts[ 1 ].Left( nPos ) ) ) ) != INADDR_NONE &&
					_stscanf( oParts[ 1 ].Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 &&
					nPort > 0 && nPort < 65536 &&
					_stscanf( oParts[ 2 ], _T("%i"), &nSeconds ) == 1 )
				{
					nSeconds = max( min( nSeconds, 60 * 60 * 24 * 365 ), 0 );
					uint32_t tSeen	= tNow - nSeconds;

					// Skip cluster field

					// Get current leaves field
					uint32_t nCurrentLeaves = 0;
					if ( oParts.size() >= 5 && ! oParts[ 4 ].IsEmpty() )
					{
						int32_t nCurrentLeavesTmp;
						if ( _stscanf( oParts[ 4 ], _T("%i"), &nCurrentLeavesTmp ) == 1 &&
							nCurrentLeavesTmp >= 0 && nCurrentLeavesTmp < 2048 )
						{
							nCurrentLeaves = nCurrentLeavesTmp;
						}
						else
							// Bad current leaves format
							return FALSE;
					}

					// Get vendor field
					CVendorPtr pVendor = NULL;
					if ( oParts.size() >= 6 && ! oParts[ 5 ].IsEmpty() )
					{
						CString sVendor = oParts[ 5 ].Left( 4 );
						if ( Security.IsVendorBlocked( sVendor ) )
							// Invalid client
							return FALSE;
						pVendor = VendorCache.Lookup( sVendor );
					}

					// Get uptime field
					uint32_t tUptime = 0;
					if ( oParts.size() >= 7 && ! oParts[ 6 ].IsEmpty() )
					{
						int32_t tUptimeTmp;
						if ( _stscanf( oParts[ 6 ], _T("%i"), &tUptimeTmp ) == 1 &&
							tUptimeTmp > 60 && tUptimeTmp < 60 * 60 * 24 * 365 )
						{
							tUptime = tUptimeTmp;
						}
						else
							// Bad uptime format
							return FALSE;
					}

					// Get leaf limit field
					uint32_t nLeafLimit = 0;
					if ( oParts.size() >= 8 && ! oParts[ 7 ].IsEmpty() )
					{
						int32_t nLeafLimitTmp;
						if ( _stscanf( oParts[ 7 ], _T("%i"), &nLeafLimitTmp ) == 1 &&
							nLeafLimitTmp >= 0 && nLeafLimitTmp < 2048 )
						{
							nLeafLimit = nLeafLimitTmp;
						}
						else
							// Bad leaf limit format
							return FALSE;
					}

					if ( ( m_nLastQueryProtocol == PROTOCOL_G2 ) ?
						HostCache.Gnutella2.Add( (IN_ADDR*)&nAddress, (uint16_t)nPort, NULL,
							tSeen, ( pVendor ? (LPCTSTR)pVendor->m_sCode : NULL ),
							tUptime, nCurrentLeaves, nLeafLimit ) :
						HostCache.Gnutella1.Add( (IN_ADDR*)&nAddress, (uint16_t)nPort, NULL,
							tSeen, ( pVendor ? (LPCTSTR)pVendor->m_sCode : NULL ),
							tUptime,nCurrentLeaves, nLeafLimit ) )
					{
						m_pWebCache->OnHostAdd();
						nHosts++;
					}
				}
				else
					// Invalid format
					return FALSE;
			}
			else
				// Empty
				return FALSE;
		}
		else if ( ! oParts[ 0 ].CompareNoCase( _T("u") ) )
		{
			// URLs: "u|URL|Age"
			if ( oParts.size() >= 2 )
			{
				if ( _tcsnicmp( oParts[ 1 ], _T("http://"), 7 ) == 0 )
				{
					if ( Add( oParts[ 1 ], CDiscoveryService::dsWebCache, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
				else if ( ( _tcsnicmp( oParts[ 1 ], _PT( DSGnutellaUDPHC   ) ) == 0 && m_nLastQueryProtocol != PROTOCOL_G2 ) ||
						  ( _tcsnicmp( oParts[ 1 ], _PT( DSGnutella2UDPKHL ) ) == 0 && m_nLastQueryProtocol == PROTOCOL_G2 ) )
				{
					if ( Add( oParts[ 1 ], CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return FALSE;
		}
		else if ( ! oParts[ 0 ].CompareNoCase( _T("UHC") ) )
		{
			// UDP Host Cache URL (For Gnutella1 ONLY)
			if ( oParts.size() >= 2 )
			{
				if (  m_nLastQueryProtocol != PROTOCOL_G2 )
				{
					if ( Add( oParts[ 1 ], CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return FALSE;
		}
		else if ( ! oParts[ 0 ].CompareNoCase( _T("UKHL") ) )
		{
			// UDP Known Hub List URL (For Gnutella2 ONLY)
			if ( oParts.size() >= 2 )
			{
				if ( m_nLastQueryProtocol == PROTOCOL_G2 )
				{
					if ( Add( oParts[ 1 ], CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return FALSE;
		}
		else if ( ! oParts[ 0 ].CompareNoCase( _T("i") ) )
		{
			// Informational Response: "i|command|...."
			if ( oParts.size() >= 2 )
			{
				if ( ! oParts[ 1 ].CompareNoCase( _T("pong") ) )
				{
					// "i|pong|vendor x.x.x|networks"
					// pong v2 (Skulls-type PONG network extension usage)
					// Usage here: Used to check if cache supports requested network.
					if ( m_nLastQueryProtocol != PROTOCOL_G2 )
					{
						// Mystery pong received - possibly a hosted static web page
						theApp.Message( MSG_DEBUG, _T("[DiscoveryServices] Mystery pong received when no ping was given : %s"), (LPCTSTR)m_pWebCache->m_sAddress );
						return FALSE;
					}
					if ( oParts.size() >= 3 )
					{
						m_pWebCache->m_sPong = oParts[ 2 ];

						if ( oParts.size() >= 4 )
						{
							BOOL IsNetwork = FALSE;
							for ( int32_t i = 0 ; ; )
							{
								CString sNetwork = oParts[ 3 ].Tokenize( _T("-"), i );
								if ( i == -1 )
									break;
								if ( ( ! sNetwork.CompareNoCase( _T("gnutella2") ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
									 ( ! sNetwork.CompareNoCase( _T("gnutella") ) && m_nLastQueryProtocol != PROTOCOL_G2 ) )
								{
									IsNetwork = TRUE;
								}
							}
							if ( ! IsNetwork )
								return FALSE;
						}
					}
				}
				else if ( ! oParts[ 1 ].CompareNoCase( _T("access") ) )
				{
					// "i|access|..."
					if ( oParts.size() >= 4 &&
						! oParts[ 2 ].CompareNoCase( _T("period") ) )
					{
						// "i|access|period|access period"
						uint32_t nAccessPeriod;
						if ( _stscanf( oParts[ 3 ], _T("%lu"), &nAccessPeriod ) == 1 )
						{
							m_pWebCache->m_nAccessPeriod = nAccessPeriod;
						}
					}
				}
				else if ( ! oParts[ 1 ].CompareNoCase( _T("force") ) )
				{
					// "i|force|..."
					if ( oParts.size() >= 3 &&
						! oParts[ 2 ].CompareNoCase( _T("remove") ) )
					{
						// "i|force|remove"
						m_pWebCache->Remove();
						return FALSE;
					}
				}
				else if ( ! oParts[ 1 ].CompareNoCase( _T("update") ) )
				{
					// "i|update|..."
					if ( oParts.size() >= 4 &&
						! oParts[ 2 ].CompareNoCase( _T("warning") ) &&
						! oParts[ 3 ].CompareNoCase( _T("bad url") ) )
					{
						// "i|update|warning|bad url"
						m_pWebCache->Remove();
						return FALSE;
					}
				}
				else if ( ! oParts[ 1 ].CompareNoCase( _T("networks") ) )
				{
					// Beacon Cache type output
					// Used to check if cache supports requested network.
					if ( oParts.size() >= 3 )
					{
						BOOL IsNetwork = FALSE;
						for ( int32_t i = 2 ; i < oParts.size(); i++ )
						{
							if ( ( ! oParts[ i ].CompareNoCase( _T("gnutella2") ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
								 ( ! oParts[ i ].CompareNoCase( _T("gnutella") )  && m_nLastQueryProtocol != PROTOCOL_G2 ) )
							{
								IsNetwork = TRUE;
							}
						}
						if ( ! IsNetwork )
							return FALSE;
					}
				}
				else if ( ! oParts[ 1 ].CompareNoCase( _T("nets") ) )
				{
					// Skulls type output
					// Used to check if cache supports requested network.
					if ( oParts.size() >= 3 )
					{
						BOOL IsNetwork = FALSE;
						for ( int32_t i = 0 ; ; )
						{
							if ( i == -1 )
								break;
							CString sNetwork = oParts[ 2 ].Tokenize( _T("-"), i );
							if ( ( ! sNetwork.CompareNoCase( _T("gnutella2") ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
								 ( ! sNetwork.CompareNoCase( _T("gnutella") )  && m_nLastQueryProtocol != PROTOCOL_G2 ) )
							{
								IsNetwork = TRUE;
							}
						}
						if ( ! IsNetwork )
							return FALSE;
					}
				}
			}
		}
		else if ( _tcsnicmp( strLine, _T("PONG"), 4 ) == 0 )
		{
			// pong v1
			if ( m_nLastQueryProtocol != PROTOCOL_G2 )
			{
				//Mystery pong received - possibly a hosted static webpage.
				return FALSE;
			}
		}
		else if ( _tcsistr( strLine, _T("ERROR") ) != NULL )
		{
			if ( _tcsistr( strLine, _T("Something Failed") ) != NULL )
			{
				// Some Bazooka GWCs are bugged but ok.
			}
			else
			{
				// Misc error. (Often CGI limits error)
				return FALSE;
			}
		}
		else if ( HostCache.Gnutella1.Add( strLine ) )
		{
			// Plain IP, G1
			m_pWebCache->OnHostAdd();
			nHosts++;
			m_pWebCache->m_bGnutella2 = FALSE;
			m_pWebCache->m_bGnutella1 = TRUE;
		}
		else if ( Add( strLine.SpanExcluding( _T(" ") ), CDiscoveryService::dsWebCache, PROTOCOL_G1 ) )
		{
			// Plain URL, G1
			m_pWebCache->OnURLAdd();
			nCaches++;
			m_pWebCache->m_bGnutella2 = FALSE;
			m_pWebCache->m_bGnutella1 = TRUE;
		}
		else
			return FALSE;
	}

	if ( nCaches )
		m_bFirstTime = FALSE;

	if ( nHosts || nCaches )
	{
		theApp.Message( MSG_DEBUG, _T( "[DiscoveryServices] Retrived %d hosts, %d caches." ), nHosts, nCaches );

		m_pWebCache->OnSuccess();
		return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute update request

BOOL CDiscoveryServices::RunWebCacheUpdate()
{
	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( ! Check( m_pWebCache, CDiscoveryService::dsWebCache ) )
		return FALSE;

	m_pWebCache->OnAccess();

	CString strURL;
	if ( m_nWebCache == wcmUpdate )
	{
		if ( ! Network.IsListening() ) return TRUE;

		strURL.Format( _T("%s?ip=%s:%hu&x.leaves=%u&uptime=%u&x.max=%u"),
			(LPCTSTR)m_pWebCache->m_sAddress,
			(LPCTSTR)CString( inet_ntoa( Network.m_pHost.sin_addr ) ),
			htons( Network.m_pHost.sin_port ),
			Neighbours.GetCount( PROTOCOL_ANY, -1, ntLeaf ),
			Network.GetStableTime(),
			(m_nLastUpdateProtocol == PROTOCOL_G2) ? Settings.Gnutella2.NumLeafs : Settings.Gnutella1.NumLeafs );
	}

	if ( m_pSubmit != NULL && Check( m_pSubmit, CDiscoveryService::dsWebCache ) )
	{
		if ( strURL.IsEmpty() )
		{
			strURL.Format( _T("%s?url="), (LPCTSTR)m_pWebCache->m_sAddress );
		}
		else
		{
			strURL += _T("&url=");
		}

		CString strSubmit( m_pSubmit->m_sAddress );

		for ( int32_t nSubmit = 0 ; nSubmit < strSubmit.GetLength() ; nSubmit ++ )
		{
			if ( (uint16_t)strSubmit.GetAt( nSubmit ) > 127 )
			{
				strSubmit = strSubmit.Left( nSubmit );
				break;
			}
		}

		strURL += URLEncode( strSubmit );
	}

	strURL += _T("&update=1");	//Spec2 'update' parameter required...
	if ( m_nLastUpdateProtocol == PROTOCOL_G2 )
	{
		strURL += _T("&net=gnutella2");
		strURL += _T("&client=")_T(VENDOR_CODE);	//Version number is combined with client parameter for spec2
		strURL += theApp.m_sVersion;
	}
	else
	{
		//gnutella assumed
		strURL += _T("&net=gnutella");	//Some gnutella GWCs that serve specification 1 will not serve right on host/url requests combined with the ping request.
		strURL += _T("&client=")_T(VENDOR_CODE)_T("&version=");	//Version parameter is spec1
		strURL += theApp.m_sVersion;
	}

	pLock.Unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return FALSE;

	CString strOutput = m_pRequest.GetResponseString();
	theApp.Message( MSG_DEBUG | MSG_FACILITY_INCOMING, _T( "[DiscoveryServices] Response:\n%s" ), (LPCTSTR)strOutput );

	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( ! Check( m_pWebCache, CDiscoveryService::dsWebCache ) )
		return FALSE;

	// Split answer to lines
	while ( strOutput.GetLength() )
	{
		CString strLine = strOutput.SpanExcluding( _T("\r\n") );
		strOutput = strOutput.Mid( strLine.GetLength() + 1 );
		strLine.Trim( _T("\r\n \t") );
		if ( strLine.IsEmpty() )
			continue;

		if ( _tcsstr( strLine, _T("OK") ) != NULL )
		{
			m_pWebCache->m_tUpdated = tNow;
			m_pWebCache->m_nUpdates++;
			m_pWebCache->OnSuccess();
			return TRUE;
		}
		else if ( _tcsistr( strLine, _T("i|warning|client|early") ) != NULL || _tcsistr( strLine, _T("i|warning|You came back too early") ) != NULL || _tcsistr( strLine, _T("WARNING: You came back too early") ) != NULL )
		{
			// Did we flood a gwc? It's always nice to know. :)
			return FALSE;
		}
		else if ( _tcsistr( strLine, _T("ERROR") ) != NULL )
		{
			if ( _tcsistr( strLine, _T("ERROR: Client returned too early") ) != NULL )
			{
				// GhostWhiteCrab type flood warning.
			}
			// else Misc error. (Often CGI limits error)
			return FALSE;
		}
		else if ( _tcsnicmp( strLine, _T("i|access|period|"), 16 ) == 0 )
		{
			uint32_t nAccessPeriod;
			if ( _stscanf( (LPCTSTR)strLine + 16, _T("%lu"), &nAccessPeriod ) == 1 )
			{
				m_pWebCache->m_nAccessPeriod = nAccessPeriod;
			}
		}
		else if ( _tcsnicmp( strLine, _T("i|update|period|"), 16 ) == 0 )
		{
			uint32_t nUpdatePeriod;
			if ( _stscanf( (LPCTSTR)strLine + 16, _T("%lu"), &nUpdatePeriod ) == 1 )
			{
				m_pWebCache->m_nUpdatePeriod = nUpdatePeriod;
			}
		}
		else if ( strLine == _T("i|force|remove") )
		{
			m_pWebCache->Remove();
			return FALSE;
		}
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices HTTP request

BOOL CDiscoveryServices::SendWebCacheRequest(const CString& strURL)
{
	if ( ! m_pRequest.SetURL( strURL ) )
		return FALSE;

	theApp.Message( MSG_DEBUG | MSG_FACILITY_OUTGOING, _T( "[DiscoveryServices] Request: %s" ), (LPCTSTR)strURL );

	bool bSuccess = m_pRequest.Execute( false );

	theApp.Message( MSG_DEBUG | MSG_FACILITY_INCOMING, _T( "[DiscoveryServices] Request status: %d %s" ), m_pRequest.GetStatusCode(), (LPCTSTR)m_pRequest.GetStatusString() );

	return ( bSuccess ? TRUE : FALSE );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute server.met request

BOOL CDiscoveryServices::RunWebCacheFile()
{
	CRazaSingleLock pLock( &Network.m_pSection, FALSE );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	CDiscoveryService::Type nType;
	switch ( m_nWebCache )
	{
	case wcmServerMet:
		nType = CDiscoveryService::dsServerMet;
		break;

	case wcmDCHubList:
		nType = CDiscoveryService::dsDCHubList;
		break;

	default:
		return FALSE;
	}

	if ( ! Check( m_pWebCache, nType ) )
		return FALSE;

	m_pWebCache->OnAccess();
	m_pWebCache->OnGivenHosts();

	CString strURL = m_pWebCache->m_sAddress;

	pLock.Unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return FALSE;

	const CBuffer* pBuffer = m_pRequest.GetResponseBuffer();

	CMemFile pFile;
	pFile.Write( pBuffer->m_pBuffer, pBuffer->m_nLength );
	pFile.Seek( 0, CFile::begin );

	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	if ( ! Check( m_pWebCache, nType ) )
		return FALSE;

	int32_t nHosts;
	switch ( m_nWebCache )
	{
	case wcmServerMet:
		nHosts = HostCache.ImportMET( &pFile );
		break;

	case wcmDCHubList:
		nHosts = HostCache.ImportHubList( &pFile );
		break;

	default:
		return FALSE;
	}

	if ( ! nHosts )
		return FALSE;

	theApp.Message( MSG_DEBUG, _T( "[DiscoveryServices] Retrived %d hosts." ), nHosts );

	HostCache.Save();
	m_pWebCache->OnHostAdd( nHosts );
	m_pWebCache->OnSuccess();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices query

BOOL CDiscoveryServices::Query(CDiscoveryService* pService, Mode nMode)
{
	// Note: This is used by CDiscoveryWnd only

	switch ( pService->m_nType )
	{
	case CDiscoveryService::dsGnutella:
		return pService->ResolveGnutella( TRUE );

	case CDiscoveryService::dsWebCache:
		return RequestWebCache( TRUE, pService, nMode, pService->m_bGnutella2 ? PROTOCOL_G2 : PROTOCOL_G1 );

	case CDiscoveryService::dsServerMet:
		return RequestWebCache( TRUE, pService, CDiscoveryServices::wcmServerMet );

	case CDiscoveryService::dsDCHubList:
		return RequestWebCache( TRUE, pService, CDiscoveryServices::wcmDCHubList );

	default:
		return FALSE;
	}
}

void CDiscoveryServices::OnResolve(PROTOCOLID nProtocol, LPCTSTR szAddress, const IN_ADDR* pAddress, uint16_t nPort)
{
	// code to invoke UDPHC/UDPKHL Sender.
	if ( nProtocol == PROTOCOL_G1 || nProtocol == PROTOCOL_G2 )
	{
		CString strAddress( ( nProtocol == PROTOCOL_G1 ) ? _T( DSGnutellaUDPHC ) : _T( DSGnutella2UDPKHL ) );
		strAddress += szAddress;

		CRazaSingleLock pLock( &Network.m_pSection, TRUE );

		CDiscoveryService* pService = GetByAddress( strAddress );
		if ( pService == NULL )
		{
			strAddress.AppendFormat( _T(":%u"), nPort );
			pService = GetByAddress( strAddress );
		}

		if ( pAddress )
		{
			if ( pService != NULL )
			{
				pService->m_pAddress = *pAddress;
				pService->m_nPort = nPort;
			}

			if (nProtocol == PROTOCOL_G1 )
			{
				if ( CG1Packet* pPing = CG1Packet::New( G1_PACKET_PING, 1, Hashes::Guid( MyProfile.oGUID ) ) )
				{
					CGGEPBlock pBlock;
					if ( CGGEPItem* pItem = pBlock.Add( GGEP_HEADER_SUPPORT_CACHE_PONGS ) )
					{
						pItem->WriteByte( Neighbours.IsG1Ultrapeer() ? GGEP_SCP_ULTRAPEER : GGEP_SCP_LEAF );
					}
					pBlock.Write( pPing );
					Datagrams.Send( pAddress, nPort, pPing, TRUE, NULL, FALSE );
				}
			}
			else
			{
				if ( CG2Packet* pKHLR = CG2Packet::New( G2_PACKET_KHL_REQ ) )
				{
					Datagrams.Send( pAddress, nPort, pKHLR, TRUE, NULL, FALSE );
				}
			}
		}
		else
		{
			if ( pService != NULL )
			{
				pService->OnFailure();
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService construction

CDiscoveryService::CDiscoveryService(Type nType, LPCTSTR pszAddress) :
	m_nType			( nType ),
	m_sAddress		( pszAddress ? pszAddress : _T("") ),
	m_bGnutella2	( FALSE ),
	m_bGnutella1	( FALSE ),
	m_tCreated		( static_cast< uint32_t >( time( NULL ) ) ),
	m_tAccessed		( 0 ),
	m_nAccesses		( 0 ),
	m_tUpdated		( 0 ),
	m_nUpdates		( 0 ),
	m_nHosts		( 0 ),
	m_nTotalHosts	( 0 ),
	m_nURLs			( 0 ),
	m_nTotalURLs	( 0 ),
	m_nFailures		( 0 ),
	m_nAccessPeriod	( Settings.Discovery.AccessPeriod ),
	m_nUpdatePeriod	( Settings.Discovery.DefaultUpdate ),
	m_nSubType		( dsOldBootStrap ),
	m_pAddress		(),
	m_nPort			( 0 )
{
}

CDiscoveryService::~CDiscoveryService()
{
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService remove

void CDiscoveryService::Remove(BOOL bCheck)
{
	DiscoveryServices.Remove( this, bCheck );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService resolve a gnutella node

BOOL CDiscoveryService::ResolveGnutella(BOOL bForced)
{
	if ( ! Network.Connect( FALSE ) )
		return FALSE;

	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( ! bForced && tNow < 300 + m_tAccessed )
		return FALSE;

	CString strHost	= m_sAddress;
	int32_t nSkip = 0;
	int32_t nPort = 0;
	OnGivenHosts();

	// Check it has a valid protocol
	if ( _tcsnicmp( strHost, _PT( DSGnutellaTCP ) ) == 0 )
	{
		m_nSubType = dsGnutellaTCP;
		nSkip = 15;
		m_bGnutella1 = TRUE;
		m_bGnutella2 = FALSE;
		nPort = protocolPorts[ PROTOCOL_G1 ];
	}
	else if ( _tcsnicmp( strHost, _PT( DSGnutella2TCP ) ) == 0 )
	{
		m_nSubType = dsGnutella2TCP;
		nSkip = 15;
		m_bGnutella1 = FALSE;
		m_bGnutella2 = TRUE;
		nPort = protocolPorts[ PROTOCOL_G2 ];
	}
	else if ( _tcsnicmp( strHost, _PT( DSGnutellaUDPHC ) ) == 0 )
	{
		m_nSubType = dsGnutellaUDPHC;
		nSkip = 4;
		m_bGnutella1 = TRUE;
		m_bGnutella2 = FALSE;
		nPort = 9999;
	}
	else if ( _tcsnicmp( strHost, _PT( DSGnutella2UDPKHL ) ) == 0 )
	{
		m_nSubType = dsGnutella2UDPKHL;
		nSkip = 5;
		m_bGnutella1 = FALSE;
		m_bGnutella2 = TRUE;
		nPort = protocolPorts[ PROTOCOL_G2 ];
	}

	if (m_nSubType == dsOldBootStrap)
	{
		int32_t nPos = strHost.Find( ':' );
		if ( nPos >= 0 && _stscanf( strHost.Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 )
			strHost = strHost.Left( nPos );

		if ( Network.AsyncResolve( strHost, (uint16_t)nPort, PROTOCOL_G1, RESOLVE_ONLY ) )
		{
			OnSuccess();
			return TRUE;
		}
	}
	else if (m_nSubType == dsGnutellaTCP)
	{
		strHost = strHost.Mid( nSkip );
		int32_t nPos		= strHost.Find( ':');
		if ( nPos >= 0 && _stscanf( strHost.Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 )
			strHost = strHost.Left( nPos );

		if ( Network.AsyncResolve( strHost, (uint16_t)nPort, PROTOCOL_G1, RESOLVE_CONNECT_ULTRAPEER ) )
		{
			OnAccess();
			return TRUE;
		}
	}
	else if (m_nSubType == dsGnutella2TCP)
	{
		strHost = strHost.Mid( nSkip );
		int32_t nPos		= strHost.Find( ':');
		if ( nPos >= 0 && _stscanf( strHost.Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 )
			strHost = strHost.Left( nPos );

		if ( Network.AsyncResolve( strHost, (uint16_t)nPort, PROTOCOL_G2, RESOLVE_CONNECT_ULTRAPEER ) )
		{
			OnAccess();
			return TRUE;
		}
	}
	else if (m_nSubType == dsGnutellaUDPHC)
	{
		strHost = strHost.Mid( nSkip );
		int32_t nPos		= strHost.Find( ':');
		if ( nPos >= 0 && _stscanf( strHost.Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 )
			strHost = strHost.Left( nPos );

		if ( Network.AsyncResolve( strHost, (uint16_t)nPort, PROTOCOL_G1, RESOLVE_DISCOVERY ) )
		{
			OnAccess();
			return TRUE;
		}
	}
	else if (m_nSubType == dsGnutella2UDPKHL)
	{
		strHost = strHost.Mid( nSkip );
		int32_t nPos		= strHost.Find( ':');
		if ( nPos >= 0 && _stscanf( strHost.Mid( nPos + 1 ), _T("%i"), &nPort ) == 1 )
			strHost = strHost.Left( nPos );

		if ( Network.AsyncResolve( strHost, (uint16_t)nPort, PROTOCOL_G2, RESOLVE_DISCOVERY ) )
		{
			OnAccess();
			return TRUE;
		}
	}

	OnFailure();

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService events

void CDiscoveryService::OnAccess()
{
	m_tAccessed = static_cast< uint32_t >( time( NULL ) );
	m_nAccesses ++;
}

void CDiscoveryService::OnGivenHosts()
{
	//Resetting Per-Request Statistics
	m_nHosts = 0;	//Shareaza should reset host count stats every time a cache is called.
	m_nURLs = 0;	//Shareaza should reset URL count stats every time a cache is called.
}

void CDiscoveryService::OnHostAdd(int32_t nCount)
{
	//Host count tracking...
	m_nHosts += nCount;
	m_nTotalHosts += nCount;
	m_nFailures = 0;
}

void CDiscoveryService::OnCopyGiven()
{
	//Used specifically for UDP bootstrap host count,,,
	m_nTotalHosts += m_nHosts;
}

void CDiscoveryService::OnURLAdd(int32_t nCount)
{
	//URL count tracking...
	m_nURLs += nCount;
	m_nTotalURLs += nCount;
}

void CDiscoveryService::OnSuccess()
{
	m_nFailures = 0;

	if ( m_nType == CDiscoveryService::dsWebCache ||
		 m_nType == CDiscoveryService::dsServerMet ||
		 m_nType == CDiscoveryService::dsDCHubList )
	{
		theApp.Message( MSG_INFO, IDS_DISCOVERY_WEB_SUCCESS, (LPCTSTR)m_sAddress );
	}
}

void CDiscoveryService::OnFailure()
{
	m_nFailures++;

	theApp.Message( MSG_ERROR, IDS_DISCOVERY_FAILED, (LPCTSTR)m_sAddress, m_nFailures );

	if ( m_nFailures >= Settings.Discovery.FailureLimit )
	{
		theApp.Message( MSG_ERROR, IDS_DISCOVERY_FAIL_REMOVE, (LPCTSTR)m_sAddress, m_nFailures );
		Remove();
	}
}


//////////////////////////////////////////////////////////////////////
// Discovery services XML persistence

void CDiscoveryService::ToXML(tinyxml2::XMLElement* pNode) const
{
	(pNode)->SetAttribute( "type", (int32_t)m_nType );
	{ std::string strVal = Conv::Utf8( m_sAddress ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };
	(pNode)->SetAttribute( "gnutella1", m_bGnutella1 != FALSE );
	(pNode)->SetAttribute( "gnutella2", m_bGnutella2 != FALSE );
	(pNode)->SetAttribute( "created", (uint32_t)m_tCreated );
	(pNode)->SetAttribute( "accessed", (uint32_t)m_tAccessed );
	(pNode)->SetAttribute( "accesses", (uint32_t)m_nAccesses );
	(pNode)->SetAttribute( "updated", (uint32_t)m_tUpdated );
	(pNode)->SetAttribute( "updates", (uint32_t)m_nUpdates );
	(pNode)->SetAttribute( "failures", (uint32_t)m_nFailures );
	(pNode)->SetAttribute( "hosts", (uint32_t)m_nHosts );
	(pNode)->SetAttribute( "totalHosts", (uint32_t)m_nTotalHosts );
	(pNode)->SetAttribute( "urls", (uint32_t)m_nURLs );
	(pNode)->SetAttribute( "totalUrls", (uint32_t)m_nTotalURLs );
	(pNode)->SetAttribute( "accessPeriod", (uint32_t)m_nAccessPeriod );
	(pNode)->SetAttribute( "updatePeriod", (uint32_t)m_nUpdatePeriod );
	(pNode)->SetAttribute( "subType", (int32_t)m_nSubType );
	{ std::string strVal = Conv::Utf8( m_sPong ); if ( !strVal.empty() ) (pNode)->SetAttribute( "pong", strVal.c_str() ); };
}

void CDiscoveryService::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return;

	m_nType = (Type)(int32_t)(pNode)->IntAttribute( "type", (int32_t)dsNull );
	m_sAddress = Conv::Wide( (pNode)->Attribute( "address" ) );
	m_bGnutella1 = (pNode)->BoolAttribute( "gnutella1", false ) ? TRUE : FALSE;
	m_bGnutella2 = (pNode)->BoolAttribute( "gnutella2", false ) ? TRUE : FALSE;
	m_tCreated = (uint32_t)(pNode)->UnsignedAttribute( "created" );
	m_tAccessed = (uint32_t)(pNode)->UnsignedAttribute( "accessed" );
	m_nAccesses = (uint32_t)(pNode)->UnsignedAttribute( "accesses" );
	m_tUpdated = (uint32_t)(pNode)->UnsignedAttribute( "updated" );
	m_nUpdates = (uint32_t)(pNode)->UnsignedAttribute( "updates" );
	m_nFailures = (uint32_t)(pNode)->UnsignedAttribute( "failures" );
	m_nHosts = (uint32_t)(pNode)->UnsignedAttribute( "hosts" );
	m_nTotalHosts = (uint32_t)(pNode)->UnsignedAttribute( "totalHosts" );
	m_nURLs = (uint32_t)(pNode)->UnsignedAttribute( "urls" );
	m_nTotalURLs = (uint32_t)(pNode)->UnsignedAttribute( "totalUrls" );
	m_nAccessPeriod = (uint32_t)(pNode)->UnsignedAttribute( "accessPeriod" );
	m_nUpdatePeriod = (uint32_t)(pNode)->UnsignedAttribute( "updatePeriod" );
	m_nSubType = (SubType)(int32_t)(pNode)->IntAttribute( "subType", (int32_t)dsOldBootStrap );
	m_sPong = Conv::Wide( (pNode)->Attribute( "pong" ) );

	// Check it has a valid protocol
	if ( _tcsnicmp( m_sAddress, _PT( DSGnutellaTCP ) ) == 0 )
	{
		m_bGnutella1 = TRUE;
		m_bGnutella2 = FALSE;
		m_nSubType = dsGnutellaTCP;
	}
	else if ( _tcsnicmp( m_sAddress, _PT( DSGnutella2TCP ) ) == 0 )
	{
		m_bGnutella1 = FALSE;
		m_bGnutella2 = TRUE;
		m_nSubType = dsGnutella2TCP;
	}
	else if ( _tcsnicmp( m_sAddress, _PT( DSGnutellaUDPHC ) ) == 0 )
	{
		m_bGnutella1 = TRUE;
		m_bGnutella2 = FALSE;
		m_nSubType = dsGnutellaUDPHC;
	}
	else if ( _tcsnicmp( m_sAddress, _PT( DSGnutella2UDPKHL ) ) == 0 )
	{
		m_bGnutella1 = FALSE;
		m_bGnutella2 = TRUE;
		m_nSubType = dsGnutella2UDPKHL;
	}
}

void CDiscoveryServices::ToXML(tinyxml2::XMLElement* pNode)
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
		m_pList.GetNext( pos )->ToXML( (pNode)->InsertNewChildElement( "service" ) );
}

bool CDiscoveryServices::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || strcmp( pNode->Name(), "discovery" ) != 0 )
		return false;

	ASSUME_LOCK( Network.m_pSection );

	Clear();

	for ( const tinyxml2::XMLElement* pServiceElem = pNode->FirstChildElement( "service" ) ;
		pServiceElem != NULL ; pServiceElem = pServiceElem->NextSiblingElement( "service" ) )
	{
		auto_ptr< CDiscoveryService > pService( new CDiscoveryService() );
		pService->FromXML( pServiceElem );
		m_pList.push_back( pService.release() );
	}

	return true;
}
