#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "Network.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "EDPacket.h"
#include "DCPacket.h"
#include "Transfer.h"
#include "SchemaCache.h"
#include "Schema.h"
#include "ZLibWarp.h"
#include "XML.h"
#include "GGEP.h"
#include "VendorCache.h"
#include "RouteCache.h"
#include "Security.h"

//////////////////////////////////////////////////////////////////////
// CQueryHit construction

CQueryHit::CQueryHit(PROTOCOLID nProtocol, const Hashes::Guid& oSearchID) :
	m_pNext			( nullptr ),
	m_oSearchID		( oSearchID ),
	m_nProtocol		( nProtocol ),
	m_pAddress		(),
	m_pAddressIPv6	(),
	m_nPort			( 0 ),
	m_nSpeed		( 0 ),
	m_pVendor		( VendorCache.m_pNull ),
	m_bPush			( TRI_UNKNOWN ),
	m_bBusy			( TRI_UNKNOWN ),
	m_bStable		( TRI_UNKNOWN ),
	m_bMeasured		( TRI_UNKNOWN ),
	m_bBrowseHost	( false ),
	m_nGroup		( 0 ),
	m_nIndex		( 0 ),
	m_bSize			( false ),
	m_nHitSources	( 0 ),
	m_nPartial		( 0 ),
	m_nUpSlots		( 0 ),
	m_nUpQueue		( 0 ),
	m_bCollection	( false ),
	m_pSchema		( nullptr ),
	m_pXML			( nullptr ),
	m_nRating		( 0 ),
	m_bBogus		( false ),
	m_bMatched		( false ),
	m_bExactMatch	( false ),
	m_bFiltered		( false ),
	m_bDownload		( false ),
	m_bNew			( false ),
	m_bSelected		( false ),
	m_bResolveURL	( true )
{
}

CQueryHit::CQueryHit(const CQueryHit& pHit) :
	m_pNext			( nullptr ),
	m_pSchema		( nullptr ),
	m_pXML			( nullptr )
{
	Assign( pHit );
}

