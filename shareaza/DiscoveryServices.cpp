#include "StdAfx.h"
#include "XML.h"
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
	m_pWebCache		( nullptr ),
	m_nWebCache		( wcmHosts ),
	m_pSubmit		( nullptr ),
	m_nLastQueryProtocol ( PROTOCOL_NULL ),
	m_tUpdated		( 0 ),
	m_nLastUpdateProtocol ( PROTOCOL_NULL ),
	m_bFirstTime	( true ),
	m_tExecute		( 0 ),
	m_tQueried		( 0 )
{
}

CDiscoveryServices::~CDiscoveryServices()
{
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices list access

bool CDiscoveryServices::Check(const CDiscoveryService* pService, CDiscoveryService::Type nType) const
{
	return pService && ( std::find( m_pList.begin(), m_pList.end(), const_cast< CDiscoveryService* >( pService ) ) != m_pList.end() ) &&
		( ( nType == CDiscoveryService::dsNull ) || ( pService->m_nType == nType ) );
}

uint32_t CDiscoveryServices::GetCount(CDiscoveryService::Type nType, PROTOCOLID nProtocol) const
{
	uint32_t nCount = 0;
	for ( CDiscoveryService* ptr : m_pList )
	{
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

bool CDiscoveryServices::Add(const wchar_t* pszAddress, CDiscoveryService::Type nType, PROTOCOLID nProtocol)
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	std::wstring strAddress( pszAddress );

	// Trim any excess whitespace.
	// Trim garbage on the end- sometimes you get "//", "./", "./." etc. (Bad caches)
	bool bEndSlash = strAddress[  strAddress.length() - 1  ] == '/';
	strAddress.erase( 0, strAddress.find_first_not_of( L" \t\r\n" ) );
	strAddress.erase( strAddress.find_last_not_of( L" \t\r\n" ) + 1 );
	strAddress.erase( strAddress.find_last_not_of( L"./" ) + 1 );

	if ( bEndSlash ) strAddress += L"/";

	if ( strAddress.length() < 8 )
		// Reject impossibly short services
		return false;

	if ( GetByAddress( strAddress.c_str() ) != nullptr )
		// Already in list
		return true;

	CDiscoveryService* pService = nullptr;

	switch ( nType )
	{
	case CDiscoveryService::dsWebCache:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress.c_str() );
		break;

	case CDiscoveryService::dsServerMet:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress.c_str() );
		break;

	case CDiscoveryService::dsDCHubList:
		if ( CheckWebCacheValid( pszAddress ) )
			pService = new CDiscoveryService( nType, strAddress.c_str() );
		break;

	case CDiscoveryService::dsGnutella:
		if ( CheckWebCacheValid( pszAddress ) )
		{
			pService = new CDiscoveryService( nType, strAddress.c_str() );

			if ( RazaStrNICmp( strAddress.c_str(), DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 )
			{
				nProtocol = PROTOCOL_G1;
				pService->m_nSubType = CDiscoveryService::dsGnutellaTCP;
			}
			else if ( RazaStrNICmp( strAddress.c_str(), DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
			{
				nProtocol = PROTOCOL_G2;
				pService->m_nSubType = CDiscoveryService::dsGnutella2TCP;
			}
			else if ( RazaStrNICmp( strAddress.c_str(), DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) )  == 0 )
			{
				nProtocol = PROTOCOL_G1;
				pService->m_nSubType = CDiscoveryService::dsGnutellaUDPHC;
			}
			else if ( RazaStrNICmp( strAddress.c_str(), DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) )  == 0 )
			{
				nProtocol = PROTOCOL_G2;
				pService->m_nSubType = CDiscoveryService::dsGnutella2UDPKHL;
			}
		}
		break;

	case CDiscoveryService::dsBlocked:
		pService = new CDiscoveryService( nType, strAddress.c_str() );
		for ( CDiscoveryService* pItem : m_pList )
		{
			if ( StrIStr( pItem->m_sAddress.c_str(), strAddress.c_str() ) != nullptr )
			{
				if ( pItem->m_nType != CDiscoveryService::dsBlocked )
				{
					pItem->m_nType = CDiscoveryService::dsBlocked;
					delete pService;
					return false;
				}
			}
		}
		break;

	case CDiscoveryService::dsNull:
		assert( nType != CDiscoveryService::dsNull );
		break;
	}

	if ( pService == nullptr )
		return false;

	// Set the appropriate protocol flags
	switch( nProtocol )
	{
	case PROTOCOL_ED2K:
	case PROTOCOL_DC:
		pService->m_bGnutella2 = false;
		pService->m_bGnutella1 = false;
		break;
	case PROTOCOL_G2:
		pService->m_bGnutella2 = true;
		pService->m_bGnutella1 = false;
		break;
	case PROTOCOL_G1:
		pService->m_bGnutella2 = false;
		pService->m_bGnutella1 = true;
		break;
	default:
		pService->m_bGnutella2 = true;
		pService->m_bGnutella1 = true;
		break;
	}

	return Add( pService );
}

bool CDiscoveryServices::Add(CDiscoveryService* pService)
{
	if ( pService == nullptr )
		// Can't add a null
		return false;

	// If it's a webcache with no protocols set, assume it's for both.
	if ( ( pService->m_bGnutella2 == false ) &&
		 ( pService->m_bGnutella1 == false ) &&
		 ( pService->m_nType == CDiscoveryService::dsWebCache ) )
	{
		pService->m_bGnutella2 = true;
		pService->m_bGnutella1 = true;
	}

	std::lock_guard< decltype(Network.m_pSection) > pLock( Network.m_pSection );

	// Stop if we already have enough caches
	if ( ( pService->m_bGnutella2 && ( GetCount( pService->m_nType, PROTOCOL_G2 ) >= Settings.Discovery.CacheCount ) ) ||
		 ( pService->m_bGnutella1 && ( GetCount( pService->m_nType, PROTOCOL_G1 ) >= Settings.Discovery.CacheCount ) ) )
	{
		// Check if the service is already in the list.
		if ( std::find( m_pList.begin(), m_pList.end(), pService ) == m_pList.end() )
		{
			// It's a new service, but we don't want more. We should delete it.
			delete pService;
			return false;
		}
		else
		{
			// We already had this service on the list. Do nothing.
			return true;
		}
	}

	// Add the service to the list if it's not there already
	if ( std::find( m_pList.begin(), m_pList.end(), pService ) == m_pList.end() )
	{
		m_pList.push_back( pService );
		MergeURLs();
	}

	return true;
}

void CDiscoveryServices::Remove(CDiscoveryService* pService, bool bCheck)
{
	auto itFound = std::find( m_pList.begin(), m_pList.end(), pService );
	if ( itFound != m_pList.end() ) m_pList.erase( itFound );
	delete pService;

	if ( bCheck )
		CheckMinimumServices();
}

bool CDiscoveryServices::CheckWebCacheValid(const wchar_t* pszAddress)
{
	// Check it's long enough
	if ( wcslen( pszAddress ) < 12 )
		return false;

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	// Check it's not blocked
	for ( CDiscoveryService* pService : m_pList )
	{
		
		if ( pService->m_nType == CDiscoveryService::dsBlocked )
		{
			if ( StrIStr( pszAddress, pService->m_sAddress.c_str() ) != nullptr )
				return false;
		}
	}

	// Check it has a valid protocol
	if (	  RazaStrNICmp( pszAddress, L"http://", 7 ) == 0 )
		pszAddress += 7;
	else if ( RazaStrNICmp( pszAddress, L"https://", 8 ) == 0 )
		pszAddress += 8;
	else if ( RazaStrNICmp( pszAddress, DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 )
		return true;
	else if ( RazaStrNICmp( pszAddress, DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
		return true;
	else if ( RazaStrNICmp( pszAddress, DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 )
		return true;
	else if ( RazaStrNICmp( pszAddress, DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 )
		return true;
	else
		return false;

	// Scan through, make sure there are some '.' in there.
	pszAddress = wcschr( pszAddress, '.' );
	if ( pszAddress == nullptr ) return false;

	// And check we have a '/' as well
	pszAddress = wcschr( pszAddress, '/' );
	if ( pszAddress == nullptr ) return false;

	// Probably okay
	return true;
}

bool CDiscoveryServices::CheckMinimumServices()
{
	// Add the default services if we don't have enough
	if ( ! EnoughServices() )
	{
		AddDefaults();
		return false;
	}

	return true;
}

//DWORD CDiscoveryServices::MetQueried() const
//{
//}

uint32_t CDiscoveryServices::LastExecute() const
{
	return m_tExecute;
}

CDiscoveryService* CDiscoveryServices::GetByAddress(const wchar_t* pszAddress) const
{
	for ( CDiscoveryService* pService : m_pList )
	{
		
		int32_t nLen = pService->m_sAddress.length();
		if ( nLen > 45 )
		{
			// If it's a long webcache address, ignore the last few characters when checking
			if ( RazaStrNICmp( pService->m_sAddress.c_str(), pszAddress, nLen - 2 ) == 0 )
				return pService;
		}
		else
		{
			if ( RazaStrICmp( pService->m_sAddress.c_str(), pszAddress ) == 0 )
				return pService;
		}
	}

	return nullptr;
}

CDiscoveryService* CDiscoveryServices::GetByAddress(const in_addr* pAddress, uint16_t nPort, CDiscoveryService::SubType nSubType)
{
	for ( CDiscoveryService* pService : m_pList )
	{
		
			if ( pService->m_nSubType == nSubType && pService->m_pAddress.s_addr == pAddress->s_addr &&
				pService->m_nPort == nPort )
				return pService;
	}

	return nullptr;
}

void CDiscoveryServices::Clear()
{
	// 先停止请求线程（不持 Network.m_pSection），再以有界等待清理列表，
	// 避免退出阶段网络线程持锁时主线程永久阻塞。
	Stop();

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds( 2000 ) ) )
		return;

	for ( CDiscoveryService* pService : m_pList )
		delete pService;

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

bool CDiscoveryServices::Load()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Discovery.dat";

	if ( RazaPathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strFile );
		if ( pDoc != nullptr )
		{
			try
			{
				std::lock_guard< decltype(Network.m_pSection) > pLock( Network.m_pSection );
				FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			}
			delete pDoc;
		pDoc = nullptr;
		}
	}

	// Check we have the minimum number of services (in case of file corruption, etc)
	if ( ! EnoughServices() )
	{
		AddDefaults();	// Re-add the default list
		Save();			// And save it
	}

	return true;
}

bool CDiscoveryServices::Save()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Discovery.dat";

	tinyxml2::XMLDocument oDoc;
	oDoc.Clear();
	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "discovery" );
	oDoc.InsertEndChild( pRoot );

	try
	{
		// 退出阶段网络线程可能短暂持有 m_pSection；有界等待避免主线程保存时死锁。
		std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
		if ( pLock.try_lock_for( std::chrono::milliseconds( 2000 ) ) )
			ToXML( pRoot );
	}
	catch ( const CRazaException& )
	{
		return false;
	}

	// 直接写目标文件：退出阶段 MoveFileEx + MOVEFILE_COPY_ALLOWED 可能长时间阻塞，
	// 且 Discovery.dat 并非事务关键数据，省略临时文件替换更安全。
	SaveXMLDocument( oDoc, strFile );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices Check we have the minimum number of services
// Returns TRUE if there are enough services, or FALSE if there are not.

bool CDiscoveryServices::EnoughServices() const
{
	int32_t nWebCacheCount = 0, nServerMetCount = 0, nDCHubList = 0;	// Types of services
	int32_t nG1Count = 0, nG2Count = 0;					// Protocols

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return true;

	for ( CDiscoveryService* pService : m_pList )
	{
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

void CDiscoveryServices::AddServiceByType(wchar_t chType, const std::wstring& strService, int32_t& nCount)
{

	switch ( chType )
	{
	case '1':
		if ( Add( strService.c_str(), CDiscoveryService::dsWebCache, PROTOCOL_G1 ) )	// G1 service
			nCount ++;
		break;
	case '2':
		if ( Add( strService.c_str(), CDiscoveryService::dsWebCache, PROTOCOL_G2 ) )	// G2 service
			nCount ++;
		break;
	case 'M':
		if ( Add( strService.c_str(), CDiscoveryService::dsWebCache ) )					// Multi-network service
			nCount ++;
		break;
	case 'D':
		if ( Add( strService.c_str(), CDiscoveryService::dsServerMet, PROTOCOL_ED2K ) )	// eDonkey service
			nCount ++;
		break;
	case 'C':
		if ( Add( strService.c_str(), CDiscoveryService::dsDCHubList, PROTOCOL_DC ) )	// DC++ service
			nCount ++;
		break;
	case 'U':
		if ( Add( strService.c_str(), CDiscoveryService::dsGnutella ) )					// Bootstrap and UDP Discovery Service
			nCount ++;
		break;
	case 'X':
		if ( Add( strService.c_str(), CDiscoveryService::dsBlocked ) )					// Blocked service
			nCount ++;
		break;
	case '#':																	// Comment line
		break;
	default:
		break;
	}
}

void CDiscoveryServices::AddDefaults()
{
	std::wstring strFile = Settings.General.Path + L"\\Data\\DefaultServices.dat";
	int32_t nCount = 0;

	// New format: semantic XML document
	if ( RazaPathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument oDoc;
		if ( oDoc.LoadFile( Conv::Utf8( strFile ).c_str() ) == tinyxml2::XML_SUCCESS )
		{
			const tinyxml2::XMLElement* pRoot = oDoc.RootElement();
			if ( pRoot != nullptr && RazaStrICmp( pRoot->Name(), "discoveryServices" ) == 0 )
			{

				for ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "service" ) ; pElem ; pElem = pElem->NextSiblingElement( "service" ) )
				{
					const char* pszType = pElem->Attribute( "type" );
					const char* pszUrl = pElem->Attribute( "url" );
					if ( pszUrl == nullptr )
						pszUrl = pElem->GetText();
					if ( pszType == nullptr || !*pszType || pszUrl == nullptr || !*pszUrl )
						continue;

					AddServiceByType( (wchar_t)pszType[ 0 ], Conv::Wide( pszUrl ), nCount );
				}

				return;
			}
		}
	}

	// Legacy text format
	uv_file hFile;
{ uv_fs_t oFsM1 = {}; hFile = uv_fs_open( nullptr, &oFsM1, RazaUtf16ToUtf8( strFile.c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFsM1 ); }			// Load default list from file if possible
	if ( hFile != -1 )
	{

		try
		{
			int64_t nSize;
			{ uv_fs_t oFs10 = {}; const int nRes10 = uv_fs_fstat( nullptr, &oFs10, hFile, nullptr ); nSize = nRes10 < 0 ? -1 : static_cast< int64_t >( oFs10.statbuf.st_size ); uv_fs_req_cleanup( &oFs10 ); }
			CBuffer pBuffer;
			pBuffer.EnsureBuffer( nSize > 0 ? static_cast< uint32_t >( nSize ) : 0 );
			pBuffer.m_nLength = nSize > 0 ? static_cast< uint32_t >( nSize ) : 0;
			int64_t nRead;
			{ uv_fs_t oFs11 = {}; uv_buf_t oBuf11 = uv_buf_init( reinterpret_cast< char* >( pBuffer.m_pBuffer ), static_cast< unsigned int >( pBuffer.m_nLength ) ); nRead = ( (hFile) < 0 || (pBuffer.m_nLength) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs11, hFile, &oBuf11, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs11 ); }
			if ( nRead < 0 )
				CRazaFileException::ThrowOsError( static_cast< uint32_t >( errno ) );
			pBuffer.m_nLength = static_cast< uint32_t >( nRead );

			std::wstring strLine;
			while ( pBuffer.ReadLine( strLine ) )
			{
				strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) ), strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
				if ( strLine.empty() )
					// Blank comment line
					continue;

				const std::wstring strService = strLine.substr( strLine.size() - std::min( size_t(  strLine.length() - 2  ), strLine.size() ) );
				AddServiceByType( strLine[  0  ], strService, nCount );
			}

		}
		catch ( const CRazaException& )
		{
		}
		{ uv_fs_t oFs12 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs12, hFile, nullptr ); uv_fs_req_cleanup( &oFs12 ); } }
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices Merge URLs

// Remove duplicate service entries by address without invalidating loop indices.
static void DedupDiscoveryServices( std::vector< CDiscoveryService* >& oServices )
{
	for ( size_t i = 0; i < oServices.size(); ++i )
	{
		for ( size_t j = i + 1; j < oServices.size(); )
		{
			if ( oServices[ i ]->m_sAddress == oServices[ j ]->m_sAddress )
				oServices.erase( oServices.begin() + j );
			else
				++j;
		}
	}
}

void CDiscoveryServices::MergeURLs()
{
	std::vector< CDiscoveryService* > G1URLs, G2URLs, MultiURLs, OtherURLs;

	//Building the arrays...
	for ( CDiscoveryService* pService : m_pList )
	{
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

	DedupDiscoveryServices( MultiURLs );
	DedupDiscoveryServices( G1URLs );
	DedupDiscoveryServices( G2URLs );

	// Remove G1/G2 services if they match that of a multi.
	for ( size_t i = 0; i < MultiURLs.size(); ++i )
	{
		const std::wstring& sAddress = MultiURLs[ i ]->m_sAddress;
		for ( size_t j = 0; j < G1URLs.size(); )
		{
			if ( sAddress == G1URLs[ j ]->m_sAddress )
				G1URLs.erase( G1URLs.begin() + j );
			else
				++j;
		}
		for ( size_t j = 0; j < G2URLs.size(); )
		{
			if ( sAddress == G2URLs[ j ]->m_sAddress )
				G2URLs.erase( G2URLs.begin() + j );
			else
				++j;
		}
	}

	// If G1 and G2 of the same URL exist, drop the G2 one and upgrade G1 to multi status.
	for ( size_t i = 0; i < G1URLs.size(); ++i )
	{
		for ( size_t j = 0; j < G2URLs.size(); )
		{
			if ( G1URLs[ i ]->m_sAddress == G2URLs[ j ]->m_sAddress )
			{
				G1URLs[ i ]->m_bGnutella2 = true;
				G2URLs.erase( G2URLs.begin() + j );
			}
			else
			{
				++j;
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

bool CDiscoveryServices::Update()
{
	// Don't update too frequently
	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
	if ( tNow < Settings.Discovery.DefaultUpdate + m_tUpdated )
		return false;

	// Must be up for two hours
	if ( Network.GetStableTime() < 2 * 60 * 60 )
		return false;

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
		return false;

	// TODO: Ultrapeer mode hasn't been updated or tested in a long time

	// Must have at least 4 peers
#ifndef LAN_MODE
	if ( Neighbours.GetCount( nProtocol, -1, ntNode ) < 4 ) return false;
#endif // LAN_MODE

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( m_pRequest.IsPending() )
		// Don't run concurrent request
		return false;

	Stop();

	// Select a random webcache of the appropriate sort
	CDiscoveryService* pService = GetRandomWebCache( nProtocol, true, nullptr, true );
	if ( pService == nullptr ) return false;

	// Make the update request
	return RequestWebCache( false, pService, wcmUpdate, nProtocol );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute

// This is called when trying to connect to a network, and at intervals while connected.
// Makes sure you have hosts available to connect to. Be very careful not to be aggressive here.
// You should never query server.met files, because of the load it would create.
// This is public, and will be called quite regularly.

bool CDiscoveryServices::Execute(PROTOCOLID nProtocol, uint16_t nForceDiscovery)
{
	/*
		nProtocol:
			PROTOCOL_NULL	- Auto Detection
		nForceDiscovery:
			FALSE - Normal discovery. There is a time limit and a check if it is needed
			1 - Forced discovery. Partial time limit and withOUT check if it is needed ( Used inside CNeighboursWithConnect::Maintain() )
			2 - Unlimited discovery. No time limit but there is the check if it is needed ( Only from QuickStart Wizard )
	*/

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( m_pRequest.IsPending() )
		return false;

	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
	if ( m_tExecute != 0 && tNow - m_tExecute < 10 && nForceDiscovery < 2 ) return false;
	if ( m_tQueried != 0 && tNow - m_tQueried < 60 && nForceDiscovery == 0 ) return false;
	if ( nForceDiscovery > 0 && nProtocol == PROTOCOL_NULL ) return false;

	m_tExecute = tNow;

#ifdef LAN_MODE
	bool	bG1Required = false;

	bool	bG2Required = Settings.Gnutella2.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G2 ) &&
		( nForceDiscovery == 1 || HostCache.Gnutella2.CountHosts( true ) == 0 );

	bool	bEdRequired = false;
	bool	bDCRequired = false;
#else // LAN_MODE
	bool	bG1Required = Settings.Gnutella1.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G1 ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_G1 ) );

	bool	bG2Required = Settings.Gnutella2.EnableToday &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_G2 ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_G2 ) );

	bool	bEdRequired = Settings.eDonkey.EnableToday && Settings.eDonkey.AutoDiscovery &&
		( nProtocol == PROTOCOL_NULL || nProtocol == PROTOCOL_ED2K ) &&
		( nForceDiscovery == 1 || ! HostCache.EnoughServers( PROTOCOL_ED2K ) );

	bool	bDCRequired = Settings.DC.EnableToday && Settings.DC.AutoDiscovery &&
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
			sockaddr_in addr = { AF_INET, Network.m_pHost.sin_port };
			addr.sin_addr.s_addr = INADDR_BROADCAST;
			return Datagrams.Send( &addr, CG2Packet::New( G2_PACKET_DISCOVERY ), true, 0, false );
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
		return true;	// No Discovery needed

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices resolve N gnutella bootstraps

void CDiscoveryServices::ExecuteBootstraps(PROTOCOLID nProtocol)
{

	// TCP bootstraps
	if ( Settings.Gnutella1.EnableToday && Settings.Gnutella2.EnableToday && nProtocol == PROTOCOL_NULL )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, false, PROTOCOL_NULL );
	else if ( Settings.Gnutella2.EnableToday && nProtocol == PROTOCOL_G2 )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, false, PROTOCOL_G2 );
	else if ( Settings.Gnutella1.EnableToday && nProtocol == PROTOCOL_G1 )
		ExecuteBootstraps( Settings.Discovery.BootstrapCount, false, PROTOCOL_G1 );
}

int32_t CDiscoveryServices::ExecuteBootstraps(int32_t nCount, bool bUDP, PROTOCOLID nProtocol)
{
	std::vector< CDiscoveryService* > pRandom;
	int32_t nSuccess;
	bool bGnutella1, bGnutella2;
	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	switch(nProtocol)
	{
		case PROTOCOL_G1:
			bGnutella1 = true;
			bGnutella2 = false;
			break;
		case PROTOCOL_G2:
			bGnutella1 = false;
			bGnutella2 = true;
			break;
		default:
			bGnutella1 = true;
			bGnutella2 = true;
	}

	if ( nCount < 1 )
		return 0;

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return 0;

	for ( CDiscoveryService* pService : m_pList )
	{
				if ( pService->m_nType == CDiscoveryService::dsGnutella &&
			( ( bGnutella1 && bGnutella2 ) || ( bGnutella1 == pService->m_bGnutella1 && bGnutella2 == pService->m_bGnutella2 ) ) &&
			( ( ( pService->m_nSubType == CDiscoveryService::dsGnutellaUDPHC || pService->m_nSubType == CDiscoveryService::dsGnutella2UDPKHL ) && bUDP && ( tNow >= 300 + pService->m_tAccessed ) ) ||
			( ( pService->m_nSubType == CDiscoveryService::dsOldBootStrap || pService->m_nSubType == CDiscoveryService::dsGnutellaTCP || pService->m_nSubType == CDiscoveryService::dsGnutella2TCP ) && ! bUDP ) ) )
				pRandom.push_back( pService );
	}

	for ( nSuccess = 0 ; nCount > 0 && pRandom.size() > 0 ; )
	{
		intptr_t nRandom = (intptr_t)GetRandomNum( 0, pRandom.size() - 1 );
		CDiscoveryService* pService = pRandom[nRandom];
		pRandom.erase( pRandom.begin() + nRandom );

		if ( pService->ResolveGnutella( false ) )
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

bool CDiscoveryServices::RequestRandomService(PROTOCOLID nProtocol)
{
	if ( CDiscoveryService* pService = GetRandomService( nProtocol ) )
	{
		switch ( pService->m_nType )
		{
		case CDiscoveryService::dsGnutella:
			return pService->ResolveGnutella( false );

		case CDiscoveryService::dsServerMet:
			return RequestWebCache( false, pService, wcmServerMet );

		case CDiscoveryService::dsDCHubList:
			return RequestWebCache( false, pService, wcmDCHubList );

		default:
			return RequestWebCache( false, pService, wcmHosts, nProtocol );
		}
	}
	return false;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices GetRandomService

// Selects a random discovery service of any type for any given protocol. Called by
// RequestRandomService(), and used when finding more hosts (to connect to a network).

CDiscoveryService* CDiscoveryServices::GetRandomService(PROTOCOLID nProtocol)
{
	std::vector< CDiscoveryService* > pServices;
	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	// Loops through all services
	for ( CDiscoveryService* pService : m_pList )
	{
		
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
		return pServices[ (intptr_t)GetRandomNum( 0, (intptr_t)pServices.size() - 1 ) ];
	}
	else							// else (No services available)
	{
		// return NULL to indicate none available
		return nullptr;
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices select a random webcache (For updates, etc)

CDiscoveryService* CDiscoveryServices::GetRandomWebCache(PROTOCOLID nProtocol, bool bWorkingOnly, CDiscoveryService* pExclude, bool bForUpdate)
{
	// Select a random webcache (G1/G2 only)
	std::vector< CDiscoveryService* > pWebCaches;
	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	for ( CDiscoveryService* pService : m_pList )
	{
		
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
								assert( false );
								return nullptr;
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
		return pWebCaches[ (intptr_t)GetRandomNum( 0, (intptr_t)pWebCaches.size() - 1 ) ];
	}
	else
	{
		// return null to indicate none available
		return nullptr;
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices webcache request control

bool CDiscoveryServices::RequestWebCache(bool bForced, CDiscoveryService* pService, Mode nMode, PROTOCOLID nProtocol)
{
	assert( pService != nullptr );
	if ( pService == nullptr )
		return false;

	Stop();

	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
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
		assert( false );
		return false;
	}

	if ( ! bForced && nHosts && ( tNow < pService->m_nAccessPeriod + pService->m_tAccessed ) )
		return false;

	m_nWebCache	= nMode;

	switch ( nMode )
	{
	case wcmHosts:
	case wcmCaches:
	case wcmServerMet:
	case wcmDCHubList:
		m_pWebCache	= pService;
		// Update the 'last queried' settings
		m_tQueried = tNow;
		m_nLastQueryProtocol = nProtocol;
		break;

	case wcmUpdate:
		m_pSubmit = GetRandomWebCache( nProtocol, true, pService, false );
		m_pWebCache	= pService;
		// Update the 'last updated' settings
		m_tUpdated = tNow;
		m_nLastUpdateProtocol = nProtocol;
		break;

	case wcmSubmit:
		m_pSubmit = pService;
		m_pWebCache = GetRandomWebCache( nProtocol, false, pService, true );
		if ( m_pWebCache == nullptr )
				return false;
		// Update the 'last updated' settings
		m_tUpdated = tNow;
		m_nLastUpdateProtocol = nProtocol;
		break;

	default:
		assert( false );
		return false;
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

	bool bSuccess = true;

	switch ( m_nWebCache )
	{
	case wcmHosts:
		bSuccess = RunWebCacheGet( false );
		if ( bSuccess )
		{
			std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
			if ( pLock.try_lock_for( std::chrono::milliseconds(250) ) )
			{
				if ( m_bFirstTime || ( GetCount( CDiscoveryService::dsWebCache ) < Settings.Discovery.Lowpoint ) )
				{
					m_bFirstTime = false;
					pLock.unlock();

					bSuccess = RunWebCacheGet( true );
				}
			}
		}
		break;

	case wcmCaches:
		bSuccess = RunWebCacheGet( true );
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

		std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
		if ( pLock.try_lock_for( std::chrono::milliseconds(250) ) && Check( m_pWebCache ) )
			m_pWebCache->OnFailure();
	}

	m_pRequest.Clear();
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute hosts request

bool CDiscoveryServices::RunWebCacheGet(bool bCaches)
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( ! Check( m_pWebCache ) )
		return false;

	m_pWebCache->OnAccess();
	m_pWebCache->OnGivenHosts();

	std::wstring strURL;
	if ( bCaches )
		strURL = m_pWebCache->m_sAddress + L"?get=1&urlfile=1";
	else
		strURL = m_pWebCache->m_sAddress + L"?get=1&hostfile=1";

	//strURL += L"&support=1");	// GWC network and status - todo : Use this parameter's output to check GWCs for self-network support relay.
	//strURL += L"&info=1");		// Maintainer Info - todo : Use this parameter's output to add info (about the maintainer, etc.) into new columns inside the Discovery window.

	if ( m_nLastQueryProtocol == PROTOCOL_G2 )
	{
		strURL += L"&net=gnutella2&ping=1&pv=4";
		strURL += L"&client=" + std::wstring( WideFromAscii( VENDOR_CODE ) );	//Version number is combined with client parameter for spec2
		strURL += theApp.m_sVersion;
	}
	else
	{
		//gnutella assumed
		strURL += L"&net=gnutella";	//Some gnutella GWCs that serve specification 1 will not serve right on host/url requests combined with the ping request.
		strURL += L"&client=" + std::wstring( WideFromAscii( VENDOR_CODE ) ) + L"&version=";	//Version parameter is spec1
		strURL += theApp.m_sVersion;
	}

	strURL += L"&getleaves=1&getnetworks=1&getclusters=0&getvendors=1&getuptime=1";	//Specification 2.1 additions... (cluster output disabled, as clustering concept was vague)

	pLock.unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return false;

	std::wstring strOutput = m_pRequest.GetResponseString();

	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( ! Check( m_pWebCache ) )
		return false;

	int32_t nHosts = 0, nCaches = 0;

	// Split answer to lines
	while ( strOutput.length() )
	{
		size_t nLineEnd = strOutput.find_first_of( L"\r\n" );
		std::wstring strLine = ( nLineEnd == std::wstring::npos ) ? strOutput : strOutput.substr( 0, nLineEnd );
		strOutput = strOutput.substr( std::min( size_t(  strLine.length() + 1  ), strOutput.size() ) );
		strLine.erase( 0, strLine.find_first_not_of( L"\r\n \t" ) ), strLine.erase( strLine.find_last_not_of( L"\r\n \t" ) + 1 );
		if ( strLine.empty() )
			continue;

		// Split line to parts
		std::vector< std::wstring > oParts;
		for ( std::wstring strTmp = strLine; ! strTmp.empty(); )
		{
			size_t nPartEnd = strTmp.find( L'|' );
			std::wstring sPart = ( nPartEnd == std::wstring::npos ) ? strTmp : strTmp.substr( 0, nPartEnd );
			strTmp = strTmp.substr( std::min( size_t(  sPart.length() + 1  ), strTmp.size() ) );
			sPart.erase( 0, sPart.find_first_not_of( L" \t\r\n" ) );
			sPart.erase( sPart.find_last_not_of( L" \t\r\n" ) + 1 );
			oParts.push_back( sPart );
		}

		if ( oParts.size() >= 1 && ! RazaStrICmp( oParts[ 0 ].c_str(), L"h" ) )
		{
			// Hosts: "h|Host:Port|Age|Cluster|CurrentLeaves|VendorCode|Uptime|LeafLimit"
			if ( oParts.size() >= 3 )
			{
				// Get host and age fields
				uint32_t nAddress = INADDR_NONE;
				int32_t nPort = 0, nSeconds = 0;
				int32_t nPos = oParts[ 1 ].find(  L':'  );
				if ( nPos > 6 &&
					( nAddress = inet_addr( Conv::Utf8( oParts[ 1 ].substr( 0,  nPos  ) ).c_str() ) ) != INADDR_NONE &&
					std::swscanf( oParts[ 1 ].substr(  nPos + 1  ).c_str(), L"%i", &nPort ) == 1 &&
					nPort > 0 && nPort < 65536 &&
					std::swscanf( oParts[ 2 ].c_str(), L"%i", &nSeconds ) == 1 )
				{
					nSeconds = std::max( std::min( nSeconds, 60 * 60 * 24 * 365 ), 0 );
					uint32_t tSeen	= tNow - nSeconds;

					// Skip cluster field

					// Get current leaves field
					uint32_t nCurrentLeaves = 0;
					if ( oParts.size() >= 5 && ! oParts[ 4 ].empty() )
					{
						int32_t nCurrentLeavesTmp;
						if ( std::swscanf( oParts[ 4 ].c_str(), L"%i", &nCurrentLeavesTmp ) == 1 &&
							nCurrentLeavesTmp >= 0 && nCurrentLeavesTmp < 2048 )
						{
							nCurrentLeaves = nCurrentLeavesTmp;
						}
						else
							// Bad current leaves format
							return false;
					}

					// Get vendor field
					CVendorPtr pVendor = nullptr;
					if ( oParts.size() >= 6 && ! oParts[ 5 ].empty() )
					{
						std::wstring sVendor = oParts[ 5 ].substr( 0,  4  );
						if ( Security.IsVendorBlocked( sVendor ) )
							// Invalid client
							return false;
						pVendor = VendorCache.Lookup( sVendor.c_str() );
					}

					// Get uptime field
					uint32_t tUptime = 0;
					if ( oParts.size() >= 7 && ! oParts[ 6 ].empty() )
					{
						int32_t tUptimeTmp;
						if ( std::swscanf( oParts[ 6 ].c_str(), L"%i", &tUptimeTmp ) == 1 &&
							tUptimeTmp > 60 && tUptimeTmp < 60 * 60 * 24 * 365 )
						{
							tUptime = tUptimeTmp;
						}
						else
							// Bad uptime format
							return false;
					}

					// Get leaf limit field
					uint32_t nLeafLimit = 0;
					if ( oParts.size() >= 8 && ! oParts[ 7 ].empty() )
					{
						int32_t nLeafLimitTmp;
						if ( std::swscanf( oParts[ 7 ].c_str(), L"%i", &nLeafLimitTmp ) == 1 &&
							nLeafLimitTmp >= 0 && nLeafLimitTmp < 2048 )
						{
							nLeafLimit = nLeafLimitTmp;
						}
						else
							// Bad leaf limit format
							return false;
					}

					if ( ( m_nLastQueryProtocol == PROTOCOL_G2 ) ?
						HostCache.Gnutella2.Add( (in_addr*)&nAddress, (uint16_t)nPort, nullptr,
							tSeen, ( pVendor ? pVendor->m_sCode.c_str() : nullptr ),
							tUptime, nCurrentLeaves, nLeafLimit ) :
						HostCache.Gnutella1.Add( (in_addr*)&nAddress, (uint16_t)nPort, nullptr,
							tSeen, ( pVendor ? pVendor->m_sCode.c_str() : nullptr ),
							tUptime,nCurrentLeaves, nLeafLimit ) )
					{
						m_pWebCache->OnHostAdd();
						nHosts++;
					}
				}
				else
					// Invalid format
					return false;
			}
			else
				// Empty
				return false;
		}
		else if ( oParts.size() >= 1 && ! RazaStrICmp( oParts[ 0 ].c_str(), L"u" ) )
		{
			// URLs: "u|URL|Age"
			if ( oParts.size() >= 2 )
			{
				if ( RazaStrNICmp( oParts[ 1 ].c_str(), L"http://", 7 ) == 0 )
				{
					if ( Add( oParts[ 1 ].c_str(), CDiscoveryService::dsWebCache, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
				else if ( ( RazaStrNICmp( oParts[ 1 ].c_str(), DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 && m_nLastQueryProtocol != PROTOCOL_G2 ) ||
						  ( RazaStrNICmp( oParts[ 1 ].c_str(), DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 && m_nLastQueryProtocol == PROTOCOL_G2 ) )
				{
					if ( Add( oParts[ 1 ].c_str(), CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return false;
		}
		else if ( ! RazaStrICmp( oParts[ 0 ].c_str(), L"UHC" ) )
		{
			// UDP Host Cache URL (For Gnutella1 ONLY)
			if ( oParts.size() >= 2 )
			{
				if (  m_nLastQueryProtocol != PROTOCOL_G2 )
				{
					if ( Add( oParts[ 1 ].c_str(), CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return false;
		}
		else if ( ! RazaStrICmp( oParts[ 0 ].c_str(), L"UKHL" ) )
		{
			// UDP Known Hub List URL (For Gnutella2 ONLY)
			if ( oParts.size() >= 2 )
			{
				if ( m_nLastQueryProtocol == PROTOCOL_G2 )
				{
					if ( Add( oParts[ 1 ].c_str(), CDiscoveryService::dsGnutella, m_nLastQueryProtocol ) )
					{
						m_pWebCache->OnURLAdd();
						nCaches++;
					}
				}
			}
			else
				// Empty
				return false;
		}
		else if ( ! RazaStrICmp( oParts[ 0 ].c_str(), L"i" ) )
		{
			// Informational Response: "i|command|...."
			if ( oParts.size() >= 2 )
			{
				if ( ! RazaStrICmp( oParts[ 1 ].c_str(), L"pong" ) )
				{
					// "i|pong|vendor x.x.x|networks"
					// pong v2 (Skulls-type PONG network extension usage)
					// Usage here: Used to check if cache supports requested network.
					if ( m_nLastQueryProtocol != PROTOCOL_G2 )
					{
						// Mystery pong received - possibly a hosted static web page
						return false;
					}
					if ( oParts.size() >= 3 )
					{
						m_pWebCache->m_sPong = oParts[ 2 ];

						if ( oParts.size() >= 4 )
						{
							bool IsNetwork = false;
							for ( const std::wstring& sNetwork : SplitTokens( oParts[ 3 ], L"-" ) )
							{
								if ( ( ! RazaStrICmp( sNetwork.c_str(), L"gnutella2" ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
									 ( ! RazaStrICmp( sNetwork.c_str(), L"gnutella" ) && m_nLastQueryProtocol != PROTOCOL_G2 ) )
								{
									IsNetwork = true;
								}
							}
							if ( ! IsNetwork )
								return false;
						}
					}
				}
				else if ( ! RazaStrICmp( oParts[ 1 ].c_str(), L"access" ) )
				{
					// "i|access|..."
					if ( oParts.size() >= 4 &&
						! RazaStrICmp( oParts[ 2 ].c_str(), L"period" ) )
					{
						// "i|access|period|access period"
						uint32_t nAccessPeriod;
						if ( std::swscanf( oParts[ 3 ].c_str(), L"%lu", &nAccessPeriod ) == 1 )
						{
							m_pWebCache->m_nAccessPeriod = nAccessPeriod;
						}
					}
				}
				else if ( ! RazaStrICmp( oParts[ 1 ].c_str(), L"force" ) )
				{
					// "i|force|..."
					if ( oParts.size() >= 3 &&
						! RazaStrICmp( oParts[ 2 ].c_str(), L"remove" ) )
					{
						// "i|force|remove"
						m_pWebCache->Remove();
						return false;
					}
				}
				else if ( ! RazaStrICmp( oParts[ 1 ].c_str(), L"update" ) )
				{
					// "i|update|..."
					if ( oParts.size() >= 4 &&
						! RazaStrICmp( oParts[ 2 ].c_str(), L"warning" ) &&
						! RazaStrICmp( oParts[ 3 ].c_str(), L"bad url" ) )
					{
						// "i|update|warning|bad url"
						m_pWebCache->Remove();
						return false;
					}
				}
				else if ( ! RazaStrICmp( oParts[ 0 ].c_str(), L"networks" ) )
				{
					// Beacon Cache type output
					// Used to check if cache supports requested network.
					if ( oParts.size() >= 3 )
					{
						bool IsNetwork = false;
						for ( int32_t i = 2 ; i < oParts.size(); i++ )
						{
							if ( ( ! RazaStrICmp( oParts[ i ].c_str(), L"gnutella2" ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
								 ( ! RazaStrICmp( oParts[ i ].c_str(), L"gnutella" )  && m_nLastQueryProtocol != PROTOCOL_G2 ) )
							{
								IsNetwork = true;
							}
						}
						if ( ! IsNetwork )
							return false;
					}
				}
				else if ( ! RazaStrICmp( oParts[ 0 ].c_str(), L"nets" ) )
				{
					// Skulls type output
					// Used to check if cache supports requested network.
					if ( oParts.size() >= 3 )
					{
						bool IsNetwork = false;
						for ( const std::wstring& sNetwork : SplitTokens( oParts[ 2 ], L"-" ) )
						{
							if ( ( ! RazaStrICmp( sNetwork.c_str(), L"gnutella2" ) && m_nLastQueryProtocol == PROTOCOL_G2 ) ||
								 ( ! RazaStrICmp( sNetwork.c_str(), L"gnutella" )  && m_nLastQueryProtocol != PROTOCOL_G2 ) )
							{
								IsNetwork = true;
							}
						}
						if ( ! IsNetwork )
							return false;
					}
				}
			}
		}
		else if ( RazaStrNICmp( strLine.c_str(), L"PONG", 4 ) == 0 )
		{
			// pong v1
			if ( m_nLastQueryProtocol != PROTOCOL_G2 )
			{
				//Mystery pong received - possibly a hosted static webpage.
				return false;
			}
		}
		else if ( StrIStr( strLine.c_str(), L"ERROR" ) != nullptr )
		{
			if ( StrIStr( strLine.c_str(), L"Something Failed" ) != nullptr )
			{
				// Some Bazooka GWCs are bugged but ok.
			}
			else
			{
				// Misc error. (Often CGI limits error)
				return false;
			}
		}
		else if ( HostCache.Gnutella1.Add( strLine.c_str() ) )
		{
			// Plain IP, G1
			m_pWebCache->OnHostAdd();
			nHosts++;
			m_pWebCache->m_bGnutella2 = false;
			m_pWebCache->m_bGnutella1 = true;
		}
		else if ( Add( strLine.substr( 0, ( strLine.find( L' ' ) == std::wstring::npos ? strLine.size() : strLine.find( L' ' ) ) ).c_str(), CDiscoveryService::dsWebCache, PROTOCOL_G1 ) )
		{
			// Plain URL, G1
			m_pWebCache->OnURLAdd();
			nCaches++;
			m_pWebCache->m_bGnutella2 = false;
			m_pWebCache->m_bGnutella1 = true;
		}
		else
			return false;
	}

	if ( nCaches )
		m_bFirstTime = false;

	if ( nHosts || nCaches )
	{

		m_pWebCache->OnSuccess();
		return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute update request

bool CDiscoveryServices::RunWebCacheUpdate()
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( ! Check( m_pWebCache, CDiscoveryService::dsWebCache ) )
		return false;

	m_pWebCache->OnAccess();

	std::wstring strURL;
	if ( m_nWebCache == wcmUpdate )
	{
		if ( ! Network.IsListening() ) return true;

		strURL = std::format( L"{}?ip={}:{}&x.leaves={}&uptime={}&x.max={}", 
			m_pWebCache->m_sAddress.c_str(), 
			WideFromAscii( inet_ntoa( Network.m_pHost.sin_addr  ) ).c_str(), 
			htons( Network.m_pHost.sin_port ), 
			Neighbours.GetCount( PROTOCOL_ANY, -1, ntLeaf ), 
			Network.GetStableTime(), 
			(m_nLastUpdateProtocol == PROTOCOL_G2) ? Settings.Gnutella2.NumLeafs : Settings.Gnutella1.NumLeafs  );
	}

	if ( m_pSubmit != nullptr && Check( m_pSubmit, CDiscoveryService::dsWebCache ) )
	{
		if ( strURL.empty() )
		{
			strURL = std::format( L"{}?url=",  m_pWebCache->m_sAddress.c_str()  );
		}
		else
		{
			strURL += L"&url=";
		}

		std::wstring strSubmit( m_pSubmit->m_sAddress );

		for ( int32_t nSubmit = 0 ; nSubmit < strSubmit.length() ; nSubmit ++ )
		{
			if ( (uint16_t)strSubmit[  nSubmit  ] > 127 )
			{
				strSubmit = strSubmit.substr( 0,  nSubmit  );
				break;
			}
		}

		strURL += URLEncode( strSubmit.c_str() );
	}

	strURL += L"&update=1";	//Spec2 'update' parameter required...
	if ( m_nLastUpdateProtocol == PROTOCOL_G2 )
	{
		strURL += L"&net=gnutella2";
		strURL += L"&client=" + std::wstring( WideFromAscii( VENDOR_CODE ) );	//Version number is combined with client parameter for spec2
		strURL += theApp.m_sVersion;
	}
	else
	{
		//gnutella assumed
		strURL += L"&net=gnutella";	//Some gnutella GWCs that serve specification 1 will not serve right on host/url requests combined with the ping request.
		strURL += L"&client=" + std::wstring( WideFromAscii( VENDOR_CODE ) ) + L"&version=";	//Version parameter is spec1
		strURL += theApp.m_sVersion;
	}

	pLock.unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return false;

	std::wstring strOutput = m_pRequest.GetResponseString();

	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	if ( ! Check( m_pWebCache, CDiscoveryService::dsWebCache ) )
		return false;

	// Split answer to lines
	while ( strOutput.length() )
	{
		size_t nLineEnd = strOutput.find_first_of( L"\r\n" );
		std::wstring strLine = ( nLineEnd == std::wstring::npos ) ? strOutput : strOutput.substr( 0, nLineEnd );
		strOutput = strOutput.substr( std::min( size_t(  strLine.length() + 1  ), strOutput.size() ) );
		strLine.erase( 0, strLine.find_first_not_of( L"\r\n \t" ) ), strLine.erase( strLine.find_last_not_of( L"\r\n \t" ) + 1 );
		if ( strLine.empty() )
			continue;

		if ( wcsstr( strLine.c_str(), L"OK" ) != nullptr )
		{
			m_pWebCache->m_tUpdated = tNow;
			m_pWebCache->m_nUpdates++;
			m_pWebCache->OnSuccess();
			return true;
		}
		else if ( StrIStr( strLine.c_str(), L"i|warning|client|early" ) != nullptr || StrIStr( strLine.c_str(), L"i|warning|You came back too early" ) != nullptr || StrIStr( strLine.c_str(), L"WARNING: You came back too early" ) != nullptr )
		{
			// Did we flood a gwc? It's always nice to know. :)
			return false;
		}
		else if ( StrIStr( strLine.c_str(), L"ERROR" ) != nullptr )
		{
			if ( StrIStr( strLine.c_str(), L"ERROR: Client returned too early" ) != nullptr )
			{
				// GhostWhiteCrab type flood warning.
			}
			// else Misc error. (Often CGI limits error)
			return false;
		}
		else if ( RazaStrNICmp( strLine.c_str(), L"i|access|period|", 16 ) == 0 )
		{
			uint32_t nAccessPeriod;
			if ( std::swscanf( strLine.c_str() + 16, L"%lu", &nAccessPeriod ) == 1 )
			{
				m_pWebCache->m_nAccessPeriod = nAccessPeriod;
			}
		}
		else if ( RazaStrNICmp( strLine.c_str(), L"i|update|period|", 16 ) == 0 )
		{
			uint32_t nUpdatePeriod;
			if ( std::swscanf( strLine.c_str() + 16, L"%lu", &nUpdatePeriod ) == 1 )
			{
				m_pWebCache->m_nUpdatePeriod = nUpdatePeriod;
			}
		}
		else if ( strLine == L"i|force|remove" )
		{
			m_pWebCache->Remove();
			return false;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices HTTP request

bool CDiscoveryServices::SendWebCacheRequest(const std::wstring& strURL)
{
	if ( ! m_pRequest.SetURL( strURL.c_str() ) )
		return false;

	bool bSuccess = m_pRequest.Execute( false );

	return ( bSuccess ? true : false );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices execute server.met request

bool CDiscoveryServices::RunWebCacheFile()
{
	std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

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
		return false;
	}

	if ( ! Check( m_pWebCache, nType ) )
		return false;

	m_pWebCache->OnAccess();
	m_pWebCache->OnGivenHosts();

	std::wstring strURL = m_pWebCache->m_sAddress;

	pLock.unlock();

	if ( ! SendWebCacheRequest( strURL ) )
		return false;

	const CBuffer* pBuffer = m_pRequest.GetResponseBuffer();

	std::wstring strTempPath = Settings.General.Path + L"\\Data\\WebCache.tmp";
	uv_file hFile;
	{ uv_fs_t oFs13 = {}; hFile = uv_fs_open( nullptr, &oFs13, RazaUtf16ToUtf8( strTempPath.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs13 ); }
	if ( hFile == -1 )
		return false;

	int64_t nWritten;
	{ uv_fs_t oFs14 = {}; uv_buf_t oBuf14 = uv_buf_init( reinterpret_cast< char* >( const_cast< void* >( static_cast< const void* >( pBuffer->m_pBuffer ) ) ), static_cast< unsigned int >( pBuffer->m_nLength ) ); nWritten = ( (hFile) < 0 || (pBuffer->m_nLength) == 0 ) ? -1 : uv_fs_write( nullptr, &oFs14, hFile, &oBuf14, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs14 ); }
	bool bWritten = ( nWritten == static_cast< int64_t >( pBuffer->m_nLength ) );
	{ uv_fs_t oFs15 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs15, hFile, nullptr ); uv_fs_req_cleanup( &oFs15 ); } }
	{ uv_fs_t oFs16 = {}; hFile = uv_fs_open( nullptr, &oFs16, RazaUtf16ToUtf8( strTempPath.c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs16 ); }
	if ( hFile == -1 )
	{
		{ uv_fs_t oFs17 = {}; if ( strTempPath.c_str() ) { uv_fs_unlink( nullptr, &oFs17, RazaUtf16ToUtf8( strTempPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs17 ); } }
		return false;
	}

	int32_t nHosts = 0;
	if ( bWritten )
	{
		if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
			bWritten = false;
		else if ( ! Check( m_pWebCache, nType ) )
			bWritten = false;
		else
		{
			switch ( m_nWebCache )
			{
			case wcmServerMet:
				nHosts = HostCache.ImportMET( hFile );
				break;

			case wcmDCHubList:
				nHosts = HostCache.ImportHubList( hFile );
				break;

			default:
				bWritten = false;
				break;
			}
		}
	}
	{ uv_fs_t oFs18 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs18, hFile, nullptr ); uv_fs_req_cleanup( &oFs18 ); } }
	{ uv_fs_t oFs19 = {}; if ( strTempPath.c_str() ) { uv_fs_unlink( nullptr, &oFs19, RazaUtf16ToUtf8( strTempPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs19 ); } }
	if ( ! bWritten )
		return false;

	if ( ! nHosts )
		return false;

	HostCache.Save();
	m_pWebCache->OnHostAdd( nHosts );
	m_pWebCache->OnSuccess();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryServices query

void CDiscoveryServices::OnResolve(PROTOCOLID nProtocol, const wchar_t* szAddress, const in_addr* pAddress, uint16_t nPort)
{
	// code to invoke UDPHC/UDPKHL Sender.
	if ( nProtocol == PROTOCOL_G1 || nProtocol == PROTOCOL_G2 )
	{
		std::wstring strAddress( ( nProtocol == PROTOCOL_G1 ) ? L"uhc:" : L"ukhl:" );
		strAddress += szAddress;

		std::unique_lock< decltype(Network.m_pSection) > pLock( Network.m_pSection );

		CDiscoveryService* pService = GetByAddress( strAddress.c_str() );
		if ( pService == nullptr )
		{
			strAddress += std::format( L":{}", nPort );
			pService = GetByAddress( strAddress.c_str() );
		}

		if ( pAddress )
		{
			if ( pService != nullptr )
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
					Datagrams.Send( pAddress, nPort, pPing, true, nullptr, false );
				}
			}
			else
			{
				if ( CG2Packet* pKHLR = CG2Packet::New( G2_PACKET_KHL_REQ ) )
				{
					Datagrams.Send( pAddress, nPort, pKHLR, true, nullptr, false );
				}
			}
		}
		else
		{
			if ( pService != nullptr )
			{
				pService->OnFailure();
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService construction

CDiscoveryService::CDiscoveryService(Type nType, const wchar_t* pszAddress) :
	m_nType			( nType ),
	m_sAddress		( pszAddress ? pszAddress : L"" ),
	m_bGnutella2	( false ),
	m_bGnutella1	( false ),
	m_tCreated		( static_cast< uint32_t >( time( nullptr ) ) ),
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

void CDiscoveryService::Remove(bool bCheck)
{
	DiscoveryServices.Remove( this, bCheck );
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService resolve a gnutella node

bool CDiscoveryService::ResolveGnutella(bool bForced)
{
	if ( ! Network.Connect( false ) )
		return false;

	const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
	if ( ! bForced && tNow < 300 + m_tAccessed )
		return false;

	std::wstring strHost	= m_sAddress;
	int32_t nSkip = 0;
	int32_t nPort = 0;
	OnGivenHosts();

	// Check it has a valid protocol
	if ( RazaStrNICmp( strHost.c_str(), DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 )
	{
		m_nSubType = dsGnutellaTCP;
		nSkip = 15;
		m_bGnutella1 = true;
		m_bGnutella2 = false;
		nPort = protocolPorts[ PROTOCOL_G1 ];
	}
	else if ( RazaStrNICmp( strHost.c_str(), DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
	{
		m_nSubType = dsGnutella2TCP;
		nSkip = 15;
		m_bGnutella1 = false;
		m_bGnutella2 = true;
		nPort = protocolPorts[ PROTOCOL_G2 ];
	}
	else if ( RazaStrNICmp( strHost.c_str(), DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 )
	{
		m_nSubType = dsGnutellaUDPHC;
		nSkip = 4;
		m_bGnutella1 = true;
		m_bGnutella2 = false;
		nPort = 9999;
	}
	else if ( RazaStrNICmp( strHost.c_str(), DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 )
	{
		m_nSubType = dsGnutella2UDPKHL;
		nSkip = 5;
		m_bGnutella1 = false;
		m_bGnutella2 = true;
		nPort = protocolPorts[ PROTOCOL_G2 ];
	}

	if (m_nSubType == dsOldBootStrap)
	{
		int32_t nPos = strHost.find(  ':'  );
		if ( nPos >= 0 && std::swscanf( strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
			strHost = strHost.substr( 0,  nPos  );

		if ( Network.AsyncResolve( strHost.c_str(), (uint16_t)nPort, PROTOCOL_G1, RESOLVE_ONLY ) )
		{
			OnSuccess();
			return true;
		}
	}
	else if (m_nSubType == dsGnutellaTCP)
	{
		strHost = strHost.substr( std::min( size_t(  nSkip  ), strHost.size() ) );
		int32_t nPos		= strHost.find(  ':' );
		if ( nPos >= 0 && std::swscanf( strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
			strHost = strHost.substr( 0,  nPos  );

		if ( Network.AsyncResolve( strHost.c_str(), (uint16_t)nPort, PROTOCOL_G1, RESOLVE_CONNECT_ULTRAPEER ) )
		{
			OnAccess();
			return true;
		}
	}
	else if (m_nSubType == dsGnutella2TCP)
	{
		strHost = strHost.substr( std::min( size_t(  nSkip  ), strHost.size() ) );
		int32_t nPos		= strHost.find(  ':' );
		if ( nPos >= 0 && std::swscanf( strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
			strHost = strHost.substr( 0,  nPos  );

		if ( Network.AsyncResolve( strHost.c_str(), (uint16_t)nPort, PROTOCOL_G2, RESOLVE_CONNECT_ULTRAPEER ) )
		{
			OnAccess();
			return true;
		}
	}
	else if (m_nSubType == dsGnutellaUDPHC)
	{
		strHost = strHost.substr( std::min( size_t(  nSkip  ), strHost.size() ) );
		int32_t nPos		= strHost.find(  ':' );
		if ( nPos >= 0 && std::swscanf( strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
			strHost = strHost.substr( 0,  nPos  );

		if ( Network.AsyncResolve( strHost.c_str(), (uint16_t)nPort, PROTOCOL_G1, RESOLVE_DISCOVERY ) )
		{
			OnAccess();
			return true;
		}
	}
	else if (m_nSubType == dsGnutella2UDPKHL)
	{
		strHost = strHost.substr( std::min( size_t(  nSkip  ), strHost.size() ) );
		int32_t nPos		= strHost.find(  ':' );
		if ( nPos >= 0 && std::swscanf( strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) ).c_str(), L"%i", &nPort ) == 1 )
			strHost = strHost.substr( 0,  nPos  );

		if ( Network.AsyncResolve( strHost.c_str(), (uint16_t)nPort, PROTOCOL_G2, RESOLVE_DISCOVERY ) )
		{
			OnAccess();
			return true;
		}
	}

	OnFailure();

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDiscoveryService events

void CDiscoveryService::OnAccess()
{
	m_tAccessed = static_cast< uint32_t >( time( nullptr ) );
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
	}
}

void CDiscoveryService::OnFailure()
{
	m_nFailures++;

	if ( m_nFailures >= Settings.Discovery.FailureLimit )
	{
		Remove();
	}
}

//////////////////////////////////////////////////////////////////////
// Discovery services XML persistence

void CDiscoveryService::ToXML(tinyxml2::XMLElement* pNode) const
{
	(pNode)->SetAttribute( "type", (int32_t)m_nType );
	{ std::string strVal = Conv::Utf8( m_sAddress ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };
	(pNode)->SetAttribute( "gnutella1", m_bGnutella1 != false );
	(pNode)->SetAttribute( "gnutella2", m_bGnutella2 != false );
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
	if ( pNode == nullptr )
		return;

	m_nType = (Type)(int32_t)(pNode)->IntAttribute( "type", (int32_t)dsNull );
	m_sAddress = Conv::Wide( (pNode)->Attribute( "address" ) );
	m_bGnutella1 = (pNode)->BoolAttribute( "gnutella1", false ) ? true : false;
	m_bGnutella2 = (pNode)->BoolAttribute( "gnutella2", false ) ? true : false;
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
	if ( RazaStrNICmp( m_sAddress.c_str(), DSGnutellaTCP, wcslen(DSGnutellaTCP) ) == 0 )
	{
		m_bGnutella1 = true;
		m_bGnutella2 = false;
		m_nSubType = dsGnutellaTCP;
	}
	else if ( RazaStrNICmp( m_sAddress.c_str(), DSGnutella2TCP, wcslen(DSGnutella2TCP) ) == 0 )
	{
		m_bGnutella1 = false;
		m_bGnutella2 = true;
		m_nSubType = dsGnutella2TCP;
	}
	else if ( RazaStrNICmp( m_sAddress.c_str(), DSGnutellaUDPHC, wcslen(DSGnutellaUDPHC) ) == 0 )
	{
		m_bGnutella1 = true;
		m_bGnutella2 = false;
		m_nSubType = dsGnutellaUDPHC;
	}
	else if ( RazaStrNICmp( m_sAddress.c_str(), DSGnutella2UDPKHL, wcslen(DSGnutella2UDPKHL) ) == 0 )
	{
		m_bGnutella1 = false;
		m_bGnutella2 = true;
		m_nSubType = dsGnutella2UDPKHL;
	}
}

void CDiscoveryServices::ToXML(tinyxml2::XMLElement* pNode)
{
	for ( CDiscoveryService* pService : m_pList )
		pService->ToXML( (pNode)->InsertNewChildElement( "service" ) );
}

bool CDiscoveryServices::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr || strcmp( pNode->Name(), "discovery" ) != 0 )
		return false;
	Clear();

	for ( const tinyxml2::XMLElement* pServiceElem = pNode->FirstChildElement( "service" ) ;
		pServiceElem != nullptr ; pServiceElem = pServiceElem->NextSiblingElement( "service" ) )
	{
		CDiscoveryService* pService = new CDiscoveryService();
		pService->FromXML( pServiceElem );
		m_pList.push_back( pService );
	}

	return true;
}
