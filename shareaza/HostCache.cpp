#include "StdAfx.h"
#include "Shareaza.h"
#include "Buffer.h"
#include "DiscoveryServices.h"
#include "EDPacket.h"
#include "HostCache.h"
#include "Neighbours.h"
#include "Network.h"
#include "Security.h"
#include "Settings.h"
#include "VendorCache.h"
#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CHostCache HostCache;

//////////////////////////////////////////////////////////////////////
// CHostCache construction

CHostCache::CHostCache() :
	Gnutella1( PROTOCOL_G1 ),
	Gnutella2( PROTOCOL_G2 ),
	eDonkey( PROTOCOL_ED2K ),
	G1DNA( PROTOCOL_G1 ),
	BitTorrent( PROTOCOL_BT ),
	Kademlia( PROTOCOL_KAD ),
	DC( PROTOCOL_DC ),
	m_tLastPruneTime( 0 )
{
	m_pList.push_back( &Gnutella1 );
	m_pList.push_back( &Gnutella2 );
	m_pList.push_back( &eDonkey );
	m_pList.push_back( &G1DNA );
	m_pList.push_back( &BitTorrent );
	m_pList.push_back( &Kademlia );
	m_pList.push_back( &DC );
}

//////////////////////////////////////////////////////////////////////
// CHostCache core operations

void CHostCache::Clear()
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		pCache->Clear();
	}
}

BOOL CHostCache::Load()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\HostCache.dat";

	if ( PathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( Conv::Utf8( strFile ).c_str() ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			bool bOk = false;
			try
			{
				CQuickLock oLock( m_pSection );
				bOk = FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			// Ignore parse errors (malformed data)
		}
			delete pDoc;

			if ( ! bOk )
				wprintf( L"Failed to load host cache: %s\n", strFile.c_str() );
		}
	}

	if ( Gnutella2.IsEmpty() )	CheckMinimumServers( PROTOCOL_G2 );
	if ( Gnutella1.IsEmpty() )	CheckMinimumServers( PROTOCOL_G1 );
	if ( eDonkey.IsEmpty() )	CheckMinimumServers( PROTOCOL_ED2K );
	if ( BitTorrent.IsEmpty() )	CheckMinimumServers( PROTOCOL_BT );
	if ( Kademlia.IsEmpty() )	CheckMinimumServers( PROTOCOL_KAD );
	if ( DC.IsEmpty() )			CheckMinimumServers( PROTOCOL_DC );

	return TRUE;
}

BOOL CHostCache::Save()
{
	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\HostCache.tmp";
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\HostCache.dat";

	try
	{
		CQuickLock oLock( m_pSection );

		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "hostCache" );
		oDoc.InsertEndChild( pRoot );
		ToXML( pRoot );

		if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CRazaFile pXmlFile; if ( ! pXmlFile.Open( strTemp.c_str(), CRazaFile::modeWrite | CRazaFile::modeCreate | CRazaFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( const CRazaException& ) { pXmlFile.Abort(); return false; } return true; }() ) )
		{
			DeleteFile( strTemp.c_str() );
			wprintf( L"Failed to save host cache: %s\n", strTemp.c_str() );
			return FALSE;
		}
	}
	catch ( const CRazaException& )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save host cache: %s\n", strTemp.c_str() );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp.c_str(), strFile.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save host cache: %s\n", strFile.c_str() );
		return FALSE;
	}

	return TRUE;
}

void CHostCache::ToXML(tinyxml2::XMLElement* pNode)
{
	struct ListEntry
	{
		CHostCacheList*	pList;
		const wchar_t*			pszName;
	};

	ListEntry aLists[] =
	{
		{ &Gnutella1,	L"Gnutella1" },
		{ &Gnutella2,	L"Gnutella2" },
		{ &eDonkey,		L"eDonkey" },
		{ &G1DNA,		L"G1DNA" },
		{ &BitTorrent,	L"BitTorrent" },
		{ &Kademlia,	L"Kademlia" },
		{ &DC,			L"DC" }
	};

	for ( size_t nIndex = 0 ; nIndex < _countof( aLists ) ; nIndex++ )
	{
		tinyxml2::XMLElement* pList = (pNode)->InsertNewChildElement( "list" );
		{ std::string strVal = Conv::Utf8( aLists[nIndex].pszName ); if ( !strVal.empty() ) (pList)->SetAttribute( "name", strVal.c_str() ); };
		aLists[nIndex].pList->ToXML( pList );
	}
}

bool CHostCache::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || _stricmp( pNode->Name(), "hostCache" ) != 0 )
		return false;

	struct ListEntry
	{
		CHostCacheList*	pList;
		const char*			pszName;
	};

	ListEntry aLists[] =
	{
		{ &Gnutella1,	"Gnutella1" },
		{ &Gnutella2,	"Gnutella2" },
		{ &eDonkey,		"eDonkey" },
		{ &G1DNA,		"G1DNA" },
		{ &BitTorrent,	"BitTorrent" },
		{ &Kademlia,	"Kademlia" },
		{ &DC,			"DC" }
	};

	for ( const tinyxml2::XMLElement* pList = pNode->FirstChildElement( "list" ) ; pList ; pList = pList->NextSiblingElement( "list" ) )
	{
		const std::wstring strName = Conv::Wide( (pList)->Attribute( "name" ) );
		for ( size_t nIndex = 0 ; nIndex < _countof( aLists ) ; nIndex++ )
		{
			if ( _wcsicmp( strName.c_str(), WideFromAscii( aLists[nIndex].pszName ).c_str() ) == 0 )
			{
				aLists[nIndex].pList->FromXML( pList );
				break;
			}
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CHostCache prune old hosts

void CHostCache::PruneOldHosts()
{
	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( tNow  > m_tLastPruneTime + 60 ) // Every minute
	{
		for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
		{
			m_pList.GetNext( pos )->PruneOldHosts( tNow );
		}

		m_tLastPruneTime = tNow;
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCache forwarding operations

CHostCacheHostPtr CHostCache::Find(const IN_ADDR* pAddress) const
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( CHostCacheHostPtr pHost = pCache->Find( pAddress ) ) return pHost;
	}
	return NULL;
}

CHostCacheHostPtr CHostCache::Find(const IN6_ADDR* pAddress) const
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( CHostCacheHostPtr pHost = pCache->Find( pAddress ) ) return pHost;
	}
	return NULL;
}

CHostCacheHostPtr CHostCache::Find(const wchar_t* szAddress) const
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( CHostCacheHostPtr pHost = pCache->Find( szAddress ) ) return pHost;
	}
	return NULL;
}

BOOL CHostCache::Check(const CHostCacheHostPtr pHost) const
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( pCache->Check( pHost ) ) return TRUE;
	}
	return FALSE;
}

void CHostCache::Remove(CHostCacheHostPtr pHost)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		pCache->Remove( pHost );
	}
}

void CHostCache::SanityCheck()
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		pCache->SanityCheck();
	}
}

void CHostCache::OnResolve(PROTOCOLID nProtocol, const wchar_t* szAddress, const IN_ADDR* pAddress, uint16_t nPort)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( nProtocol == PROTOCOL_NULL || nProtocol == pCache->m_nProtocol )
			pCache->OnResolve( szAddress, pAddress, nPort );
	}
}

void CHostCache::OnFailure(const IN_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bRemove)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( nProtocol == PROTOCOL_NULL || nProtocol == pCache->m_nProtocol )
			pCache->OnFailure( pAddress, nPort, bRemove );
	}
}

void CHostCache::OnFailure(const IN6_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bRemove)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( nProtocol == PROTOCOL_NULL || nProtocol == pCache->m_nProtocol )
			pCache->OnFailure( pAddress, nPort, bRemove );
	}
}

void CHostCache::OnSuccess(const IN_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bUpdate)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( nProtocol == PROTOCOL_NULL || nProtocol == pCache->m_nProtocol )
			pCache->OnSuccess( pAddress, nPort, bUpdate );
	}
}