CQueryHit::~CQueryHit()
{
	delete m_pXML;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit from G1 packet

CQueryHit* CQueryHit::FromG1Packet(CG1Packet* pPacket, int32_t* pnHops)
{
	CQueryHit* pFirstHit	= nullptr;
	CQueryHit* pLastHit		= nullptr;
	CQueryHit* pHit			= nullptr;
	CXMLElement* pXML		= nullptr;
	Hashes::Guid oQueryID;

	try
	{
		if ( pPacket->m_nProtocol == PROTOCOL_G2 )
		{
			GNUTELLAPACKET pG1;
			if ( ! static_cast< CG2Packet* >( static_cast< CPacket* >( pPacket ) )->
				SeekToWrapped() ) return nullptr;
			pPacket->Read( &pG1, sizeof(pG1) );

			oQueryID = pG1.m_oGUID;
			if ( pnHops ) *pnHops = pG1.m_nHops + 1;
		}
		else
		{
			oQueryID = pPacket->m_oGUID;
			if ( pnHops ) *pnHops = pPacket->m_nHops + 1;
		}

		oQueryID.validate();

		uint8_t nCount = pPacket->ReadByte();
		if ( ! nCount )
		{
			RazaThrowUserException();
		}
		uint16_t nPort = pPacket->ReadShortLE();
		uint32_t nAddress = pPacket->ReadLongLE();
		uint32_t nSpeed = pPacket->ReadLongLE();

		bool bBrowseHost = false;
		while ( nCount-- )
		{
			pHit = new CQueryHit( PROTOCOL_G1, oQueryID );
			if ( ! pHit )
				RazaThrowMemoryException();

			pHit->m_pAddress	= (in_addr&)nAddress;
			pHit->m_nPort		= nPort;
			pHit->m_nSpeed		= nSpeed;

			pHit->ReadG1Packet( pPacket );

			if ( pFirstHit )
				pLastHit = pLastHit->m_pNext = pHit;
			else
				pLastHit = pFirstHit = pHit;
			pHit = nullptr;
		}

		// Read Vendor Code
		CVendorPtr pVendor = VendorCache.m_pNull;
		if ( pPacket->GetRemaining() >= Hashes::Guid::byteCount + 4u )
		{
			char szaVendor[ 4 ];
			pPacket->Read( szaVendor, 4 );
			wchar_t szVendor[ 5 ] = { (wchar_t)szaVendor[0], (wchar_t)szaVendor[1], (wchar_t)szaVendor[2], (wchar_t)szaVendor[3], 0 };
			if ( Security.IsVendorBlocked( szVendor ) )
			{
				RazaThrowUserException();
			}
			pVendor = VendorCache.Lookup( szVendor );
			if ( pVendor )
			{
				if ( pVendor->m_bBrowseFlag )
					bBrowseHost = true;
			}
			else
				pVendor = VendorCache.m_pNull;
		}

		uint8_t nPublicSize = 0;
		if ( pPacket->GetRemaining() >= Hashes::Guid::byteCount + 1u )
		{
			nPublicSize	= pPacket->ReadByte();
		}
		if ( pPacket->GetRemaining() < Hashes::Guid::byteCount + nPublicSize )
		{
			RazaThrowUserException();
		}

		uint8_t nFlags[2] = { 0, 0 };
		if ( nPublicSize >= 2 )
		{
			nFlags[0]	= pPacket->ReadByte();
			nFlags[1]	= pPacket->ReadByte();
			nPublicSize -= 2;
		}

		uint16_t nXMLSize = 0;
		if ( nPublicSize >= 2 )
		{
			nXMLSize = pPacket->ReadShortLE();
			nPublicSize -= 2;
		}

		// Skip extra data
		while ( nPublicSize-- )
			pPacket->ReadByte();

		if ( Hashes::Guid::byteCount + nXMLSize > pPacket->GetRemaining() )
			nXMLSize = 0;

		if ( ( nFlags[0] & G1_QHD_GGEP ) && ( nFlags[1] & G1_QHD_GGEP ) )
		{
			CGGEPBlock pGGEP;
			if ( pGGEP.ReadFromPacket( pPacket ) )
			{
				if ( Settings.Gnutella1.EnableGGEP )
				{
					if ( pGGEP.Find( GGEP_HEADER_BROWSE_HOST ) )
						bBrowseHost = true;
				}
				if ( Hashes::Guid::byteCount + nXMLSize > pPacket->GetRemaining() )
					nXMLSize = 0;
				if ( Hashes::Guid::byteCount > pPacket->GetRemaining() )
				{
					RazaThrowUserException();
				}
			}
			else
			{
				RazaThrowUserException();
			}
		}

		if ( nXMLSize > 0 )
		{
			pPacket->Seek( Hashes::Guid::byteCount + nXMLSize, CG1Packet::seekEnd );
			pXML = ReadXML( pPacket, nXMLSize );
			if ( pXML == nullptr && nXMLSize > 4 )
			{
				std::wstring strVendorName;
				if ( pVendor )
					strVendorName = pVendor->m_sName;

			}
		}

		if ( ! nPort || Network.IsFirewalledAddress( (in_addr*)&nAddress ) )
		{
			nFlags[0] |= G1_QHD_PUSH;
			nFlags[1] |= G1_QHD_PUSH;
		}

		// Read client ID
		Hashes::Guid oClientID;
		pPacket->Seek( Hashes::Guid::byteCount, CG1Packet::seekEnd );
		pPacket->Read( oClientID );

		uint32_t nIndex = 0;
		for ( CQueryHit* pHit = pFirstHit ; pHit ; pHit = pHit->m_pNext, nIndex++ )
		{
			pHit->ParseAttributes( oClientID, pVendor, nFlags, bBrowseHost );

			pHit->Resolve();

			if ( pXML )
				pHit->ParseXML( pXML, nIndex );

			if ( ! pHit->m_bBogus && ! pHit->CheckValid() )
			{
				pHit->m_bBogus = true;
			}
		}
	}
	catch ( const CRazaException& )
	{
		delete pHit;
		if ( pXML ) delete pXML;
		if ( pFirstHit ) pFirstHit->Delete();
		return nullptr;
	}

	if ( pXML ) delete pXML;

	return pFirstHit;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit from G2 packet

CQueryHit* CQueryHit::FromG2Packet(CG2Packet* pPacket, int32_t* pnHops)
{
	if ( pPacket->IsType( G2_PACKET_HIT_WRAP ) )
	{
		return FromG1Packet( (CG1Packet*)pPacket );
	}

	if ( ! pPacket->m_bCompound )
	{
		return nullptr;
	}

	CQueryHit* pFirstHit	= nullptr;
	CQueryHit* pLastHit		= nullptr;
	CQueryHit* pHit			= nullptr;
	CXMLElement* pXML		= nullptr;

	Hashes::Guid oSearchID;
	Hashes::Guid oClientID;

	uint32_t		nAddress	= 0;
	in6_addr	nIPv6Address = { 0 };
	uint16_t		nPort		= 0;
	bool		bBusy		= false;
	bool		bPush		= false;
	bool		bStable		= true;
	bool		bBrowseHost	= false;
	CVendorPtr	pVendor		= VendorCache.m_pNull;
	bool		bSpam		= false;
	std::wstring		strNick;
	uint32_t		nGroupState[8][4] = {};
	bool		bCompound;
	G2_PACKET	nType;
	uint32_t		nLength;

	typedef std::pair< uint32_t, u_short > AddrPortPair;
	typedef std::map< uint32_t, u_short >::iterator NodeIter;

	std::map< uint32_t, u_short > pTestNodeList;
	std::pair< NodeIter, bool > nodeTested;

	try
	{
		while ( pPacket->ReadPacket( nType, nLength, &bCompound ) )
		{
			uint32_t nSkip = pPacket->m_nPosition + nLength;

			if ( bCompound )
			{
				if ( nType != G2_PACKET_HIT_DESCRIPTOR &&
					 nType != G2_PACKET_HIT_GROUP &&
					 nType != G2_PACKET_PROFILE )
				{
					pPacket->SkipCompound( nLength );
				}
			}

			switch ( nType )
			{
			case G2_PACKET_HIT_DESCRIPTOR:
				if ( bCompound )
				{
					pHit = new CQueryHit( PROTOCOL_G2 );
					if ( ! pHit )
						RazaThrowMemoryException();

					pHit->ReadG2Packet( pPacket, nLength );

					if ( pFirstHit )
						pLastHit = pLastHit->m_pNext = pHit;
					else
						pLastHit = pFirstHit = pHit;
					pHit = nullptr;
				}
				break;

			case G2_PACKET_HIT_GROUP:
				if ( bCompound )
				{
					uint32_t nQueued = 0, nUploads = 0, nSpeed = 0;
					G2_PACKET nInnerType;
					uint32_t nInner;

					while ( pPacket->m_nPosition < nSkip && pPacket->ReadPacket( nInnerType, nInner ) )
					{
						uint32_t nSkipInner = pPacket->m_nPosition + nInner;

						if ( nInnerType == G2_PACKET_PEER_STATUS && nInner >= 7 )
						{
							nQueued		= pPacket->ReadShortBE();
							nUploads	= pPacket->ReadByte();
							nSpeed		= pPacket->ReadLongBE();
						}

						pPacket->m_nPosition = nSkipInner;
					}

					if ( pPacket->m_nPosition < nSkip && nSpeed > 0 )
					{
						int32_t nGroup = pPacket->ReadByte();

						if ( nGroup >= 0 && nGroup < 8 )
						{
							nGroupState[ nGroup ][0] = true;
							nGroupState[ nGroup ][1] = nQueued;
							nGroupState[ nGroup ][2] = nUploads;
							nGroupState[ nGroup ][3] = nSpeed;
						}
					}
				}
				break;

			case G2_PACKET_PROFILE:
				if ( bCompound )
				{
					G2_PACKET nInnerType;
					uint32_t nInner;
					uint32_t ip;
					while ( pPacket->m_nPosition < nSkip && pPacket->ReadPacket( nInnerType, nInner ) )
					{
						uint32_t nSkipInner = pPacket->m_nPosition + nInner;
						if ( nInnerType == G2_PACKET_NICK )
						{
							strNick = pPacket->ReadString( nInner );
							std::string sIP( AnsiEncode( strNick.c_str() ) );
							ip = inet_addr( sIP.c_str() );
							if ( ip != INADDR_NONE && wcscmp( WideFromAscii( inet_ntoa( *(in_addr*)&ip ) ).c_str(), strNick.c_str() ) == 0 &&
								nAddress != ip )
								bSpam = true;
							if ( ! RazaStrICmp( strNick.c_str(), L"RAZI" ) )
								bSpam = true; // VendorCode Nick Spam
						}
						pPacket->m_nPosition = nSkipInner;
					}
				}
				break;

			case G2_PACKET_NEIGHBOUR_HUB:
				if ( nLength == 6 )
				{
					sockaddr_in pHub;
					pHub.sin_addr.s_addr = pPacket->ReadLongLE();
					pHub.sin_port = htons( pPacket->ReadShortBE() );
					nodeTested = pTestNodeList.insert(
						AddrPortPair( pHub.sin_addr.s_addr, pHub.sin_port ) );
					if ( ! nodeTested.second )
					{
						// Not a unique IP and port pair
						bSpam = true;
					}
				}
				break;

			case G2_PACKET_NODE_GUID:
				if ( nLength == Hashes::Guid::byteCount )
				{
					pPacket->Read( oClientID );
					oClientID.validate();
				}
				break;

			case G2_PACKET_NODE_ADDRESS:
			case G2_PACKET_NODE_INFO:
				if ( nLength == 6 ) // IPv4
				{
					nAddress = pPacket->ReadLongLE();
					if ( Network.IsReserved( (in_addr*)&nAddress ) || Security.IsDenied( (in_addr*)&nAddress ) )
						bSpam = true;

					nPort = pPacket->ReadShortBE();
				}
				else if( nLength == 18 ) // IPv6
				{
					pPacket->Read( &nIPv6Address, 16 );

					nPort = pPacket->ReadShortBE();
					if ( Network.IsReserved( &nIPv6Address ) || Security.IsDenied( &nIPv6Address ) )
					{
						nIPv6Address = in6addr_any;
						bSpam |= ( nAddress == 0 );
					}
				}
				else if( nLength == 6 + 18 ) // IPv4 + IPv6
				{
					nAddress = pPacket->ReadLongLE();
					nPort = pPacket->ReadShortBE();
					if ( Network.IsReserved( (in_addr*)&nAddress ) || Security.IsDenied( (in_addr*)&nAddress ) )
						nAddress = 0;

					pPacket->Read( &nIPv6Address, 16 );
					nPort = pPacket->ReadShortBE();
					if ( Network.IsReserved( &nIPv6Address ) || Security.IsDenied( &nIPv6Address ) )
						bSpam |= ( nAddress == 0 );
				}
				break;

			case G2_PACKET_VENDOR:
				if ( nLength >= 4 )
				{
					std::wstring strVendor = pPacket->ReadString( 4 );
					if ( Security.IsVendorBlocked( strVendor ) )
					{
						RazaThrowUserException();
					}

					pVendor = VendorCache.Lookup( strVendor.c_str() );
					if ( !pVendor )
						pVendor = VendorCache.m_pNull;
				}
				break;

			case G2_PACKET_METADATA:
				{
					std::wstring strXML	= pPacket->ReadString( nLength );
					const wchar_t* pszXML	= strXML.c_str();
					while ( pszXML && *pszXML )
					{
						CXMLElement* pPart = CXMLElement::FromString( pszXML, true );
						if ( !pPart )
							break;

						if ( ! pXML ) pXML = new CXMLElement( nullptr, L"Metadata" );
						pXML->AddElement( pPart );

						pszXML = wcsstr( pszXML + 1, L"<?xml" );
					}
				}
				break;

			case G2_PACKET_BROWSE_HOST:
				bBrowseHost |= 1;
				break;

			case G2_PACKET_BROWSE_PROFILE:
				bBrowseHost |= 2;
				break;

			case G2_PACKET_PEER_BUSY:
				bBusy = true;
				break;

			case G2_PACKET_PEER_UNSTABLE:
				bStable = false;
				break;

			case G2_PACKET_PEER_FIREWALLED:
				bPush = true;
				break;

			case G2_PACKET_PEER_STATUS:
				if ( nLength > 0 )
				{
					uint8_t nStatus = pPacket->ReadByte();

					bBusy	= ( nStatus & G2_SS_BUSY ) ? true : false;
					bPush	= ( nStatus & G2_SS_PUSH ) ? true : false;
					bStable	= ( nStatus & G2_SS_STABLE ) ? true : false;

					if ( nLength >= 1+4+2+1 )
					{
						nGroupState[0][0] = true;
						nGroupState[0][3] = pPacket->ReadLongBE();
						nGroupState[0][1] = pPacket->ReadShortBE();
						nGroupState[0][2] = pPacket->ReadByte();
					}
				}
				break;

			default:
				break;
			}

			pPacket->m_nPosition = nSkip;
		}

		if ( ! oClientID )
		{
			RazaThrowUserException();
		}
		if ( pPacket->GetRemaining() < 17 )
		{
			RazaThrowUserException();
		}

		uint8_t nHops = pPacket->ReadByte() + 1;
		if ( pnHops )
			*pnHops = nHops;

		pPacket->Read( oSearchID );
	}
	catch ( const CRazaException& )
	{
		delete pHit;
		if ( pXML ) delete pXML;
		if ( pFirstHit ) pFirstHit->Delete();
		return nullptr;
	}

	if ( ! bPush )
		bPush = ( nPort == 0 || Network.IsFirewalledAddress( (in_addr*)&nAddress ) );

#ifdef LAN_MODE
	bPush = false;	// No push in LAN mode
#endif // LAN_MODE

	uint32_t nIndex = 0;
	for ( CQueryHit* pHit = pFirstHit ; pHit ; pHit = pHit->m_pNext, nIndex++ )
	{
		if ( nGroupState[ pHit->m_nGroup ][0] == false )
			pHit->m_nGroup = 0;

		pHit->m_oSearchID	= oSearchID;
		pHit->m_oClientID	= oClientID;
		pHit->m_pAddress	= *(in_addr*)&nAddress;
		pHit->m_pAddressIPv6 = nIPv6Address;
		pHit->m_nPort		= nPort;
		pHit->m_pVendor		= pVendor;
		pHit->m_nSpeed		= nGroupState[ pHit->m_nGroup ][3];
		pHit->m_bBusy		= bBusy   ? TRI_TRUE : TRI_FALSE;
		pHit->m_bPush		= bPush   ? TRI_TRUE : TRI_FALSE;
		pHit->m_bStable		= bStable ? TRI_TRUE : TRI_FALSE;
		pHit->m_bMeasured	= pHit->m_bStable;
		pHit->m_nUpSlots	= nGroupState[ pHit->m_nGroup ][2];
		pHit->m_nUpQueue	= nGroupState[ pHit->m_nGroup ][1];
		pHit->m_bBrowseHost	= bBrowseHost;
		pHit->m_sNick		= strNick;

		if ( pHit->m_nUpSlots > 0 )
		{
			pHit->m_bBusy = ( pHit->m_nUpSlots <= pHit->m_nUpQueue ) ? TRI_TRUE : TRI_FALSE;
		}

		pHit->Resolve();

		if ( pXML )
			pHit->ParseXML( pXML, nIndex );

		if ( ! pHit->m_bBogus && ! pHit->CheckValid() )
		{
			pHit->m_bBogus = true;
		}
	}

	if ( bSpam )
	{
		if ( pFirstHit )
		{
#ifndef LAN_MODE
			for ( CQueryHit* pHit = pFirstHit ; pHit ; pHit = pHit->m_pNext )
			{
				pHit->m_bBogus = true;
			}
#endif // LAN_MODE
		}
	}
	else
	{
		// Now add all hub list to the route cache
		for ( NodeIter iter = pTestNodeList.begin( ) ;
			  iter != pTestNodeList.end( ) ; ++iter )
		{
			sockaddr_in pHub = { AF_INET };
			pHub.sin_addr.s_addr = iter->first;
			pHub.sin_port = iter->second;
			Network.NodeRoute->Add( oClientID, (sockaddr*) &pHub );
		}
	}

	if ( pXML ) delete pXML;

	return pFirstHit;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit from ED2K packet

CQueryHit* CQueryHit::FromEDPacket(CEDPacket* pPacket, const sockaddr_in* pServer, bool bUnicode, const Hashes::Guid& oSearchID )
{
	CQueryHit* pFirstHit	= nullptr;
	CQueryHit* pLastHit		= nullptr;
	CQueryHit* pHit			= nullptr;

	try
	{
		Hashes::Ed2kHash oHash;
		if ( pPacket->m_nType == ED2K_S2C_SEARCHRESULTS ||
			 pPacket->m_nType == ED2K_S2CG_SEARCHRESULT )
		{
			uint32_t nCount = 1;

			if ( pPacket->m_nType == ED2K_S2C_SEARCHRESULTS )
			{
				if ( pPacket->GetRemaining() < 4 )
					RazaThrowUserException();
				nCount = pPacket->ReadLongLE();
			}

			while ( nCount-- > 0 && pPacket->GetRemaining() >= Hashes::Ed2kHash::byteCount + 10 )
			{
				pHit = new CQueryHit( PROTOCOL_ED2K, oSearchID );
				if ( ! pHit )
					RazaThrowMemoryException();

				pHit->m_bBrowseHost = true;
				pHit->m_pVendor = VendorCache.Lookup( L"ED2K" );
				if ( ! pHit->m_pVendor ) pHit->m_pVendor = VendorCache.m_pNull;

				pHit->ReadEDPacket( pPacket, pServer, bUnicode );

				pHit->Resolve();

				if ( pHit->m_bPush == TRI_TRUE )
				{
					pHit->m_nPort		= 0;
				}

				if ( pFirstHit )
					pLastHit = pLastHit->m_pNext = pHit;
				else
					pLastHit = pFirstHit = pHit;
				pHit = nullptr;
			}
		}
		else if (	pPacket->m_nType == ED2K_S2C_FOUNDSOURCES ||
					pPacket->m_nType == ED2K_S2CG_FOUNDSOURCES )
		{
			if ( pPacket->GetRemaining() < Hashes::Ed2kHash::byteCount + 1 )
				RazaThrowUserException();
			pPacket->Read( &oHash[ 0 ], oHash.byteCount );
			oHash.validate();

			uint8_t nCount = pPacket->ReadByte();

			while ( nCount-- > 0 && pPacket->GetRemaining() >= 6 )
			{
				pHit = new CQueryHit( PROTOCOL_ED2K, oSearchID );
				if ( ! pHit )
					RazaThrowMemoryException();

				pHit->m_bBrowseHost = true;
				pHit->m_oED2K = oHash;
				pHit->m_pVendor = VendorCache.Lookup( L"ED2K" );
				if ( ! pHit->m_pVendor ) pHit->m_pVendor = VendorCache.m_pNull;

				pHit->ReadEDAddress( pPacket, pServer );

				pHit->Resolve();

				if ( pFirstHit )
					pLastHit = pLastHit->m_pNext = pHit;
				else
					pLastHit = pFirstHit = pHit;
				pHit = nullptr;
			}
		}
	}
	catch ( const CRazaException& )
	{
		delete pHit;
		if ( pFirstHit ) pFirstHit->Delete();
		return nullptr;
	}

	return pFirstHit;
}

CQueryHit* CQueryHit::FromDCPacket(CDCPacket* pPacket)
{
	// Search result
	// $SR Nick FileName<0x05>FileSize FreeSlots/TotalSlots<0x05>HubName (HubIP:HubPort)|

	char* szNick = (char*)&pPacket->m_pBuffer[ 4 ];
	pPacket->m_pBuffer[ pPacket->m_nLength - 1 ] = 0; // ASCIIZ

	char* szFileName = strchr( szNick, ' ' );
	if ( ! szFileName )
		return nullptr;
	*szFileName++ = 0;

	char* szFileSize = strchr( szFileName, '\x05' );
	if ( ! szFileSize )
		return nullptr;
	*szFileSize++ = 0;

	char* szFreeSlots = strchr( szFileSize, ' ' );
	if ( ! szFreeSlots )
		return nullptr;
	*szFreeSlots++ = 0;

	char* szTotalSlots = strchr( szFreeSlots, '/' );
	if ( ! szTotalSlots )
		return nullptr;
	*szTotalSlots++ = 0;

	char* szHubName = strchr( szTotalSlots, '\x05' );
	if ( ! szHubName )
		return nullptr;
	*szHubName++ = 0;

	char* szAddress = strchr( szHubName, ' ' );
	if ( ! szAddress )
		return nullptr;
	*szAddress++ = 0;

	int32_t nFreeSlots = atoi( szFreeSlots );
	if ( nFreeSlots < 0 )
		return nullptr;
	int32_t nTotalSlots = atoi( szTotalSlots );
	if ( nTotalSlots < 0 || nFreeSlots > nTotalSlots )
		return nullptr;
	uint64_t nSize = 0;
	if ( std::sscanf( szFileSize, "%" SCNu64, &nSize ) != 1 )
		return nullptr;

	in_addr nHubAddress = {};
	int32_t nHubPort = protocolPorts[ PROTOCOL_DC ];
	if ( *szAddress == '(' )
	{
		if ( *++szAddress != ')' )
		{
			// "HubName (IP[:Port])"
			char* szPort = strchr( szAddress, ':' );
			if ( szPort )
			{
				// "HubName (IP:Port)"
				*szPort++ = 0;

				char* szEnd = strchr( szPort, ')' );
				if ( ! szEnd )
					return nullptr;
				*szEnd++ = 0;

				if ( *szPort )
				{
					nHubPort = atoi( szPort );
					if ( nHubPort <= 0 || nHubPort > USHRT_MAX )
						return nullptr;
				}
			}
			else
			{
				// "HubName (IP)"
				char* szEnd = strchr( szAddress, ')' );
				if ( ! szEnd )
					return nullptr;
				*szEnd++ = 0;
			}

			nHubAddress.s_addr = inet_addr( szAddress );
			if ( nHubAddress.s_addr == INADDR_NONE )
				return nullptr;
			if ( Network.IsFirewalledAddress( &nHubAddress ) ||
				 Network.IsReserved( &nHubAddress ) ||
				 Security.IsDenied( &nHubAddress ) )
				// Unaccessible hub
				return nullptr;
		}
	}

	Hashes::TigerHash oTiger;
	if ( strncmp( szHubName, "TTH:", 4 ) == 0 )
	{
		if ( ! oTiger.fromString( AnsiDecode(szHubName + 4).c_str() ) )
			return nullptr;
	}

	const char* szNameOnly = strrchr( szFileName, '\\' );
	if ( ! szNameOnly )
	{
		szNameOnly = strrchr( szFileName, '/' );
		if ( ! szNameOnly )
			szNameOnly = szFileName;
		else
			szNameOnly++;
	}
	else
		szNameOnly++;

	CQueryHit* pHit = new CQueryHit( PROTOCOL_DC );
	if ( ! pHit )
		// Out of memory
		return nullptr;

	pHit->m_sName		= UTF8Decode( szNameOnly );
	pHit->m_nSize		= nSize;
	pHit->m_bSize		= true;
	pHit->m_oTiger		= oTiger;
	pHit->m_bBrowseHost	= true;
	pHit->m_sNick		= UTF8Decode( szNick );
	pHit->m_nUpSlots	= nTotalSlots;
	pHit->m_nUpQueue	= nTotalSlots - nFreeSlots;
	pHit->m_bBusy		= nFreeSlots ? TRI_FALSE : TRI_TRUE;
	pHit->m_pVendor		= VendorCache.Lookup( L"DC++" );
	if ( ! pHit->m_pVendor ) pHit->m_pVendor = VendorCache.m_pNull;

	// Hub
	pHit->m_bPush		= TRI_TRUE; // Always
	pHit->m_pAddress	= nHubAddress;
	pHit->m_nPort		= (uint16_t)nHubPort;

	pHit->Resolve();

	return pHit;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit XML metadata reader

CXMLElement* CQueryHit::ReadXML(CG1Packet* pPacket, int32_t nSize)
{
	if ( nSize < 2 )
		// Empty packet
		return nullptr;

	uint8_t* pRaw = new uint8_t[ nSize ];
	pPacket->Read( pRaw, nSize );

	uint8_t* pszXML = nullptr;
	if ( nSize >= 9 && strncmp( (const char*)pRaw, "{deflate}", 9 ) == 0 )
	{
		// Deflate data
		uint32_t nRealSize = 0;
		uint8_t* pText = CZLib::Decompress( pRaw + 9, nSize - 10, &nRealSize );
		if ( ! pText )
		{
			delete [] pRaw;
			return nullptr;
		}
		delete [] pRaw;
		pRaw = pText;

		pszXML = pRaw;
		nSize = (int32_t)nRealSize;
	}
	else if ( nSize >= 11 && strncmp( (const char*)pRaw, "{plaintext}", 11 ) == 0 )
	{
		pszXML = pRaw + 11;
		nSize -= 11;
	}
	else if ( nSize >= 2 && strncmp( (const char*)pRaw, "{}", 2 ) == 0 )
	{
		pszXML = pRaw + 2;
		nSize -= 2;
	}
	else if ( nSize > 1 )
	{
		pszXML = pRaw;
	}

	CXMLElement* pRoot = nullptr;
	for ( ; nSize && pszXML; pszXML++, nSize-- )
	{
		// Skip up to "<"
		for ( ; nSize && *pszXML && *pszXML != '<'; pszXML++, nSize--);

		if ( nSize < 5 )
			break;

		// Test for "<?xml"
		if (  pszXML[ 0 ] == '<' &&
			  pszXML[ 1 ] == '?' &&
			( pszXML[ 2 ] == 'x' || pszXML[ 2 ] == 'X' ) &&
			( pszXML[ 3 ] == 'm' || pszXML[ 3 ] == 'M' ) &&
			( pszXML[ 4 ] == 'l' || pszXML[ 4 ] == 'L' ) )
		{
			CXMLElement* pXML = CXMLElement::FromBytes( pszXML, nSize, true );

			pszXML += 4;
			nSize -= 4;

			if ( ! pXML )
				// Invalid XML
				break;

			if ( ! pRoot )
			{
				pRoot = new CXMLElement( nullptr, L"Metadata" );
				if ( ! pRoot )
					// Out of memory
					break;
			}

			pRoot->AddElement( pXML );
		}
	}

	delete [] pRaw;
	return pRoot;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit validity check

bool CQueryHit::CheckValid() const
{
	if ( m_sName.length() > 160 )
	{
		return false;
	}

	if ( ! HasHash() )
	{
		return false;
	}

	// These files always must have metadata in Shareaza clients
	if ( m_pVendor && m_pVendor->m_bExtended && ! m_pXML && ! m_sName.empty() )
	{
		int32_t nPos = m_sName.rfind(  L'.'  );
		if ( nPos >= 0 )
		{
			std::wstring sExt = m_sName.substr( std::min( size_t(  nPos + 1  ), m_sName.size() ) );
			if ( RazaStrICmp( sExt.c_str(), L"wma" ) == 0 ||
				 RazaStrICmp( sExt.c_str(), L"wmv" ) == 0 )
			{
				return false;
			}
		}
	}

	int32_t nCurWord = 0, nWords = 1;
	for ( const wchar_t* pszName = m_sName.c_str() ; *pszName ; pszName++ )
	{
		if ( iswgraph( *pszName ) && *pszName != L'_' && *pszName != L',' && *pszName != L'.' && *pszName != L'[' && *pszName != L']' )
		{
			if ( ++nCurWord > 50 )
			{
				return false;
			}
		}
		else
		{
			if ( nCurWord )
				nWords++;
			nCurWord = 0;
		}
	}
	if ( nWords > 30 )
	{
		return false;
	}

	if ( m_pXML )
	{
		if ( CXMLAttribute* pAttribute = m_pXML->GetAttribute( L"title" ) )
		{
			std::wstring sValue = pAttribute->GetValue();
			if ( StrNIStr( sValue.c_str(), L"not related", 11 ) )
			{
				return false;
			}
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit G1 result entry reader

void CQueryHit::ReadG1Packet(CG1Packet* pPacket)
{
	m_nIndex	= pPacket->ReadLongLE();
	m_nSize		= pPacket->ReadLongLE();
	m_bSize		= true;

	if ( Settings.Gnutella1.QueryHitUTF8 ) //Support UTF-8 Query
	{
		m_sName	= pPacket->ReadStringUTF8();
	}
	else
	{
		m_sName	= pPacket->ReadStringASCII();
	}

	while ( pPacket->GetRemaining() )
	{
		uint8_t nPeek = pPacket->PeekByte();

		if ( nPeek == GGEP_MAGIC )
		{
			// GGEP extension
			ReadGGEP( pPacket );
		}
		else if ( nPeek == 0 )
		{
			// End of hit
			pPacket->ReadByte();
			break;
		}
		else if ( nPeek == 'u' )
		{
			// HUGE extensions
			pPacket->ReadHUGE( this );
		}
		else if ( nPeek == '<' || nPeek == '{' )
		{
			// XML extensions
			pPacket->ReadXML( m_pSchema, m_pXML );
		}
		else
		{
			pPacket->ReadByte();
		}
	}
}

void CQueryHit::ReadGGEP(CG1Packet* pPacket)
{
	CGGEPBlock pGGEP;
	if ( pGGEP.ReadFromPacket( pPacket ) )
	{
		if ( ! Settings.Gnutella1.EnableGGEP )
			return;

		Hashes::Sha1Hash	oSHA1;
		Hashes::TigerHash	oTiger;
		Hashes::Ed2kHash	oED2K;
		Hashes::BtHash		oBTH;
		Hashes::Md5Hash		oMD5;

		CGGEPItem* pItemPos = pGGEP.GetFirst();
		for ( uint8_t nItemCount = 0; pItemPos && nItemCount < pGGEP.GetCount();
			nItemCount++, pItemPos = pItemPos->m_pNext )
		{
			if ( pItemPos->IsNamed( GGEP_HEADER_HASH ) )
				GGEPReadHashItem( pItemPos, oSHA1, oTiger, oED2K, oBTH, oMD5 );
			else if ( pItemPos->IsNamed( GGEP_HEADER_URN ) )
			{
				std::wstring strURN( L"urn:" + pItemPos->ToString() );
				if (      oSHA1.fromUrn(  strURN.c_str() ) );	// Got SHA1
				else if ( oTiger.fromUrn( strURN.c_str() ) );	// Got Tiger
				else if ( oED2K.fromUrn(  strURN.c_str() ) );	// Got ED2K
				else if ( oMD5.fromUrn(   strURN.c_str() ) );	// Got MD5
				else if ( oBTH.fromUrn(   strURN.c_str() ) );	// Got BTH base32
				else if ( oBTH.fromUrn< Hashes::base16Encoding >( strURN.c_str() ) );	// Got BTH base16
			}
			else if ( pItemPos->IsNamed( GGEP_HEADER_TTROOT ) )
			{
				if ( pItemPos->m_nLength == 24 ||
					// Fix
					pItemPos->m_nLength == 25 )
				{
					oTiger = reinterpret_cast< Hashes::TigerHash::RawStorage& >(
						pItemPos->m_pBuffer[ 0 ] );
				}
			}
			else if ( pItemPos->IsNamed( GGEP_HEADER_LARGE_FILE ) )
			{
				if ( pItemPos->m_nLength <= 8 )
				{
					uint64_t nFileSize = 0;

					pItemPos->Read( &nFileSize , pItemPos->m_nLength );

					if ( m_nSize != 0 )
						m_nSize = nFileSize;
					else
						m_nSize = SIZE_UNKNOWN;
				}
			}
			else if ( pItemPos->IsNamed( GGEP_HEADER_ALTS ) )
			{
				// the ip-addresses need not be stored, as they are sent upon the download request in the ALT-loc header
				m_nHitSources += pItemPos->m_nLength / 6;
			}
			else if ( pItemPos->IsNamed( GGEP_HEADER_CREATE_TIME ) );
				// Creation time not supported yet
			else if ( pItemPos->IsNamed( GGEP_HEADER_ALTS_TLS ) );
				// AlternateLocations that support TLS not supported yet
			else
				#ifdef _DEBUG
					 wprintf( L"[G1] Got hit packet with unknown GGEP \"%s\" (%d bytes)\n", pItemPos->m_sID.c_str(), pItemPos->m_nLength );
				#endif
				;
		}

		if ( oSHA1  && ! m_oSHA1 )  m_oSHA1  = oSHA1;
		if ( oTiger && ! m_oTiger ) m_oTiger = oTiger;
		if ( oED2K  && ! m_oED2K )  m_oED2K  = oED2K;
		if ( oBTH   && ! m_oBTH )   m_oBTH   = oBTH;
		if ( oMD5   && ! m_oMD5 )   m_oMD5   = oMD5;
	}
	else
	{
		// Fatal error
		RazaThrowUserException();
	}
}

//////////////////////////////////////////////////////////////////////
// CQueryHit G1 attributes suffix

void CQueryHit::ParseAttributes(const Hashes::Guid& oClientID, CVendorPtr pVendor, uint8_t* nFlags, bool bBrowseHost)
{
	m_oClientID		= oClientID;
	m_pVendor		= pVendor ? pVendor : VendorCache.m_pNull;
	m_bBrowseHost	= bBrowseHost;

	// Flags: 'I understand' first byte, 'Yes/No' - second byte
	// REMEMBER THAT THE PUSH BIT IS SET OPPOSITE THAN THE OTHERS
	if ( nFlags[1] & G1_QHD_PUSH )
		m_bPush		= ( nFlags[0] & G1_QHD_PUSH ) ? TRI_TRUE : TRI_FALSE;
	if ( nFlags[0] & G1_QHD_BUSY )
		m_bBusy		= ( nFlags[1] & G1_QHD_BUSY ) ? TRI_TRUE : TRI_FALSE;
	if ( nFlags[0] & G1_QHD_STABLE )
		m_bStable	= ( nFlags[1] & G1_QHD_STABLE ) ? TRI_TRUE : TRI_FALSE;
	if ( nFlags[0] & G1_QHD_SPEED )
		m_bMeasured	= ( nFlags[1] & G1_QHD_SPEED ) ? TRI_TRUE : TRI_FALSE;

#ifdef LAN_MODE
	m_bPush = TRI_FALSE;	// No push in LAN mode
#endif // LAN_MODE
}

//////////////////////////////////////////////////////////////////////
// CQueryHit G2 result entry reader

void CQueryHit::ReadG2Packet(CG2Packet* pPacket, uint32_t nLength)
{
	uint32_t nPacket, nEnd = pPacket->m_nPosition + nLength;
	G2_PACKET nType;

	m_bResolveURL = false;

	while ( pPacket->m_nPosition < nEnd && pPacket->ReadPacket( nType, nPacket ) )
	{
		uint32_t nSkip = pPacket->m_nPosition + nPacket;

		switch ( nType )
		{
		case G2_PACKET_URN:
			{
				std::wstring strURN = pPacket->ReadString( nPacket ); // Null terminated
				if ( strURN.length() == (int32_t)nPacket )
				{
					RazaThrowUserException();
				}
				nPacket -= strURN.length() + 1;
				if ( nPacket >= 20 && strURN == L"sha1" )
				{
					pPacket->Read( m_oSHA1 );
					m_oSHA1.validate();
				}
				else if ( nPacket >= 44 && ( strURN == L"bp" || strURN == L"bitprint" ) )
				{
					pPacket->Read( m_oSHA1 );
					m_oSHA1.validate();

					pPacket->Read( m_oTiger );
					m_oTiger.validate();
				}
				else if ( nPacket >= 24 && ( strURN == L"ttr" || strURN == L"tree:tiger/" ) )
				{
					pPacket->Read( m_oTiger );
					m_oTiger.validate();
				}
				else if ( nPacket >= 16 && strURN == L"ed2k" )
				{
					pPacket->Read( m_oED2K );
					m_oED2K.validate();
				}
				else if ( nPacket >= 20 && strURN == L"btih" )
				{
					pPacket->Read( m_oBTH );
					m_oBTH.validate();
				}
				else if ( nPacket >= 16 && strURN == L"md5" )
				{
					pPacket->Read( m_oMD5 );
					m_oMD5.validate();
				}
				else
				{
					RazaThrowUserException();
				}
			}
			break;

		case G2_PACKET_URL:
			if ( nPacket == 0 )
			{
				m_bResolveURL = true;
			}
			else
			{
				m_sURL = pPacket->ReadString( nPacket );
			}
			break;

		case G2_PACKET_DESCRIPTIVE_NAME:
			if ( m_bSize )
			{
				m_sName = pPacket->ReadString( nPacket );
			}
			else if ( nPacket > 4 )
			{
				m_bSize	= true;
				m_nSize = pPacket->ReadLongBE();
				m_sName = pPacket->ReadString( nPacket - 4 );
			}
			else
			{
				RazaThrowUserException();
			}
			break;

		case G2_PACKET_METADATA:
			if ( nPacket > 0 )
			{
				std::wstring strXML = pPacket->ReadString( nPacket ); // Not null terminated
				if ( strXML.length() != (int32_t)nPacket )
				{
					RazaThrowUserException();
				}
				if ( m_pXML )
				{
				}
				else if ( ( m_pXML = CXMLElement::FromString( strXML.c_str() ) ) != nullptr )
				{
					if ( ! SchemaCache.Normalize( m_pSchema, m_pXML ) )
					{
						m_pXML->Delete();
						m_pXML = nullptr;
					}
				}
				else
				{
					RazaThrowUserException();
				}
			}
			break;

		case G2_PACKET_SIZE:
			if ( nPacket == 4 )
			{
				m_bSize	= true;
				m_nSize = pPacket->ReadLongBE();
			}
			else if ( nPacket == 8 )
			{
				m_bSize	= true;
				m_nSize = pPacket->ReadInt64();
			}
			break;

		case G2_PACKET_GROUP_ID:
			if ( nPacket >= 1 )
			{
				m_nGroup = pPacket->ReadByte();
				if ( m_nGroup < 0 ) m_nGroup = 0;
				if ( m_nGroup > 7 ) m_nGroup = 7;
			}
			break;

		case G2_PACKET_OBJECT_ID:
			if ( nPacket >= 4 )
			{
				m_nIndex = pPacket->ReadLongBE();
			}
			break;

		case G2_PACKET_CACHED_SOURCES:
			if ( nPacket >= 2 )
			{
				m_nHitSources += pPacket->ReadShortBE();
			}
			break;

		case G2_PACKET_PARTIAL:
			if ( nPacket >= 4 )
			{
				m_nPartial = pPacket->ReadLongBE();
			}
			break;

		case G2_PACKET_COMMENT:
			{
				std::wstring strXML = pPacket->ReadString( nPacket ); // Not null terminated
				if ( strXML.length() != (int32_t)nPacket )
				{
					RazaThrowUserException();
				}
				if ( CXMLElement* pComment = CXMLElement::FromString( strXML.c_str() ) )
				{
					m_nRating = -1;
					std::swscanf( pComment->GetAttributeValue( L"rating" ).c_str(), L"%i", &m_nRating );
					m_nRating = std::max( 0, std::min( 6, m_nRating + 1 ) );
					m_sComments = pComment->GetValue();
					/* Replace */ for ( size_t rpos = 0; ( rpos = m_sComments.find(  L"{n}", rpos ) ) != std::wstring::npos; ) { m_sComments.replace( rpos, wcslen(  L"{n}" ),  L"\r\n"  ); rpos += wcslen(  L"\r\n"  ); };
					delete pComment;
				}
				else
				{
					RazaThrowUserException();
				}
			}
			break;

		case G2_PACKET_BOGUS:
#ifndef LAN_MODE
			m_bBogus = true;
#endif // LAN_MODE
			break;

		case G2_PACKET_COLLECTION:
			m_bCollection = true;
			break;

		default:
			break;
		}

		pPacket->m_nPosition = nSkip;
	}

	if ( ! HasHash() )
		RazaThrowUserException();
}

//////////////////////////////////////////////////////////////////////
// CQueryHit ED2K result entry reader

void CQueryHit::ReadEDPacket(CEDPacket* pPacket, const sockaddr_in* pServer, bool bUnicode)
{
	std::wstring strLength, strBitrate, strCodec;
	uint32_t nLength = 0;
	pPacket->Read( m_oED2K );

	ReadEDAddress( pPacket, pServer );

	uint32_t nTags = pPacket->ReadLongLE();

	uint64_t nSize = 0;

	while ( nTags-- > 0 )
	{
		if ( pPacket->GetRemaining() < 1 )
			RazaThrowUserException();

		CEDTag pTag;
		if ( ! pTag.Read( pPacket, bUnicode ) )
			RazaThrowUserException();

		if ( pTag.m_nKey == ED2K_FT_FILENAME )
		{
			m_sName = pTag.m_sValue;
		}
		else if ( pTag.m_nKey == ED2K_FT_FILESIZE )
		{
			if ( pTag.m_nValue <= 0xFFFFFFFF )
				nSize = (uint32_t)pTag.m_nValue;
			else
				nSize = (uint64_t)pTag.m_nValue;
		}
		else if ( pTag.m_nKey == ED2K_FT_FILESIZE_HI )
		{
			nSize = ( nSize & 0xFFFFFFFFULL ) | ( static_cast< uint64_t >( static_cast< uint32_t >( pTag.m_nValue ) ) << 32 );
		}
		else if ( pTag.m_nKey == ED2K_FT_LASTSEENCOMPLETE )
		{
			//theApp.Message( MSG_NOTICE,L"Last seen complete"));
		}
		else if ( pTag.m_nKey == ED2K_FT_SOURCES )
		{
			m_nHitSources = (uint32_t)pTag.m_nValue;
			if ( m_nHitSources == 0 )
				m_bResolveURL = false;
			else
				m_nHitSources--;
		}
		else if ( pTag.m_nKey == ED2K_FT_COMPLETE_SOURCES )
		{
			if ( ! pTag.m_nValue && m_bSize ) //If there are no complete sources
			{
				//Assume this file is 50% complete. (we can't tell yet, but at least this will warn the user)
				m_nPartial = (uint32_t)m_nSize >> 2;
				//theApp.Message( MSG_NOTICE, L"ED2K_FT_COMPLETESOURCES tag reports no complete sources.") );
			}
			else
			{
				//theApp.Message( MSG_NOTICE, L"ED2K_FT_COMPLETESOURCES tag reports complete sources present.") );
			}
		}
		else if ( pTag.m_nKey == ED2K_FT_LENGTH )
		{	//Length- new style (DWORD)
			nLength = (uint32_t)pTag.m_nValue;
		}
		else if ( ( pTag.m_nKey == ED2K_FT_BITRATE ) )
		{	//Bitrate- new style
			strBitrate = std::to_wstring( pTag.m_nValue );
		}
		else if  ( ( pTag.m_nKey == ED2K_FT_CODEC ) )
		{	//Codec - new style
			strCodec = pTag.m_sValue;
		}
		else if  ( pTag.m_nKey == ED2K_FT_FILERATING )
		{	// File Rating
			// The server returns rating as a full range (1-255).
			// If the majority of ratings are "very good", take it up to "excellent"

			m_nRating = ( pTag.m_nValue & 0xFF );

			if ( m_nRating >= 250 )			// Excellent
				m_nRating = 6;
			else if ( m_nRating >= 220 )	// Very good
				m_nRating = 5;
			else if ( m_nRating >= 180 )	// Good
				m_nRating = 4;
			else if ( m_nRating >= 120 )	// Average
				m_nRating = 3;
			else if ( m_nRating >= 80 )		// Poor
				m_nRating = 2;
			else							// Fake
				m_nRating = 1;

			// the percentage of clients that have given ratings is:
			// = ( pTag.m_nValue >> 8 ) & 0xFF;
			// We could use this in the future to weight the rating...
		}
		//Note: Maybe ignore these keys? They seem to have a lot of bad values....
		else if ( ( pTag.m_nKey == 0 ) &&
				  ( pTag.m_nType == ED2K_TAG_STRING ) &&
				  ( pTag.m_sKey == L"length" )  )
		{	//Length- old style (As a string- x:x:x, x:x or x)
			uint32_t nSecs = 0, nMins = 0, nHours = 0;

			if ( pTag.m_sValue.length() < 3 )
			{
				std::swscanf( pTag.m_sValue.c_str(), L"%lu", &nSecs );
			}
			else if ( pTag.m_sValue.length() < 6 )
			{
				std::swscanf( pTag.m_sValue.c_str(), L"%lu:%lu", &nMins, &nSecs );
			}
			else
			{
				std::swscanf( pTag.m_sValue.c_str(), L"%lu:%lu:%lu", &nHours, &nMins, &nSecs );
			}

			nLength = (nHours * 60 * 60) + (nMins * 60) + (nSecs);
		}
		else if ( ( pTag.m_nKey == 0 ) &&
				  ( pTag.m_nType == ED2K_TAG_INT ) &&
				  ( pTag.m_sKey == L"bitrate" ) )
		{	//Bitrate- old style
			strBitrate = std::to_wstring( pTag.m_nValue );
		}
		else if ( ( pTag.m_nKey == 0 ) &&
				  ( pTag.m_nType == ED2K_TAG_STRING ) &&
				  ( pTag.m_sKey == L"codec" ) )
		{	//Codec - old style
			strCodec = pTag.m_sValue;
		}
		else
		{
			
		}
	}

	if ( nSize )
	{
		m_bSize = true;
		m_nSize = nSize;
	}
	else
	{
		// eMule doesn't share 0 byte files, thus it should mean the file size is unknown.
		// It means also a hit for the currently downloaded file but such files have empty
		// file names.
		m_nSize = SIZE_UNKNOWN;
	}

	// Check we have a valid name
	if ( m_sName.length() )
	{
		// Determine type
		m_pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );
		if ( m_pSchema )
		{
			if ( m_pXML ) m_pXML->Delete();
			m_pXML = new CXMLElement( nullptr, m_pSchema->m_sSingular.c_str() );

			if ( m_pSchema->CheckURI( CSchema::uriAudio ) )
			{
				// Audio
				if ( nLength > 0 )
				{
					strLength = std::to_wstring( nLength );
					m_pXML->AddAttribute( L"seconds", strLength.c_str() );
				}
				if ( strBitrate.length() )
				{
					m_pXML->AddAttribute( L"bitrate", strBitrate.c_str() );
				}/*
				if ( strCodec.GetLength() )
				{
					m_pXML->AddAttribute( L"codec"), strCodec );
				}*/
			}
			else if ( m_pSchema->CheckURI( CSchema::uriVideo ) )
			{
				// Video
				if ( nLength > 0 )
				{
					strLength = std::format( L"{:.3f}",  (double)nLength / (double)60  );
					m_pXML->AddAttribute( L"minutes", strLength.c_str() );
				}/*
				if ( strBitrate.GetLength() )
				{
					m_pXML->AddAttribute( L"bitrate"), strBitrate );
				}*/
				if ( strCodec.length() )
				{
					m_pXML->AddAttribute( L"codec", strCodec.c_str() );
				}
			}
		}
	}
	else
	{
		m_bBogus = true;
	}
}

void CQueryHit::ReadEDAddress(CEDPacket* pPacket, const sockaddr_in* pServer)
{
	uint32_t nAddress = m_pAddress.s_addr = pPacket->ReadLongLE();
	if ( ! CEDPacket::IsLowID( nAddress ) && Security.IsDenied( (in_addr*)&nAddress ) )
		RazaThrowUserException();

	m_nPort = pPacket->ReadShortLE();

	Hashes::Guid::iterator i = m_oClientID.begin();
	*i++ = pServer->sin_addr.s_addr;
	*i++ = htons( pServer->sin_port );
	*i++ = nAddress;
	*i++ = m_nPort;
	m_oClientID.validate();

	if ( nAddress == 0 )
	{
		m_bResolveURL = false;
		m_bPush = TRI_UNKNOWN;
	}
	else if ( CEDPacket::IsLowID( nAddress ) ||
		Network.IsFirewalledAddress( (in_addr*)&nAddress ) || ! m_nPort )
	{
		m_bPush = TRI_TRUE;
	}
	else
	{
		m_bPush = TRI_FALSE;
	}

#ifdef LAN_MODE
	m_bPush = TRI_FALSE;	// No push in LAN mode
#endif // LAN_MODE
}

//////////////////////////////////////////////////////////////////////
// CQueryHit resolve

void CQueryHit::Resolve()
{
	if ( m_sURL.length() )
	{
		m_nHitSources ++;
		return;
	}
	else if ( ! m_bResolveURL )
		return;

	m_nHitSources++;

	if ( m_nProtocol == PROTOCOL_ED2K )
	{
		if ( m_bPush == TRI_TRUE )
		{
			m_sURL = std::format( L"ed2kftp://{}@{}:{}/{}/{}/", 
				m_oClientID.begin()[2], 
				WideFromAscii( inet_ntoa( (in_addr&)m_oClientID.begin()[0] ) ).c_str(), 
				m_oClientID.begin()[1], 
				m_oED2K.toString().c_str(),  m_bSize ? m_nSize : 0  );
		}
		else
		{
			m_sURL = std::format( L"ed2kftp://{}:{}/{}/{}/", 
				GetIPForURL().c_str(),  m_nPort, 
				m_oED2K.toString().c_str(),  m_bSize ? m_nSize : 0  );
		}
		return;
	}
	else if ( m_nProtocol == PROTOCOL_DC )
	{
		m_sURL = std::format( L"dchub://{}@{}:{}/TTH:{}/{}/", 
			URLEncode( m_sNick.c_str() ).c_str(), 
			GetIPForURL().c_str(), 
			m_nPort, 
			m_oTiger.toString().c_str(), 
			m_bSize ? m_nSize : 0  );
		return;
	}

	if ( Settings.Downloads.RequestHash || m_nIndex == 0 )
	{
		m_sURL = GetURL( GetIPForURL(), m_nPort );
		if ( m_sURL.length() )
			return;
	}

	if ( Settings.Downloads.RequestURLENC )
	{
		m_sURL = std::format( L"http://{}:{}/get/{}/{}", 
			GetIPForURL().c_str(),  m_nPort,  m_nIndex, 
			URLEncode( m_sName.c_str() ).c_str()  );
	}
	else
	{
		m_sURL = std::format( L"http://{}:{}/get/{}/{}", 
			GetIPForURL().c_str(),  m_nPort,  m_nIndex, 
			m_sName.c_str()  );
	}
}

//////////////////////////////////////////////////////////////////////
// CQueryHit XML metadata suffix

bool CQueryHit::ParseXML(CXMLElement* pMetaData, uint32_t nRealIndex)
{
	for ( auto pos1 = pMetaData->GetElements().begin() ; pos1 != pMetaData->GetElements().end() ; )
	{
		CXMLElement* pXML = *pos1++;

		for ( auto pos2 = pXML->GetElements().begin() ; pos2 != pXML->GetElements().end() ; )
		{
			CXMLElement* pHit = *pos2++;

			std::wstring sIndex = pHit->GetAttributeValue( L"index", L"-1" );
			if ( RazaStrToInt( sIndex.c_str() ) == (int32_t)nRealIndex )
			{
				if ( m_pXML ) m_pXML->Delete();
				m_pXML = nullptr;
				if ( SchemaCache.Normalize( m_pSchema, pHit ) )
				{
					m_pXML = pHit->Detach();
				}
				return true;
			}
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CQueryHit copy and delete helpers

CQueryHit& CQueryHit::Assign(const CQueryHit& pOther)
{
	m_pNext;
	m_oSearchID		= pOther.m_oSearchID;
	m_nProtocol		= pOther.m_nProtocol;
	m_oClientID		= pOther.m_oClientID;
	m_pAddress		= pOther.m_pAddress;
	m_pAddressIPv6	= pOther.m_pAddressIPv6;
	m_sCountry		= pOther.m_sCountry;
	m_nPort			= pOther.m_nPort;
	m_nSpeed		= pOther.m_nSpeed;
	m_sSpeed		= pOther.m_sSpeed;
	m_pVendor		= pOther.m_pVendor;
	m_bPush			= pOther.m_bPush;
	m_bBusy			= pOther.m_bBusy;
	m_bStable		= pOther.m_bStable;
	m_bMeasured		= pOther.m_bMeasured;
	m_bBrowseHost	= pOther.m_bBrowseHost;
	m_sNick			= pOther.m_sNick;
	m_nGroup		= pOther.m_nGroup;
	m_nIndex		= pOther.m_nIndex;
	m_bSize			= pOther.m_bSize;
	m_nPartial		= pOther.m_nPartial;
	m_nUpSlots		= pOther.m_nUpSlots;
	m_nUpQueue		= pOther.m_nUpQueue;
	m_bCollection	= pOther.m_bCollection;
	m_pSchema		= pOther.m_pSchema;
	if ( m_pXML ) delete m_pXML;
	m_pXML			= pOther.m_pXML ? pOther.m_pXML->Clone() : nullptr;
	m_nRating		= pOther.m_nRating;
	m_sComments		= pOther.m_sComments;
	m_bBogus		= pOther.m_bBogus;
	m_bMatched		= pOther.m_bMatched;
	m_bExactMatch	= pOther.m_bExactMatch;
	m_bFiltered		= pOther.m_bFiltered;
	m_bDownload		= pOther.m_bDownload;
	m_bNew			= pOther.m_bNew;
	m_bSelected		= pOther.m_bSelected;
	m_bResolveURL	= pOther.m_bResolveURL;
	m_nHitSources	= pOther.m_nHitSources;

// CShareazaFile
	m_sName			= pOther.m_sName;
	m_nSize			= pOther.m_nSize;
	m_oSHA1			= pOther.m_oSHA1;
	m_oTiger		= pOther.m_oTiger;
	m_oED2K			= pOther.m_oED2K;
	m_oBTH			= pOther.m_oBTH;
	m_oMD5			= pOther.m_oMD5;
	m_sPath			= pOther.m_sPath;
	m_sURL			= pOther.m_sURL;

	return *this;
}

void CQueryHit::Delete()
{
	for ( CQueryHit* pHit = this ; pHit ; )
	{
		CQueryHit* pNext = pHit->m_pNext;
		delete pHit;
		pHit = pNext;
	}
}

//////////////////////////////////////////////////////////////////////
// CQueryHit rating

//////////////////////////////////////////////////////////////////////
// CQueryHit serialize

void CQueryHit::Ban(int32_t nBanLength)
{
	if ( IsIPv6Hit() )
		Security.Ban( &m_pAddressIPv6, nBanLength );
	else
		Security.Ban( &m_pAddress, nBanLength );
}