void CHostCache::OnSuccess(const IN6_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol, bool bUpdate)
{
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		CHostCacheList* pCache = m_pList.GetNext( pos );
		if ( nProtocol == PROTOCOL_NULL || nProtocol == pCache->m_nProtocol )
			pCache->OnSuccess( pAddress, nPort, bUpdate );
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList construction

CHostCacheList::CHostCacheList(PROTOCOLID nProtocol) :
	m_nProtocol( nProtocol ),
	m_nCookie( 0 )
{
}

CHostCacheList::~CHostCacheList()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList clear

void CHostCacheList::Clear()
{
	CQuickLock oLock( m_pSection );

	for( CHostCacheMapItr i = m_Hosts.begin(); i != m_Hosts.end(); ++i )
	{
		delete (*i).second;
	}
	m_Hosts.clear();

	for( CHostCacheMapItrIPv6 i = m_HostsIPv6.begin(); i != m_HostsIPv6.end(); ++i )
	{
		delete (*i).second;
	}
	m_HostsIPv6.clear();
	m_HostsTime.clear();

	m_nCookie++;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList host add

CHostCacheHostPtr CHostCacheList::Add(const wchar_t* pszHost, uint16_t nPort, const IN_ADDR* pFromAddress, uint32_t tSeen, const wchar_t* pszVendor, uint32_t nUptime, uint32_t nCurrentLeaves, uint32_t nLeafLimit)
{
	std::wstring strHost( pszHost );
	strHost.erase( 0, strHost.find_first_not_of( L" \t\r\n" ) ), strHost.erase( strHost.find_last_not_of( L" \t\r\n" ) + 1 );
	int32_t nPos = strHost.rfind(  L' '  );
	if ( nPos > 0 )
	{
		std::wstring strTime = strHost.substr( std::min( size_t(  nPos + 1  ), strHost.size() ) );
		strHost = strHost.substr( 0,  nPos  );
		strHost.erase( strHost.find_last_not_of( L" \t\r\n" ) + 1 );
		tSeen = TimeFromString( strTime.c_str() );
		if ( ! tSeen )
			return NULL;
	}

	return Add( NULL, nPort, pFromAddress, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit, strHost.c_str() );
}

CHostCacheHostPtr CHostCacheList::Add(const IN_ADDR* pAddress, uint16_t nPort, const IN_ADDR* pFromAddress, uint32_t tSeen, const wchar_t* pszVendor, uint32_t nUptime, uint32_t nCurrentLeaves, uint32_t nLeafLimit, const wchar_t* szAddress)
{
	assert( pAddress || szAddress );

	if ( ! pAddress )
	{
		SOCKADDR_IN6 saHost;
		if ( IPv6FromString( std::wstring( szAddress ), &saHost ) )
		{
			if ( saHost.sin6_port )
				nPort = ntohs( saHost.sin6_port );
			return AddIPv6( &saHost.sin6_addr, nPort, NULL, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit, szAddress );
		}
	}

	if ( ! nPort )
		// Use default port
		nPort = protocolPorts[ m_nProtocol ];

	SOCKADDR_IN saHost;
	if ( ! pAddress )
	{

		// Try to quick resolve dotted IP address
		if (  ! Network.Resolve( szAddress, nPort, &saHost, FALSE ) )
		{
			// Bad address
			return NULL;
		}
		pAddress = &saHost.sin_addr;
		nPort = ntohs( saHost.sin_port );

		if ( pAddress->s_addr != INADDR_ANY )
		{
			// It's dotted IP address
			szAddress = NULL;

			// Don't add invalid addresses
			if ( ! pAddress->S_un.S_un_b.s_b1 ||
			// Don't add own firewalled IPs
				Network.IsFirewalledAddress( pAddress, TRUE ) ||
			// check against IANA Reserved address.
				Network.IsReserved( pAddress ) ||
			// Check address is valid
				( pFromAddress != NULL && ! Network.IsValidAddressFor( pFromAddress, pAddress ) ) ||
			// Check security settings, don't add blocked IPs
				Security.IsDenied( pAddress ) )
				// Bad IP
				return NULL;
		}
	}
	else
	{
		// Don't add invalid addresses
		if ( ! pAddress->S_un.S_un_b.s_b1 ||
		// Don't add own firewalled IPs
			Network.IsFirewalledAddress( pAddress, TRUE ) ||
		// check against IANA Reserved address.
			Network.IsReserved( pAddress ) ||
		// Check address is valid
			( pFromAddress != NULL && ! Network.IsValidAddressFor( pFromAddress, pAddress ) ) ||
		// Check security settings, don't add blocked IPs
			Security.IsDenied( pAddress ) )
			// Bad IP
			return NULL;
	}

	CQuickLock oLock( m_pSection );

	// Check if we already have the host
	CHostCacheHostPtr pHost = Find( pAddress );
	if ( ! pHost && szAddress )
		pHost = Find( szAddress );
	if ( ! pHost )
	{
		// Create new host
		pHost = new CHostCacheHost( m_nProtocol );
		if ( pHost )
		{
			PruneHosts();

			pHost->m_pAddress = *pAddress;
			if ( szAddress ) pHost->m_sAddress = szAddress;
			size_t nStopAddr = pHost->m_sAddress.find_first_of( L":" );
			pHost->m_sAddress = ( nStopAddr == std::wstring::npos ) ? pHost->m_sAddress : pHost->m_sAddress.substr( 0, nStopAddr );

			pHost->Update( nPort, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit );

			// Add host to map and index
			m_Hosts.insert( CHostCacheMapPair( pHost->m_pAddress, pHost ) );
			m_HostsTime.insert( pHost );

			m_nCookie++;
		}
	}
	else
	{
		if ( szAddress ) pHost->m_sAddress = szAddress;
		size_t nStopAddr = pHost->m_sAddress.find_first_of( L":" );
			pHost->m_sAddress = ( nStopAddr == std::wstring::npos ) ? pHost->m_sAddress : pHost->m_sAddress.substr( 0, nStopAddr );

		Update( pHost, nPort, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit );
	}

	assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );

	return pHost;
}

CHostCacheHostPtr CHostCacheList::AddIPv6(const IN6_ADDR* pAddress, uint16_t nPort, const IN6_ADDR* pFromAddress, uint32_t tSeen, const wchar_t* pszVendor, uint32_t nUptime, uint32_t nCurrentLeaves, uint32_t nLeafLimit, const wchar_t* szAddress)
{
	assert( pAddress );

	if ( ! nPort )
		// Use default port
		nPort = protocolPorts[ m_nProtocol ];

	// Don't add invalid addresses
	// check against IANA Reserved address.
	if ( Network.IsReserved( pAddress ) ||
	// Don't add own firewalled IPs
		Network.IsFirewalledAddress( pAddress, TRUE ) ||
	// Check address is valid
		( pFromAddress != NULL && ! Network.IsValidAddressFor( pFromAddress, pAddress ) ) ||
	// Check security settings, don't add blocked IPs
		Security.IsDenied( pAddress ) )
		// Bad IP
		return NULL;


	// Check if we already have the host
	CHostCacheHostPtr pHost = Find( pAddress );

	if ( ! pHost )
	{
		// Create new host
		pHost = new CHostCacheHost( m_nProtocol );
		if ( pHost )
		{
			PruneHosts();

			pHost->m_pAddressIPv6 = *pAddress;
			pHost->m_sAddress = IPv6ToString( &pHost->m_pAddressIPv6 );
			if ( szAddress ) pHost->m_sAddress = szAddress;

			pHost->Update( nPort, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit );

			// Add host to map and index
			m_HostsIPv6.insert( CHostCacheMapPairIPv6( pHost->m_pAddressIPv6, pHost ) );
			m_HostsTime.insert( pHost );

			m_nCookie++;
		}
	}
	else
	{
		if ( szAddress ) pHost->m_sAddress = szAddress;
		if ( pHost->m_sAddress.find( L"]" ) > 0 ) //Is IPv6?
		{
			size_t nSpanEnd = pHost->m_sAddress.find_first_not_of( L"]" );
			pHost->m_sAddress = ( nSpanEnd == std::wstring::npos ) ? pHost->m_sAddress : pHost->m_sAddress.substr( 0, nSpanEnd );
		}

		Update( pHost, nPort, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit );
	}
	return pHost;
}

void CHostCacheList::Update(CHostCacheHostPtr pHost, uint16_t nPort, uint32_t tSeen, const wchar_t* pszVendor, uint32_t nUptime, uint32_t nCurrentLeaves, uint32_t nLeafLimit)
{
	CQuickLock oLock( m_pSection );

	assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );

	// Update host
	if ( pHost->Update( nPort, tSeen, pszVendor, nUptime, nCurrentLeaves, nLeafLimit ) )
	{
		// Remove host from old and now invalid position
		m_HostsTime.erase(
			std::find( m_HostsTime.begin(), m_HostsTime.end(), pHost ) );

		// Add host to new sorted position
		m_HostsTime.insert( pHost );

		assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );
	}

	m_nCookie++;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList host remove

CHostCacheIterator CHostCacheList::Remove(CHostCacheHostPtr pHost)
{
	CQuickLock oLock( m_pSection );

	CHostCacheIterator j = std::find( m_HostsTime.begin(), m_HostsTime.end(), pHost );

	if ( j == m_HostsTime.end() )
		// Wrong cache
		return m_HostsTime.end();

	j = m_HostsTime.erase( j );

	CHostCacheMapItr i = std::find_if( m_Hosts.begin(), m_Hosts.end(), [ pHost ]( const CHostCacheMapPair& _Pair ) { return is_host()( _Pair, pHost ); } );

	if ( i != m_Hosts.end() )
		m_Hosts.erase( i );
	else
	{
		CHostCacheMapItrIPv6 x = std::find_if( m_HostsIPv6.begin(), m_HostsIPv6.end(), [ pHost ]( const CHostCacheMapPairIPv6& _Pair ) { return is_host_ipv6()( _Pair, pHost ); } );
		if ( x != m_HostsIPv6.end() )
			m_HostsIPv6.erase( x );
	}

	delete pHost;
	m_nCookie++;

	assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );

	return j;
}

void CHostCacheList::Remove(const IN_ADDR* pAddress)
{
	if ( !pAddress || pAddress->s_addr == 0 ) return;

	CQuickLock oLock( m_pSection );

	CHostCacheMapItr i = m_Hosts.find( *pAddress );
	if ( i != m_Hosts.end() )
		// Wrong cache/address
		Remove( (*i).second );
}

void CHostCacheList::Remove(const IN6_ADDR* pAddress)
{
	if ( !pAddress || IN6_IS_ADDR_UNSPECIFIED( pAddress ) ) return;

	CQuickLock oLock( m_pSection );

	CHostCacheMapItrIPv6 i = m_HostsIPv6.find( *pAddress );
	if ( i != m_HostsIPv6.end() )
		// Wrong cache/address
		Remove( (*i).second );
}

void CHostCacheList::SanityCheck()
{
	CQuickLock oLock( m_pSection );

	for( CHostCacheIterator i = m_HostsTime.begin(); i != m_HostsTime.end(); )
	{
		CHostCacheHostPtr pHost = (*i);

		if ( ( pHost->IsIPv6Host() ? Security.IsDenied( &pHost->m_pAddressIPv6 ) : Security.IsDenied( &pHost->m_pAddress ) ) ||
			 ( pHost->m_pVendor && Security.IsVendorBlocked( pHost->m_pVendor->m_sCode ) ) )
		{
			i = Remove( pHost );
		}
		else
			++i;
	}
}

void CHostCacheList::OnResolve(const wchar_t* szAddress, const IN_ADDR* pAddress, uint16_t nPort)
{
	if ( pAddress )
	{
		CQuickLock oLock( m_pSection );

		CHostCacheHostPtr pHost = Find( szAddress );

		// Don't add own firewalled IPs
		if ( Network.IsFirewalledAddress( pAddress, TRUE ) ||
		// check against IANA Reserved address.
			Network.IsReserved( pAddress ) ||
		// Check security settings, don't add blocked IPs
			Security.IsDenied( pAddress ) )
		{
			if ( pHost )
				Remove( pHost );
			return;
		}

		if ( pHost )
		{
			CHostCacheMapItr i = std::find_if( m_Hosts.begin(), m_Hosts.end(),
				[ pHost ]( const CHostCacheMapPair& _Pair ) { return is_host()( _Pair, pHost ); } );
			// Remove from old place
			if ( i != m_Hosts.end() )
				m_Hosts.erase( i );
			else
			{
				CHostCacheMapItrIPv6 i = std::find_if( m_HostsIPv6.begin(), m_HostsIPv6.end(),
					[ pHost ]( const CHostCacheMapPairIPv6& _Pair ) { return is_host_ipv6()( _Pair, pHost ); } );
				if ( i != m_HostsIPv6.end() )
					m_HostsIPv6.erase( i );
			}

			pHost->m_pAddress = *pAddress;
			pHost->m_nPort = nPort;

			// Add to new place
			m_Hosts.insert( CHostCacheMapPair( pHost->m_pAddress, pHost ) );

			m_nCookie++;

			assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );
		}
		else
		{
			// New host
			pHost = Add( pAddress, nPort, NULL, 0, 0, 0, 0, 0, szAddress );
		}
	}
	else
	{
		OnFailure( szAddress, false );
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList failure processor

void CHostCacheList::OnFailure(const IN_ADDR* pAddress, uint16_t nPort, bool bRemove)
{
	CQuickLock oLock( m_pSection );

	CHostCacheHostPtr pHost = Find( pAddress );

	if ( pHost && ( ! nPort || pHost->m_nPort == nPort ) )
	{
		m_nCookie++;
		pHost->m_nFailures++;
		pHost->m_tFailure = static_cast< uint32_t >( time( NULL ) );
		pHost->m_bCheckedLocally = TRUE;

		if ( ! pHost->m_sAddress.empty() )
		{
			// Clear current IP address to re-resolve name later
			pHost->m_pAddress.s_addr = INADDR_ANY;
			IN6_SET_ADDR_UNSPECIFIED( &pHost->m_pAddressIPv6 );
		}

		if ( ! pHost->m_bPriority 
			&& ( bRemove || pHost->m_nFailures > Settings.Connection.FailureLimit ) 
			&& HostCache.EnoughServers( m_nProtocol ) )
			Remove( pHost );
	}
}

void CHostCacheList::OnFailure(const IN6_ADDR* pAddress, uint16_t nPort, bool bRemove)
{
	CQuickLock oLock( m_pSection );

	CHostCacheHostPtr pHost = Find( pAddress );

	if ( pHost && ( ! nPort || pHost->m_nPort == nPort ) )
	{
		m_nCookie++;
		pHost->m_nFailures++;
		pHost->m_tFailure = static_cast< uint32_t >( time( NULL ) );
		pHost->m_bCheckedLocally = TRUE;

		if ( ! pHost->m_sAddress.empty() )
		{
			// Clear current IP address to re-resolve name later
			pHost->m_pAddress.s_addr = INADDR_ANY;
			IN6_SET_ADDR_UNSPECIFIED( &pHost->m_pAddressIPv6 );
		}

		if ( ! pHost->m_bPriority && ( bRemove || pHost->m_nFailures > Settings.Connection.FailureLimit ) )
			Remove( pHost );
	}
}

void CHostCacheList::OnFailure(const wchar_t* szAddress, bool bRemove)
{
	CQuickLock oLock( m_pSection );

	CHostCacheHostPtr pHost = Find( szAddress );

	if ( ! pHost )
		// New host (for resolver)
		pHost = Add( szAddress );

	if ( pHost )
	{
		m_nCookie++;
		pHost->m_nFailures++;
		pHost->m_tFailure = static_cast< uint32_t >( time( NULL ) );

		if ( ! pHost->m_bPriority && ( bRemove || pHost->m_nFailures > Settings.Connection.FailureLimit ) )
			Remove( pHost );
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList failure processor

CHostCacheHostPtr CHostCacheList::OnSuccess(const IN_ADDR* pAddress, uint16_t nPort, bool bUpdate)
{
	CQuickLock oLock( m_pSection );

	CHostCacheHostPtr pHost = Add( const_cast< IN_ADDR* >( pAddress ), nPort );
	if ( pHost && ( ! nPort || pHost->m_nPort == nPort ) )
	{
		m_nCookie++;
		pHost->m_tFailure = 0;
		pHost->m_nFailures = 0;
		pHost->m_bCheckedLocally = TRUE;
		if ( bUpdate )
			Update( pHost, nPort );
	}
	return pHost;
}

CHostCacheHostPtr CHostCacheList::OnSuccess(const IN6_ADDR* pAddress, uint16_t nPort, bool bUpdate)
{
	CQuickLock oLock( m_pSection );

	CHostCacheHostPtr pHost = AddIPv6( const_cast< IN6_ADDR* >( pAddress ), nPort );
	if ( pHost && ( ! nPort || pHost->m_nPort == nPort ) )
	{
		m_nCookie++;
		pHost->m_tFailure = 0;
		pHost->m_nFailures = 0;
		pHost->m_bCheckedLocally = TRUE;
		if ( bUpdate )
			Update( pHost, nPort );
	}
	return pHost;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList prune old hosts

void CHostCacheList::PruneOldHosts(uint32_t tNow)
{
	CQuickLock oLock( m_pSection );

	uint32_t nCount = 0;

	for( CHostCacheIterator i = m_HostsTime.begin(); i != m_HostsTime.end(); )
	{
		CHostCacheHostPtr pHost = (*i);

		switch ( pHost->m_nProtocol )
		{
		case PROTOCOL_G2:
			if ( pHost->m_tAck && tNow > pHost->m_tAck + Settings.Gnutella2.QueryHostDeadline )
			{
				pHost->m_tAck = 0;

				m_nCookie++;
				pHost->m_nFailures++;
			}
			break;

		case PROTOCOL_BT:
			if ( pHost->m_tAck && tNow > pHost->m_tAck + Settings.BitTorrent.QueryHostDeadline )
			{
				pHost->m_tAck = 0;

				m_nCookie++;
				pHost->m_nFailures++;
			}
			break;

		case PROTOCOL_ED2K:
			if ( pHost->m_tAck && tNow > pHost->m_tAck + Settings.Connection.TimeoutHandshake )
			{
				pHost->m_tAck = 0;
				pHost->m_tFailure = pHost->m_tStats;

				m_nCookie++;
				pHost->m_nFailures++;
			}
			break;

		default:
			;
		}

		if ( nCount > 0 && !HostCache.EnoughServers( pHost->m_nProtocol, &nCount ) )
			nCount = 0; // Count hosts again

		if ( ! pHost->m_bPriority && 
			 ( pHost->m_nFailures > Settings.Connection.FailureLimit ||
			    pHost->IsExpired( tNow ) ) && HostCache.EnoughServers( pHost->m_nProtocol, &nCount ) )
		{
			i = Remove( pHost );
			nCount--;
		}
		else
			++i;
	}
}

//////////////////////////////////////////////////////////////////////
// Remove several oldest hosts

void CHostCacheList::PruneHosts()
{
	CQuickLock oLock( m_pSection );

	for( CHostCacheIndex::iterator i = m_HostsTime.end();
		m_HostsTime.size() > Settings.Gnutella.HostCacheSize && i != m_HostsTime.begin(); )
	{
		--i;
		CHostCacheHostPtr pHost = (*i);

		if ( ! pHost->m_bPriority )
		{
			i = m_HostsTime.erase( i );
			
			CHostCacheMapItr index = std::find_if( m_Hosts.begin(), m_Hosts.end(),
				[ pHost ]( const CHostCacheMapPair& _Pair ) { return is_host()( _Pair, pHost ); } );

			if ( index != m_Hosts.end() )
				m_Hosts.erase( index );
			else
			{
				CHostCacheMapItrIPv6 index = std::find_if( m_HostsIPv6.begin(), m_HostsIPv6.end(),
					[ pHost ]( const CHostCacheMapPairIPv6& _Pair ) { return is_host_ipv6()( _Pair, pHost ); } );

				if ( index != m_HostsIPv6.end() )
					m_HostsIPv6.erase( index );
			}

			delete pHost;
			m_nCookie++;
		}
	}

	for( CHostCacheIndex::iterator i = m_HostsTime.end();
		m_HostsTime.size() > Settings.Gnutella.HostCacheSize && i != m_HostsTime.begin(); )
	{
		--i;
		CHostCacheHostPtr pHost = (*i);

		i = m_HostsTime.erase( i );
			
		CHostCacheMapItr index = std::find_if( m_Hosts.begin(), m_Hosts.end(),
				[ pHost ]( const CHostCacheMapPair& _Pair ) { return is_host()( _Pair, pHost ); } );

		if ( index != m_Hosts.end() )
			m_Hosts.erase( index );
		else
		{
			CHostCacheMapItrIPv6 index = std::find_if( m_HostsIPv6.begin(), m_HostsIPv6.end(),
				[ pHost ]( const CHostCacheMapPairIPv6& _Pair ) { return is_host_ipv6()( _Pair, pHost ); } );

			if ( index != m_HostsIPv6.end() )
				m_HostsIPv6.erase( index );
		}

		delete pHost;
		m_nCookie++;
	}

	assert( m_Hosts.size() + m_HostsIPv6.size() == m_HostsTime.size() );
}

//////////////////////////////////////////////////////////////////////
// CHostCacheList XML serialization

void CHostCacheList::ToXML(tinyxml2::XMLElement* pNode)
{
	CQuickLock oLock( m_pSection );

	for ( CHostCacheIndex::iterator i = m_HostsTime.begin() ; i != m_HostsTime.end() ; ++i )
	{
		(*i)->ToXML( (pNode)->InsertNewChildElement( "host" ) );
	}
}

bool CHostCacheList::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	CQuickLock oLock( m_pSection );

	for ( const tinyxml2::XMLElement* pHostElem = pNode->FirstChildElement( "host" ) ; pHostElem ; pHostElem = pHostElem->NextSiblingElement( "host" ) )
	{
		CHostCacheHostPtr pHost = new CHostCacheHost( m_nProtocol );
		if ( pHost == NULL )
			continue;
		if ( ! pHost->FromXML( pHostElem ) )
		{
			delete pHost;
			continue;
		}

		if ( ! pHost->IsIPv6Host() )
		{	// IPv4
			if ( ! Security.IsDenied( &pHost->m_pAddress ) &&
				 ! Find( &pHost->m_pAddress ) &&
				 ! Find( pHost->m_sAddress.c_str() ) )
			{
				m_Hosts.insert( CHostCacheMapPair( pHost->m_pAddress, pHost ) );
				m_HostsTime.insert( pHost );
			}
			else
				delete pHost;
		}
		else
		{	// IPv6
			if ( ! Security.IsDenied( &pHost->m_pAddressIPv6 ) &&
				 ! Find( &pHost->m_pAddressIPv6 ) &&
				 ! Find( pHost->m_sAddress.c_str() ) )
			{
				m_HostsIPv6.insert( CHostCacheMapPairIPv6( pHost->m_pAddressIPv6, pHost ) );
				m_HostsTime.insert( pHost );
			}
			else
				delete pHost;
		}
	}

	PruneHosts();

	m_nCookie++;

	return true;
}

int32_t CHostCache::Import(const wchar_t* pszFile, BOOL bFreshOnly)
{
	int32_t nImported = 0;

	wprintf( L"Looking for: %s\n", pszFile );

	// 原 CFileFind 枚举 → Win32 FindFirstFile（MFC 移除阶段 6）。
	WIN32_FIND_DATA wfd;
	HANDLE hFind = ::FindFirstFile( pszFile, &wfd );
	if ( hFind != INVALID_HANDLE_VALUE )
	{
		std::wstring strDir( pszFile );
		int32_t nSlash = strDir.rfind(  L'\\'  );
		if ( nSlash < 0 ) nSlash = strDir.rfind(  L'/'  );
		strDir = ( nSlash >= 0 ) ? strDir.substr( 0,  nSlash + 1  ) : std::wstring();

		do
		{
			if ( wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY )
				continue;

			const std::wstring strPath = strDir + wfd.cFileName;
			const wchar_t* szExt = PathFindExtension( strPath.c_str() );

		// Ignore too old file
		if ( bFreshOnly && ! IsFileNewerThan( strPath.c_str(), 90ull * 24 * 60 * 60 * 1000 ) ) // 90 days
		{
			wprintf( L"Ignoring too old file: %s\n", strPath.c_str() );
			continue;
		}

		CRazaFile pFile;
		if ( ! pFile.Open( strPath.c_str(), CRazaFile::modeRead | CRazaFile::shareDenyWrite | CRazaFile::osSequentialScan ) )
		{
			wprintf( L"Failed to open file: %s\n", strPath.c_str() );
			continue;
		}

		if ( _wcsicmp( szExt, L".bz2" ) == 0 )
		{
			wprintf( L"Importing DC++ Hub List file: %s\n", strPath.c_str() );

			nImported = ImportHubList( &pFile );
		}
		else if ( _wcsicmp( szExt, L".met" ) == 0 )
		{
			wprintf( L"Importing Server.met file: %s\n", strPath.c_str() );

			nImported = ImportMET( &pFile );
		}
		else if ( _wcsicmp( szExt, L".dat" ) == 0 )
		{
			wprintf( L"Importing Kademlia Nodes file: %s\n", strPath.c_str() );

			nImported = ImportNodes( &pFile );
		}
		}
		while ( ::FindNextFile( hFind, &wfd ) );
		::FindClose( hFind );
	}

	if ( nImported )
		Save();

	return nImported;
}

int32_t CHostCache::ImportHubList(CRazaFile* pFile)
{
	uint32_t nSize = (uint32_t)pFile->GetLength();

	CBuffer pBuffer;
	if ( ! pBuffer.EnsureBuffer( nSize ) )
		// Out of memory
		return 0;

	if ( pFile->Read( pBuffer.GetData(), nSize ) != nSize )
		// File error
		return 0;
	pBuffer.m_nLength = nSize;

	if ( ! RazaCompression::UnBZip( pBuffer ) )
		// Decompression error
		return 0;

	std::wstring strEncoding;
	std::unique_ptr< CXMLElement > pHublist ( CXMLElement::FromString(
		pBuffer.ReadString( pBuffer.m_nLength ).c_str(), TRUE, &strEncoding ) );
	if ( _wcsicmp( strEncoding.c_str(), L"utf-8" ) == 0 )
		// Reload as UTF-8
		pHublist.reset( CXMLElement::FromString(
			pBuffer.ReadString( pBuffer.m_nLength, CP_UTF8 ).c_str(), TRUE ) );
	if ( ! pHublist.get() )
		// XML decoding error
		return FALSE;

	if ( ! pHublist->IsNamed( L"Hublist" ) )
		// Invalid XML file format
		return FALSE;

	CXMLElement* pHubs = pHublist->GetFirstElement();
	if ( !  pHubs || ! pHubs->IsNamed( L"Hubs" ) )
		// Invalid XML file format
		return FALSE;

	int32_t nHubs = 0;
	for ( POSITION pos = pHubs->GetElementIterator() ; pos ; )
	{
		CXMLElement* pHub = pHubs->GetNextElement( pos );
		if ( pHub->IsNamed( L"Hub" ) )
		{
			std::wstring sAddress = pHub->GetAttributeValue( L"Address" );
			if ( _wcsnicmp( sAddress.c_str(), L"dchub://", 8 ) == 0 )
				sAddress = sAddress.substr( std::min( size_t(  8  ), sAddress.size() ) );
			else if ( _wcsnicmp( sAddress.c_str(), L"adc://", 6 ) == 0 )
				// Skip ADC-hubs
				continue;
			else if ( _wcsnicmp( sAddress.c_str(), L"adcs://", 7 ) == 0 )
				// Skip ADCS-hubs
				continue;

			int32_t nUsers = _wtoi( pHub->GetAttributeValue( L"Users" ).c_str() );
			int32_t nMaxusers = _wtoi( pHub->GetAttributeValue( L"Maxusers" ).c_str() );

			CQuickLock oLock( DC.m_pSection );
			CHostCacheHostPtr pServer = DC.Add( NULL, protocolPorts[ PROTOCOL_DC ], NULL, 0,
				protocolNames[ PROTOCOL_DC ], 0, nUsers, nMaxusers, sAddress.c_str() );
			if ( pServer )
			{
				pServer->m_sName = pHub->GetAttributeValue( L"Name" );
				pServer->m_sDescription = pHub->GetAttributeValue( L"Description" );
				nHubs ++;
			}
		}
	}

	return nHubs;
}

int32_t CHostCache::ImportMET(CRazaFile* pFile)
{
	uint8_t nVersion = 0;
	pFile->Read( &nVersion, sizeof(nVersion) );
	if ( nVersion != 0xE0 &&
		 nVersion != ED2K_MET &&
		 nVersion != ED2K_MET_I64TAGS ) return 0;

	int32_t nServers = 0;
	uint32_t nCount = 0;

	pFile->Read( &nCount, sizeof(nCount) );

	while ( nCount-- > 0 )
	{
		IN_ADDR pAddress;
		uint16_t nPort;
		uint32_t nTags;

		if ( pFile->Read( &pAddress, sizeof(pAddress) ) != sizeof(pAddress) ) break;
		if ( pFile->Read( &nPort, sizeof(nPort) ) != sizeof(nPort) ) break;
		if ( pFile->Read( &nTags, sizeof(nTags) ) != sizeof(nTags) ) break;

		CQuickLock oLock( eDonkey.m_pSection );
		CHostCacheHostPtr pServer = eDonkey.Add( &pAddress, nPort );

		while ( nTags-- > 0 )
		{
			CEDTag pTag;
			if ( ! pTag.Read( pFile ) ) break;
			if ( pServer == NULL ) continue;

			if ( pTag.Check( ED2K_ST_SERVERNAME, ED2K_TAG_STRING ) )
			{
				pServer->m_sName = pTag.m_sValue;
			}
			else if ( pTag.Check( ED2K_ST_DESCRIPTION, ED2K_TAG_STRING ) )
			{
				pServer->m_sDescription = pTag.m_sValue;
			}
			else if ( pTag.Check( ED2K_ST_MAXUSERS, ED2K_TAG_INT ) )
			{
				pServer->m_nUserLimit = (uint32_t)pTag.m_nValue;
			}
			else if ( pTag.Check( ED2K_ST_MAXFILES, ED2K_TAG_INT ) )
			{
				pServer->m_nFileLimit = (uint32_t)pTag.m_nValue;
			}
			else if ( pTag.Check( ED2K_ST_UDPFLAGS, ED2K_TAG_INT ) )
			{
				pServer->m_nUDPFlags = (uint32_t)pTag.m_nValue;
			}
		}

		nServers++;
	}

	return nServers;
}

int32_t CHostCache::ImportNodes(CRazaFile* pFile)
{
	int32_t nServers = 0;
	uint32_t nVersion = 0;

	uint32_t nCount;
	if ( pFile->Read( &nCount, sizeof( nCount ) ) != sizeof( nCount ) )
		return 0;
	if ( nCount == 0 )
	{
		// New format
		if ( pFile->Read( &nVersion, sizeof( nVersion ) ) != sizeof( nVersion ) )
			return 0;
		if ( nVersion == 1 )
		{
			if ( pFile->Read( &nCount, sizeof( nCount ) ) != sizeof( nCount ) )
				return 0;
		}
		else
			// Unknown format
			return 0;
	}
	while ( nCount-- > 0 )
	{
		Hashes::Guid oGUID;
		if ( pFile->Read( &oGUID[0], oGUID.byteCount ) != oGUID.byteCount )
			break;
		oGUID.validate();
		IN_ADDR pAddress;
		if ( pFile->Read( &pAddress, sizeof( pAddress ) ) != sizeof( pAddress ) )
			break;
		pAddress.s_addr = ntohl( pAddress.s_addr );
		uint16_t nUDPPort;
		if ( pFile->Read( &nUDPPort, sizeof( nUDPPort ) ) != sizeof( nUDPPort ) )
			break;
		uint16_t nTCPPort;
		if ( pFile->Read( &nTCPPort, sizeof( nTCPPort ) ) != sizeof( nTCPPort ) )
			break;
		uint8_t nKADVersion = 0;
		uint8_t nType = 0;
		if ( nVersion == 1 )
		{
			if ( pFile->Read( &nKADVersion, sizeof( nKADVersion ) ) != sizeof( nKADVersion ) )
				break;
		}
		else
		{
			if ( pFile->Read( &nType, sizeof( nType ) ) != sizeof( nType ) )
				break;
		}
		if ( nType < 4 )
		{
			CQuickLock oLock( Kademlia.m_pSection );
			CHostCacheHostPtr pCache = Kademlia.Add( &pAddress, nTCPPort );
			if ( pCache )
			{
				pCache->m_oGUID = oGUID;
				pCache->m_sDescription = oGUID.toString();
				pCache->m_nUDPPort = nUDPPort;
				pCache->m_nKADVersion = nKADVersion;
				nServers++;
			}
		}
	}

	return nServers;
}

bool CHostCache::EnoughServers(PROTOCOLID nProtocol, uint32_t* pCount) const
{
	switch ( nProtocol )
	{
	case PROTOCOL_G1:
		if ( Settings.Gnutella1.EnableToday )
		{
			if ( pCount && *pCount > 0 )
				return *pCount > 20;
			else if ( pCount )
				return ( *pCount = Gnutella1.CountHosts( TRUE ) ) > 20;
			else
				return Gnutella1.CountHosts( TRUE ) > 20;
		}
		return true;
	case PROTOCOL_G2:
		if ( Settings.Gnutella2.EnableToday )
		{
			if ( pCount && *pCount > 0 )
				return *pCount > 25;
			else if ( pCount )
				return ( *pCount = Gnutella2.CountHosts( TRUE ) ) > 25;
			else
				return Gnutella2.CountHosts( TRUE ) > 25;
		}
		return true;
	case PROTOCOL_ED2K:
		if ( Settings.eDonkey.EnableToday )
		{
			if ( pCount && *pCount > 0 )
				return true;
			else if ( pCount )
				return ( *pCount = eDonkey.CountHosts( TRUE ) ) > 0;
			else
				return eDonkey.CountHosts( TRUE ) > 0;
		}
		return true;
	case PROTOCOL_DC:
		if ( Settings.DC.EnableToday )
		{
			if ( pCount && *pCount > 0 )
				return true;
			else if ( pCount )
				return ( *pCount = DC.CountHosts( TRUE ) ) > 0;
			else
				return DC.CountHosts( TRUE ) > 0;
		}
		return true;
	case PROTOCOL_BT:
		if ( Settings.BitTorrent.EnableToday )
		{
			if ( pCount && *pCount > 0 )
				return true;
			else if ( pCount )
				return ( *pCount = BitTorrent.CountHosts( TRUE ) ) > 0;
			else
				return BitTorrent.CountHosts( TRUE ) > 0;
		}
		return true;
	default:
		return true;
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCache Check Minimum Servers

bool CHostCache::CheckMinimumServers(PROTOCOLID nProtocol)
{
#ifdef LAN_MODE
	if ( nProtocol != PROTOCOL_G2 )
		// Skip everything except G2 in LAN_MODE
		return true;
#endif // LAN_MODE

	if ( EnoughServers( nProtocol ) )
		return true;

	// Load default server list (if necessary)
	int32_t nImported = LoadDefaultServers( nProtocol );

	const static std::wstring sRootPathes[] =
	{
		theApp.GetAppDataFolder()
	};

	// Get the server list from eMule (mods) if possible
	if ( nProtocol == PROTOCOL_ED2K )
	{
		const static const wchar_t* sServerMetPathes[] =
		{
			{ L"\\Neo Mule\\config\\server.met" },
			{ L"\\Neo Mule\\server.met" },
			{ L"\\aMule\\config\\server.met" },
			{ L"\\aMule\\server.met" },
			{ L"\\eMule\\config\\server.met" },
			{ L"\\eMule\\server.met" },
			{ L"\\hebMule\\config\\server.met" },
			{ L"\\hebMule\\server.met" }
		};

		for ( int32_t i = 0; i < _countof( sRootPathes ); ++i )
			for ( int32_t j = 0; j < _countof( sServerMetPathes ); ++j )
				nImported += Import( ( sRootPathes[ i ] + sServerMetPathes[ j ] ).c_str(), TRUE );
	}
	// Get the hub list from DC++ (mods) if possible
	else if ( nProtocol == PROTOCOL_DC )
	{
		const static const wchar_t* sHubListPathes[] =
		{
			{ L"\\AirDC++\\HubLists\\*.xml.bz2" },
			{ L"\\ApexDC++\\HubLists\\*.xml.bz2" },
			{ L"\\DC++\\HubLists\\*.xml.bz2" },
			{ L"\\EiskaltDC++\\HubLists\\*.xml.bz2" },
			{ L"\\FlylinkDC++\\HubLists\\*.xml.bz2" },
			{ L"\\PeLinkDC\\Settings\\HubLists\\*.xml.bz2" }
		};

		for ( int32_t i = 0; i < _countof( sRootPathes ); ++i )
			for ( int32_t j = 0; j < _countof( sHubListPathes ); ++j )
				nImported += Import( ( sRootPathes[ i ] + sHubListPathes[ j ] ).c_str(), TRUE );
	}

	wprintf( L"Imported %d new servers.\n", nImported );

	return EnoughServers( nProtocol );
}

//////////////////////////////////////////////////////////////////////
// CHostCache Default servers import

int32_t CHostCache::LoadDefaultServers(PROTOCOLID nProtocol)
{
	int32_t nServers = 0;
	std::wstring strFile = Settings.General.Path + L"\\Data\\DefaultServers.dat";

	auto ProcessServerLine = [&]( std::wstring strLine ) -> void
	{
		strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) ), strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( strLine.length() < 9 )
			 // Blank comment line
			return;

		const wchar_t* szServer = strLine.c_str();
		if ( *szServer == L'#' )
			// Comment line
			return;

		BOOL bPriority = FALSE;
		if ( *szServer == L'P' )
		{
			bPriority = TRUE;
			++szServer;
		}

		CHostCacheList* pCache = NULL;
		switch ( *szServer )
		{
		case L'L':
			pCache = &Gnutella1;
			++szServer;
			break;
		case L'G':
			pCache = &Gnutella2;
			++szServer;
			break;
		case L' ':	// compatibility
		case L'E':	// new way
			pCache = &eDonkey;
			++szServer;
			break;
		case L'B':
			pCache = &BitTorrent;
			++szServer;
			break;
		case L'K':
			pCache = &Kademlia;
			++szServer;
			break;
		case L'D':
			pCache = &DC;
			++szServer;
			break;
		}
		if ( ! pCache )
			// Unknown protocol
			return;

		if ( ! ( nProtocol == PROTOCOL_ANY || nProtocol == pCache->m_nProtocol ) )
			// Unneeded protocol
			return;

		for ( ; *szServer == L' '; ++szServer );

		CQuickLock oLock( pCache->m_pSection );
		if ( CHostCacheHostPtr pServer = pCache->Add( szServer ) )
		{
			pServer->m_bPriority = bPriority;
			nServers++;
		}
	};

	// New format: semantic XML document
	if ( PathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument oDoc;
		if ( oDoc.LoadFile( Conv::Utf8( strFile ).c_str() ) == tinyxml2::XML_SUCCESS )
		{
			const tinyxml2::XMLElement* pRoot = oDoc.RootElement();
			if ( pRoot != NULL && _stricmp( pRoot->Name(), "servers" ) == 0 )
			{
				wprintf( L"Loading default server list for %s: %s\n", protocolNames[ nProtocol ], strFile.c_str() );

				for ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "server" ) ; pElem ; pElem = pElem->NextSiblingElement( "server" ) )
				{
					const char* pszType = pElem->Attribute( "type" );
					const char* pszHost = pElem->Attribute( "host" );
					if ( pszHost == NULL )
						pszHost = pElem->GetText();
					if ( pszType == NULL || !*pszType || pszHost == NULL || !*pszHost )
						continue;

					std::wstring strLine;
					if ( pElem->BoolAttribute( "priority", false ) )
						strLine += L'P';
					strLine += (wchar_t)pszType[ 0 ];
					strLine += L' ';
					strLine += Conv::Wide( pszHost );
					ProcessServerLine( strLine );
				}

				return nServers;
			}
		}
	}

	// Legacy text format
	CRazaStdioFile pFile;
	if ( pFile.Open( strFile.c_str(), CRazaFile::modeRead | CRazaFile::shareDenyWrite | CRazaFile::osSequentialScan ) )
	{
		wprintf( L"Loading default server list for %s: %s\n", protocolNames[ nProtocol ], strFile.c_str() );

		for (;;)
		{
			std::wstring strLine;
			if ( ! pFile.ReadString( strLine ) )
				// End of file
				break;

			ProcessServerLine( strLine );
		}
	}

	return nServers;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost construction

CHostCacheHost::CHostCacheHost(PROTOCOLID nProtocol) :
	m_nProtocol( nProtocol ),
	m_nPort(0),
	m_nUDPPort(0),
	m_pVendor(NULL),
	m_bPriority(FALSE),
	m_nUserCount(0),
	m_nUserLimit(0),
	m_nFileLimit(0),
	m_nTCPFlags(0),
	m_nUDPFlags(0),
	m_tAdded( GetTickCount() ),
	m_tSeen(0),
	m_tRetryAfter(0),
	m_tConnect(0),
	m_tQuery(0),
	m_tAck(0),
	m_tStats(0),
	m_tFailure(0),
	m_nFailures(0),
	m_nDailyUptime(0),
	m_tKeyTime(0),
	m_nKeyValue(0),
	m_nKeyHost(0),
	m_bCheckedLocally(FALSE),
	// Attributes: DHT
	m_bDHT(FALSE),
	// Attributes: Kademlia
	m_nKADVersion(0)
{
	m_pAddress.s_addr = INADDR_ANY;
	IN6_SET_ADDR_UNSPECIFIED( &m_pAddressIPv6 );

	// 10 sec cooldown to avoid neighbor add-remove oscillation
	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
	case PROTOCOL_G2:
		m_tConnect = tNow - Settings.Gnutella.ConnectThrottle + 10;
		break;
	case PROTOCOL_ED2K:
		m_tConnect = tNow - Settings.eDonkey.QueryThrottle + 10;
		break;
	default:
		;
	}
}

uint32_t CHostCacheHost::Seen() const
{
	return m_tSeen;
}

std::wstring CHostCacheHost::Address() const
{
	if ( m_pAddress.s_addr != INADDR_ANY )
		return WideFromAscii( inet_ntoa( m_pAddress  ) );
	else if( IsIPv6Host() )
		return IPv6ToString( &m_pAddressIPv6, true );
	else
		return m_sAddress;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost XML serialization

static std::wstring HostCacheFormatIPv4(const IN_ADDR& addr)
{
	const uint8_t* pBytes = (const uint8_t*)&addr;
	std::wstring strValue;
	strValue = std::format( L"{}.{}.{}.{}",  pBytes[0],  pBytes[1],  pBytes[2],  pBytes[3]  );
	return strValue;
}

static void HostCacheParseIPv4(const std::wstring& strValue, IN_ADDR& addr)
{
	uint32_t nA = 0, nB = 0, nC = 0, nD = 0;
	if ( swscanf_s( strValue.c_str(), L"%u.%u.%u.%u", &nA, &nB, &nC, &nD ) == 4 &&
		nA < 256 && nB < 256 && nC < 256 && nD < 256 )
	{
		uint8_t* pBytes = (uint8_t*)&addr;
		pBytes[0] = (uint8_t)nA;
		pBytes[1] = (uint8_t)nB;
		pBytes[2] = (uint8_t)nC;
		pBytes[3] = (uint8_t)nD;
	}
	else
	{
		addr.s_addr = 0;
	}
}

static std::wstring HostCacheFormatTime(uint32_t tValue)
{
	time_t tTime = (time_t)tValue;
	tm oTime = {};
	if ( gmtime_s( &oTime, &tTime ) != 0 )
		return std::wstring();

	std::wstring strValue;
	strValue = std::format( L"{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", 
		oTime.tm_year + 1900,  oTime.tm_mon + 1,  oTime.tm_mday, 
		oTime.tm_hour,  oTime.tm_min,  oTime.tm_sec  );
	return strValue;
}

static uint32_t HostCacheParseTime(const std::wstring& strValue)
{
	if ( strValue.empty() )
		return 0;

	int32_t nYear = 0, nMonth = 0, nDay = 0, nHour = 0, nMinute = 0, nSecond = 0;
	if ( swscanf_s( strValue.c_str(), L"%d-%d-%dT%d:%d:%d",
		&nYear, &nMonth, &nDay, &nHour, &nMinute, &nSecond ) != 6 )
		return 0;
	if ( nYear < 1970 || nMonth < 1 || nMonth > 12 || nDay < 1 || nDay > 31 )
		return 0;

	tm oTime = {};
	oTime.tm_year = nYear - 1900;
	oTime.tm_mon = nMonth - 1;
	oTime.tm_mday = nDay;
	oTime.tm_hour = nHour;
	oTime.tm_min = nMinute;
	oTime.tm_sec = nSecond;

	const time_t tValue = _mkgmtime( &oTime );
	return ( tValue == (time_t)-1 ) ? 0 : (uint32_t)tValue;
}

static void HostCachePutTime(tinyxml2::XMLElement* pNode, const char* pszName, uint32_t tValue)
{
	if ( tValue != 0 )
		{ std::string strVal = Conv::Utf8( HostCacheFormatTime( tValue ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( pszName, strVal.c_str() ); };
}

static uint32_t HostCacheGetTime(const tinyxml2::XMLElement* pNode, const char* pszName)
{
	return HostCacheParseTime( Conv::Wide( (pNode)->Attribute( pszName ) ) );
}

void CHostCacheHost::ToXML(tinyxml2::XMLElement* pNode) const
{
	if ( m_pAddress.s_addr != 0 )
		(pNode)->SetAttribute( "ipv4", Conv::Utf8( HostCacheFormatIPv4( m_pAddress ) ).c_str() );
	if ( IsIPv6Host() )
		{ std::string strVal = Conv::Utf8( IPv6ToString( &m_pAddressIPv6, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "ipv6", strVal.c_str() ); };

	(pNode)->SetAttribute( "port", (uint32_t)m_nPort );
	(pNode)->SetAttribute( "udpPort", (uint32_t)m_nUDPPort );
	// m_tAdded is a GetTickCount() value (ms since boot), not a wall clock time
	(pNode)->SetAttribute( "addedTicks", (uint32_t)m_tAdded );
	HostCachePutTime( pNode, "seen", m_tSeen );
	HostCachePutTime( pNode, "retryAfter", m_tRetryAfter );
	if ( m_pVendor != NULL )
		{ std::string strVal = Conv::Utf8( m_pVendor->m_sCode ); if ( !strVal.empty() ) (pNode)->SetAttribute( "vendor", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sDescription ); if ( !strVal.empty() ) (pNode)->SetAttribute( "description", strVal.c_str() ); };
	(pNode)->SetAttribute( "userCount", (uint32_t)m_nUserCount );
	(pNode)->SetAttribute( "userLimit", (uint32_t)m_nUserLimit );
	(pNode)->SetAttribute( "priority", m_bPriority != FALSE );
	(pNode)->SetAttribute( "fileLimit", (uint32_t)m_nFileLimit );
	(pNode)->SetAttribute( "tcpFlags", (uint32_t)m_nTCPFlags );
	(pNode)->SetAttribute( "udpFlags", (uint32_t)m_nUDPFlags );
	HostCachePutTime( pNode, "stats", m_tStats );

	(pNode)->SetAttribute( "keyValue", (uint32_t)m_nKeyValue );
	if ( m_nKeyValue != 0 )
	{
		HostCachePutTime( pNode, "keyTime", m_tKeyTime );
		(pNode)->SetAttribute( "keyHost", (uint32_t)m_nKeyHost );
		if ( IsIPv6KeyHost() )
			{ std::string strVal = Conv::Utf8( IPv6ToString( &m_nKeyHostIPv6, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "keyHostIPv6", strVal.c_str() ); };
	}

	HostCachePutTime( pNode, "failure", m_tFailure );
	(pNode)->SetAttribute( "failures", (uint32_t)m_nFailures );
	(pNode)->SetAttribute( "checkedLocally", m_bCheckedLocally != FALSE );
	(pNode)->SetAttribute( "dailyUptime", (uint32_t)m_nDailyUptime );
	{ std::string strVal = Conv::Utf8( m_sCountry ); if ( !strVal.empty() ) (pNode)->SetAttribute( "country", strVal.c_str() ); };
	(pNode)->SetAttribute( "dht", m_bDHT != FALSE );
	if ( m_oBtGUID ) (pNode)->SetAttribute( "btGuid", Conv::Utf8( (m_oBtGUID).toString< Hashes::base16Encoding >() ).c_str() );
	if ( m_oGUID ) (pNode)->SetAttribute( "guid", Conv::Utf8( (m_oGUID).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "kadVersion", (uint32_t)m_nKADVersion );
	HostCachePutTime( pNode, "connect", m_tConnect );
	{ std::string strVal = Conv::Utf8( m_sUser ); if ( !strVal.empty() ) (pNode)->SetAttribute( "user", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sPass ); if ( !strVal.empty() ) (pNode)->SetAttribute( "pass", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sAddress ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };
}

bool CHostCacheHost::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	std::wstring strValue = Conv::Wide( (pNode)->Attribute( "ipv4" ) );
	if ( ! strValue.empty() )
		HostCacheParseIPv4( strValue, m_pAddress );

	strValue = Conv::Wide( (pNode)->Attribute( "ipv6" ) );
	if ( ! strValue.empty() )
	{
		IN6_ADDR oAddress = IN6_ADDR();
		if ( IPv6FromString( strValue, &oAddress ) )
			m_pAddressIPv6 = oAddress;
	}

	m_nPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "port" );
	m_nUDPPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "udpPort" );
	m_tAdded = (uint32_t)(pNode)->UnsignedAttribute( "addedTicks" );

	m_tSeen = HostCacheGetTime( pNode, "seen" );
	const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( m_tSeen > tNow )
		m_tSeen = tNow;

	m_tRetryAfter = HostCacheGetTime( pNode, "retryAfter" );

	strValue = Conv::Wide( (pNode)->Attribute( "vendor" ) );
	if ( ! strValue.empty() )
		m_pVendor = VendorCache.Lookup( strValue.c_str() );

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_sDescription = Conv::Wide( (pNode)->Attribute( "description" ) );
	m_nUserCount = (uint32_t)(pNode)->UnsignedAttribute( "userCount" );
	m_nUserLimit = (uint32_t)(pNode)->UnsignedAttribute( "userLimit" );
	m_bPriority = (pNode)->BoolAttribute( "priority", false ) ? TRUE : FALSE;
	m_nFileLimit = (uint32_t)(pNode)->UnsignedAttribute( "fileLimit" );
	m_nTCPFlags = (uint32_t)(pNode)->UnsignedAttribute( "tcpFlags" );
	m_nUDPFlags = (uint32_t)(pNode)->UnsignedAttribute( "udpFlags" );
	m_tStats = HostCacheGetTime( pNode, "stats" );

	m_nKeyValue = (uint32_t)(pNode)->UnsignedAttribute( "keyValue" );
	if ( m_nKeyValue != 0 )
	{
		m_tKeyTime = HostCacheGetTime( pNode, "keyTime" );
		m_nKeyHost = (uint32_t)(pNode)->UnsignedAttribute( "keyHost" );
		strValue = Conv::Wide( (pNode)->Attribute( "keyHostIPv6" ) );
		if ( ! strValue.empty() )
		{
			IN6_ADDR oAddress = IN6_ADDR();
			if ( IPv6FromString( strValue, &oAddress ) )
				m_nKeyHostIPv6 = oAddress;
		}
	}

	m_tFailure = HostCacheGetTime( pNode, "failure" );
	m_nFailures = (uint32_t)(pNode)->UnsignedAttribute( "failures" );
	m_bCheckedLocally = (pNode)->BoolAttribute( "checkedLocally", false ) ? TRUE : FALSE;
	m_nDailyUptime = (uint32_t)(pNode)->UnsignedAttribute( "dailyUptime" );
	m_sCountry = Conv::Wide( (pNode)->Attribute( "country" ) );
	m_bDHT = (pNode)->BoolAttribute( "dht", false ) ? TRUE : FALSE;
	{ const char* pszHash = (pNode)->Attribute( "btGuid" ); if ( pszHash && *pszHash ) (m_oBtGUID).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_oBtGUID.validate();
	{ const char* pszHash = (pNode)->Attribute( "guid" ); if ( pszHash && *pszHash ) (m_oGUID).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_oGUID.validate();
	m_nKADVersion = (uint8_t)(uint32_t)(pNode)->UnsignedAttribute( "kadVersion" );
	m_tConnect = HostCacheGetTime( pNode, "connect" );
	m_sUser = Conv::Wide( (pNode)->Attribute( "user" ) );
	m_sPass = Conv::Wide( (pNode)->Attribute( "pass" ) );
	m_sAddress = Conv::Wide( (pNode)->Attribute( "address" ) );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost update

bool CHostCacheHost::Update(uint16_t nPort, uint32_t tSeen, const wchar_t* pszVendor, uint32_t nUptime, uint32_t nCurrentLeaves, uint32_t nLeafLimit)
{
	bool bChanged = FALSE;

	if ( nPort )
	{
		m_nUDPPort = m_nPort = nPort;

		if ( m_nProtocol == PROTOCOL_ED2K )
			m_nUDPPort += 4;
	}

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	if ( ! tSeen || tSeen > tNow )
	{
		tSeen = tNow;
	}
	if ( m_tSeen < tSeen )
	{
		m_tSeen = tSeen;
		bChanged = true;
	}

	if ( nUptime )
	{
		m_nDailyUptime = nUptime;
	}

	if ( nCurrentLeaves )
	{
		m_nUserCount = nCurrentLeaves;
	}

	if ( nLeafLimit )
	{
		m_nUserLimit = nLeafLimit;
	}

	if ( pszVendor != NULL )
	{
		std::wstring strVendorCode(pszVendor);
		strVendorCode.erase( 0, strVendorCode.find_first_not_of( L" \t\r\n" ) ), strVendorCode.erase( strVendorCode.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( ( m_pVendor == NULL || m_pVendor->m_sCode != strVendorCode ) &&
			strVendorCode.length() != 0 )
		{
			m_pVendor = VendorCache.Lookup( strVendorCode.c_str() );
		}
	}
	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost connection setup

bool CHostCacheHost::ConnectTo(BOOL bAutomatic)
{
	m_tConnect = static_cast< uint32_t >( time( NULL ) );

	if ( m_pAddress.s_addr != INADDR_ANY )
		return Neighbours.ConnectTo( m_pAddress, m_nPort, m_nProtocol, bAutomatic ) != NULL;
	else if ( IsIPv6Host() )
		return Neighbours.ConnectTo( m_pAddressIPv6, m_nPort, m_nProtocol, bAutomatic ) != NULL;

	m_tConnect += 30; // Throttle for 30 seconds
	return Network.ConnectTo( m_sAddress.c_str(), m_nPort, m_nProtocol ) != FALSE;
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost string

std::wstring CHostCacheHost::ToString(const bool bLong) const
{
	std::wstring str;
	if ( bLong )
	{
		time_t tSeen = m_tSeen;
		tm time = {};
		if ( gmtime_s( &time, &tSeen ) == 0 )
		{
			str = std::format( L"{}:{} {:04}-{:02}-{:02}T{:02}:{:02}Z", 
				WideFromAscii( inet_ntoa( m_pAddress  ) ).c_str(),  m_nPort, 
				time.tm_year + 1900,  time.tm_mon + 1,  time.tm_mday, 
				time.tm_hour,  time.tm_min  ); // 2002-04-30T08:30Z
			return str;
		}
	}
	str = std::format( L"{}:{}", 
		WideFromAscii( inet_ntoa( m_pAddress  ) ).c_str(),  m_nPort  );
	return str;
}

bool CHostCacheHost::IsExpired(const uint32_t tNow) const
{
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		return m_tSeen && ( tNow > m_tSeen + Settings.Gnutella1.HostExpire );
	case PROTOCOL_G2:
		return m_tSeen && ( tNow > m_tSeen + Settings.Gnutella2.HostExpire );
	case PROTOCOL_ED2K:
	case PROTOCOL_DC:
		return false;	// Never
	case PROTOCOL_BT:
		return m_tSeen && ( tNow > m_tSeen + Settings.BitTorrent.HostExpire );
	case PROTOCOL_KAD:
		return m_tSeen && ( tNow > m_tSeen + 24 * 60 * 60 ); // TODO: Add Kademlia setting
	default:
		return false;
	}
}

bool CHostCacheHost::IsThrottled(uint32_t tNow) const
{
	// Don't overload network name resolver
	if ( m_pAddress.s_addr == INADDR_ANY && Network.GetResolveCount() > 3 )
		return true;

	if ( tNow < m_tConnect + Settings.Connection.ConnectThrottle / 1000 )
		return true;

	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
	case PROTOCOL_G2:
		return ( tNow < m_tConnect + Settings.Gnutella.ConnectThrottle );
	case PROTOCOL_ED2K:
		return ( tNow < m_tConnect + Settings.eDonkey.QueryThrottle );
	case PROTOCOL_BT:
		return ( tNow < m_tConnect + Settings.BitTorrent.ConnectThrottle );
	default:
		return false;
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost connection test

bool CHostCacheHost::CanConnect(uint32_t tNow) const
{
	// Don't connect to self
	if ( Settings.Connection.IgnoreOwnIP && Network.IsSelfIP( m_pAddress ) ) return false;

	uint32_t nCount = 0;

	return
		// Let failed host rest some time...
		( ! m_tFailure || ( tNow >= m_tFailure + Settings.Connection.FailurePenalty ) ) &&
		// ...and we lost no hope on this host...
		( m_nFailures <= Settings.Connection.FailureLimit || ! HostCache.EnoughServers( m_nProtocol, &nCount ) ) &&
		// ...and host isn't expired...
		( m_bPriority || ! IsExpired( tNow ) || ! HostCache.EnoughServers( m_nProtocol, &nCount ) ) &&
		// ...and make sure we reconnect not too fast...
		( ! IsThrottled( tNow ) );
		// ...then we can connect!
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost quote test

bool CHostCacheHost::CanQuote(const uint32_t tNow) const
{
	return
		// A host isn't dead...
		( m_nFailures == 0 ) &&
		// ...and host isn't expired...
		( ! IsExpired( tNow ) ) &&
		// ...and we checked this host...
		( m_nUserLimit > 0 && m_bCheckedLocally );
		// ...then we can tell about it to others!
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost query test

// Can we UDP query this host? (G2/ed2k)
bool CHostCacheHost::CanQuery(uint32_t tNow) const
{
	switch ( m_nProtocol )
	{
	case PROTOCOL_G2:
		// Must support G2
		if ( ! Settings.Gnutella2.EnableToday ) return false;

		// Must not be waiting for an ack
		if ( 0 != m_tAck ) return false;

		// Must be a recently seen (current) host
		if ( tNow > m_tSeen + Settings.Gnutella2.HostCurrent ) return false;

		// Retry After
		if ( 0 != m_tRetryAfter && tNow < m_tRetryAfter ) return false;

		// Online
		if ( ! Network.IsConnected() ) return false;

		// If haven't queried yet, its ok
		if ( 0 == m_tQuery ) return true;

		// Don't query too fast
		return ( tNow >= m_tQuery + Settings.Gnutella2.QueryThrottle );

	case PROTOCOL_ED2K:
		// Must support ED2K
		if ( ! Settings.eDonkey.EnableToday ) return false;

		if ( ! Settings.eDonkey.ServerWalk ) return false;

		// Must not be waiting for an ack
		if ( 0 != m_tAck ) return false;

		// Retry After
		if ( 0 != m_tRetryAfter && tNow < m_tRetryAfter ) return false;

		// Online
		if ( ! Network.IsConnected() ) return false;

		// If haven't queried yet, its ok
		if ( 0 == m_tQuery ) return true;

		// Don't query too fast
		return ( tNow >= m_tQuery + Settings.eDonkey.QueryThrottle );

	default:
		return false;
	}
}

//////////////////////////////////////////////////////////////////////
// CHostCacheHost query key submission

void CHostCacheHost::SetKey(const uint32_t nKey, const IN_ADDR* pHost)
{
	if ( nKey )
	{
		m_tAck		= 0;
		m_nFailures	= 0;
		m_tFailure	= 0;
		m_tKeyTime	= static_cast< uint32_t >( time( NULL ) );
		m_nKeyValue	= nKey;
		m_nKeyHost	= pHost ? pHost->S_un.S_addr : Network.m_pHost.sin_addr.S_un.S_addr;
		IN6_SET_ADDR_UNSPECIFIED( &m_nKeyHostIPv6 );
	}
}

void CHostCacheHost::SetKeyIPv6(const uint32_t nKey, const IN6_ADDR* pHost)
{
	if ( nKey )
	{
		m_tAck		= 0;
		m_nFailures	= 0;
		m_tFailure	= 0;
		m_tKeyTime	= static_cast< uint32_t >( time( NULL ) );
		m_nKeyValue	= nKey;
		m_nKeyHost = 0;
		m_nKeyHostIPv6	= pHost ? *pHost: Network.m_pHostIPv6.sin6_addr;
	}
}