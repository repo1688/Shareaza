#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Datagrams.h"
#include "DiscoveryServices.h"
#include "G1Packet.h"
#include "GProfile.h"
#include "Handshakes.h"
#include "HostCache.h"
#include "LibraryMaps.h"
#include "LocalSearch.h"
#include "Neighbour.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHit.h"
#include "QuerySearch.h"
#include "SearchManager.h"
#include "SchemaCache.h"
#include "Security.h"
#include "VendorCache.h"
#include "XML.h"

// When the program runs, create a single, global CG1PacketPool called POOL to hold a bunch of Gnutella packets
CG1Packet::CG1PacketPool CG1Packet::POOL;

//////////////////////////////////////////////////////////////////////
// CG1Packet construction

CG1Packet::CG1Packet()
	: CPacket		( PROTOCOL_G1 )
	, m_nType		( 0 )
	, m_nTTL		( 0 )
	, m_nHops		( 0 )
	, m_nTypeIndex	( 0 )
	, m_nHash		( 0 )
{
}

CG1Packet::~CG1Packet()
{
}

void CG1Packet::Reset()
{
	CPacket::Reset();

	m_oGUID.clear();
	m_nType		 = 0;
	m_nTTL		 = 0;
	m_nHops		 = 0;
	m_nTypeIndex = 0;
	m_nHash		 = 0;
}

//////////////////////////////////////////////////////////////////////
// CG1Packet new

// Takes a packet type like ping, a TTL number, and a GUID for the packet
// Makes a new packet with these values
// Returns a pointer to it
CG1Packet* CG1Packet::New(int32_t nType, uint32_t nTTL, const Hashes::Guid& oGUID)
{
	// Get a pointer to a packet in the single global Gnutella packet pool
	CG1Packet* pPacket = (CG1Packet*)POOL.New(); // Calls CPacketPool::New, defined in Packet.h

	// Copy the given type and corresponding type index into it
	pPacket->m_nType      = (uint8_t)nType;
	pPacket->m_nTypeIndex = GnutellaTypeToIndex( pPacket->m_nType );

	// Set the TTL and hops counts
	pPacket->m_nTTL  = (uint8_t)( nTTL > 0 ? nTTL : Settings.Gnutella1.DefaultTTL ); // If the given TTL is 0, use the default instead
	pPacket->m_nHops = 0; // This packet hasn't travelled across the Internet at all yet

	// No hash yet
	pPacket->m_nHash = 0;

	// If the caller has given us a GUID to use in the packet
	if ( oGUID )
	{
		// Copy the GUID into the packet
		pPacket->m_oGUID = oGUID;

	} // If the caller didn't give us a GUID to use
	else
	{
		// Create a GUID for this packet
		Network.CreateID( pPacket->m_oGUID );
	}

	// Return a pointer to the packet
	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CG1Packet type conversion

// Takes the byte in a Gnutella packet that describes what type it is, like ping or pong
// Returns the corresponding enumerantion index number, like 0, 1, 2, the program uses to mean the same thing
int32_t CG1Packet::GnutellaTypeToIndex(uint8_t nType)
{
	// Sort by the type byte, and return the corresponding index number which means the same thing
	switch ( nType )
	{
	case G1_PACKET_PING:        return G1_PACKTYPE_PING;        // Byte 0x00 is index 1, ping
	case G1_PACKET_PONG:        return G1_PACKTYPE_PONG;        // Byte 0x01 is index 2, pong
	case G1_PACKET_BYE:         return G1_PACKTYPE_BYE;         // Byte 0x02 is index 3, bye
	case G1_PACKET_QUERY_ROUTE: return G1_PACKTYPE_QUERY_ROUTE; // Byte 0x30 is index 4, query route
	case G1_PACKET_VENDOR:                                      // Bytes 0x31 and 0x32 are index 5, vendor
	case G1_PACKET_VENDOR_APP:  return G1_PACKTYPE_VENDOR;
	case G1_PACKET_PUSH:        return G1_PACKTYPE_PUSH;        // Byte 0x40 is index 6, push
	case G1_PACKET_QUERY:       return G1_PACKTYPE_QUERY;       // Byte 0x80 is index 7, query
	case G1_PACKET_HIT:         return G1_PACKTYPE_HIT;         // Byte 0x81 is index 8, hit
	default:                    return G1_PACKTYPE_UNKNOWN;     // All other bytes are index 0, unknown
	}
}

//////////////////////////////////////////////////////////////////////
// CG1Packet hopping

// Adjusts the TTL and hops counts of this packet to record a trip across the Internet
// If the packet's TTL starts out less than 2, returns false without changing the numbers (do)
bool CG1Packet::Hop()
{
	// Make sure the packet's TTL is 2 or more
	if ( m_nTTL < 2 ) return false;

	// Record a trip across the Internet
	m_nTTL--;  // One less trip to live
	m_nHops++; // One more hop made

	// Report that we checked and changed the numbers
	return true;
}

//////////////////////////////////////////////////////////////////////
// CG1Packet hashing

// Calculate a simple hash of the bytes of the packet, and store it in the member DWORD m_nHash

//////////////////////////////////////////////////////////////////////
// CG1Packet string conversion

// Use this array to lookup a packet index and get title text, like CG1Packet::m_pszPackets[ 1 ] resolves to "Ping"
const wchar_t* CG1Packet::m_pszPackets[ G1_PACKTYPE_MAX ] = // There are 9 packet types, with values 0 through 8
{
	// 0 is unknown, 1 Ping, 2 Pong, and so on
	L"Unknown", L"Ping", L"Pong", L"Bye", L"QRP", L"Vendor", L"Push", L"Query", L"Hit"
};

// Uses the packet type index in this packet to look up text that describes that type
// Returns text like "Ping" or "Pong"
std::wstring CG1Packet::GetType() const
{
	// Return the pointer to the text literal defined above this method
	return m_pszPackets[ m_nTypeIndex ];
}

// Describes the GUID of this packet as text using base 16 notation
// Returns a string
std::wstring CG1Packet::GetGUID() const
{
	// Compose a string like "0001020304050607080910111213141516" with two characters to describe each of the 16 bytes of the GUID
	return m_oGUID.toString< Hashes::base16Encoding >();
}

//////////////////////////////////////////////////////////////////////
// CG1Packet buffer output

// Takes a pointer to a buffer
// Writes this Gnutella packet into it, composing a Gnutella packet header and then adding the payload from the packet's buffer
void CG1Packet::ToBuffer(CBuffer* pBuffer, bool /*bTCP*/)
{
	// Compose a Gnutella packet header with values from this CG1Packet object
	GNUTELLAPACKET pHeader;						// Make a local GNUTELLAPACKET structure called pHeader
	pHeader.m_oGUID		= m_oGUID.storage();	// Copy in the GUID
	pHeader.m_nType		= m_nType;				// Copy in the type byte
	pHeader.m_nTTL		= m_nTTL;				// Copy in the TTL and hops counts
	pHeader.m_nHops		= m_nHops;
	pHeader.m_nLength	= (int32_t)m_nLength;		// Copy in the payload length number of bytes

	// Abort if the buffer isn't big enough for the packet
	if ( !pBuffer->EnsureBuffer( sizeof(pHeader) + m_nLength ) ) return;

	// Add the Gnutella packet header and packet payload to the buffer
	pBuffer->Add( &pHeader, sizeof(pHeader) );	// First, copy the bytes of the Gnutella packet header structure we made right here
	pBuffer->Add( m_pBuffer, m_nLength );		// This packet object's buffer is the payload, copy that in after the header
}

//////////////////////////////////////////////////////////////////////
// CG1Packet debug

#ifdef _DEBUG

void CG1Packet::Debug(const wchar_t* pszReason) const
{
	std::wstring strOutput;
	strOutput = std::format( L"[G1] {} Type: {} [{}/{}]",  pszReason,  GetType().c_str(),  m_nTTL,  m_nHops  );
	CPacket::Debug( strOutput.c_str() );
}

#endif // _DEBUG

int32_t CG1Packet::GGEPReadCachedHosts(const CGGEPBlock& pGGEP)
{
	int32_t nCount = -1;

	CGGEPItem* pIPPs = pGGEP.Find( GGEP_HEADER_PACKED_IPPORTS, 6 );
	if ( pIPPs && ( pIPPs->m_nLength - pIPPs->m_nPosition ) % 6 == 0 )
	{
		nCount = 0;
		while ( pIPPs->m_nPosition != pIPPs->m_nLength )
		{
			uint32_t nAddress = 0;
			uint16_t nPort = 0;
			pIPPs->Read( (void*)&nAddress, 4 );
			pIPPs->Read( (void*)&nPort, 2 );
			#ifdef _DEBUG
				 wprintf( L"[G1] Got host %s:%i\n", WideFromAscii( inet_ntoa( *(in_addr*)&nAddress ) ).c_str(), nPort );
			#endif
			CHostCacheHostPtr pCachedHost =
				HostCache.Gnutella1.Add( (in_addr*)&nAddress, nPort );
			if ( pCachedHost ) nCount++;
		}
	}

	if ( Settings.Experimental.EnableDIPPSupport )
	{
		CGGEPItem* pGDNAs = pGGEP.Find( GGEP_HEADER_GDNA_PACKED_IPPORTS, 6 );
		if ( ! pGDNAs )
			// GDNA has a bug in their code; they send DIP but receive DIPP (fixed in the latest versions)
			pGDNAs = pGGEP.Find( GGEP_HEADER_GDNA_PACKED_IPPORTS_x, 6 );
		if ( pGDNAs && ( pGDNAs->m_nLength - pGDNAs->m_nPosition ) % 6 == 0 )
		{
			if ( nCount == -1 ) nCount = 0;
			while ( pGDNAs->m_nPosition != pGDNAs->m_nLength )
			{
				uint32_t nAddress = 0;
				uint16_t nPort = 0;
				pGDNAs->Read( (void*)&nAddress, 4 );
				pGDNAs->Read( (void*)&nPort, 2 );
				#ifdef _DEBUG
					 wprintf( L"Got GDNA host %s:%i\n", WideFromAscii( inet_ntoa( *(in_addr*)&nAddress ) ).c_str(), nPort );
				#endif
				CHostCacheHostPtr pCachedHost =
					HostCache.Gnutella1.Add( (in_addr*)&nAddress, nPort );
				if ( pCachedHost ) nCount++;
				HostCache.G1DNA.Add( (in_addr*)&nAddress, nPort, nullptr, 0, L"GDNA" );
			}
		}
	}

	return nCount;
}

void CG1Packet::GGEPWriteRandomCache(CGGEPBlock& pGGEP, const wchar_t* pszID)
{
	std::vector< sockaddr_in > pHosts;

	if ( RazaStrICmp( pszID, GGEP_HEADER_PACKED_IPPORTS ) == 0 )
	{
		std::lock_guard< decltype(HostCache.Gnutella1.m_pSection) > oLock( HostCache.Gnutella1.m_pSection );

		for ( CHostCacheIterator i = HostCache.Gnutella1.Begin();
			i != HostCache.Gnutella1.End(); ++i )
		{
			CHostCacheHostPtr pHost = (*i);

			// We won't provide Shareaza hosts for G1 cache, since users may disable
			// G1 and it will pollute the host caches ( ??? )
			if ( pHost->m_nFailures == 0 &&
				 pHost->m_bCheckedLocally &&
				! ( pHost->m_pVendor && pHost->m_pVendor->m_sCode == L"GDNA" ) )
			{
				sockaddr_in tmp = { AF_INET, pHost->m_nPort, pHost->m_pAddress };
				pHosts.push_back( tmp );
			}
		}
	}
	else if ( RazaStrICmp( pszID, GGEP_HEADER_GDNA_PACKED_IPPORTS ) == 0 ||
			  RazaStrICmp( pszID, GGEP_HEADER_GDNA_PACKED_IPPORTS_x ) == 0 )
	{
		std::lock_guard< decltype(HostCache.G1DNA.m_pSection) > oLock( HostCache.G1DNA.m_pSection );

		for ( CHostCacheIterator i = HostCache.G1DNA.Begin();
			i != HostCache.G1DNA.End(); ++i )
		{
			CHostCacheHostPtr pHost = (*i);

			// We won't provide Shareaza hosts for G1 cache, since users may disable
			// G1 and it will pollute the host caches ( ??? )
			if (  pHost->m_nFailures == 0 &&
				  pHost->m_bCheckedLocally &&
				( pHost->m_pVendor && pHost->m_pVendor->m_sCode == L"GDNA" ) )
			{
				sockaddr_in tmp = { AF_INET, pHost->m_nPort, pHost->m_pAddress };
				pHosts.push_back( tmp );
			}
		}
	}

	if ( ! pHosts.size() )
		return;

	while ( (uint32_t)pHosts.size() > Settings.Gnutella1.MaxHostsInPongs )
		pHosts.erase( pHosts.begin() + GetRandomNum( 0, (int32_t )pHosts.size() - 1 ) );

	if ( CGGEPItem* pItem = pGGEP.Add( pszID ) )
	{
		for ( int32_t i = 0; i < pHosts.size(); i++ )
		{
			pItem->Write( (void*)&pHosts[i].sin_addr.s_addr, 4 );
			pItem->Write( (void*)&pHosts[i].sin_port, 2 );
			#ifdef _DEBUG
				 wprintf( L"[G1] Sending host through pong (%s)\n", HostToString( &pHosts[i] ).c_str() );
			#endif
		}
	}
}

bool CG1Packet::ReadHUGE(CShareazaFile* pFile)
{
	uint32_t rem = GetRemaining();
	if ( rem == 0 )
		// End of packet
		return false;

	const uint8_t* p = GetCurrent();
	assert( *p == 'u' );

	// Find length of extension (till packet end, G1_PACKET_HIT_SEP or null bytes)
	uint32_t len = 0;
	for ( ; *p != G1_PACKET_HIT_SEP && *p && len < rem; ++p, ++len );

	p = GetCurrent();
	Seek( len, seekCurrent );

	if ( len < 4 || memcmp( p, "urn:", 4 ) != 0 )
		// Too short or unknown prefix
		return false;

	if ( len < 16 )
		// Just a flag that host want a HUGE
		return true;

	Hashes::Sha1Hash	oSHA1;
	Hashes::TigerHash	oTiger;
	Hashes::Ed2kHash	oED2K;
	Hashes::BtHash		oBTH;
	Hashes::Md5Hash		oMD5;

	std::wstring strURN( (const char*)p, (const char*)p + len );

	if ( oSHA1.fromUrn(  strURN.c_str() ) )			// Got SHA1
		pFile->m_oSHA1  = oSHA1;
	else if ( oTiger.fromUrn( strURN.c_str() ) )	// Got Tiger
		pFile->m_oTiger = oTiger;
	else if ( oED2K.fromUrn(  strURN.c_str() ) )	// Got ED2K
		pFile->m_oED2K  = oED2K;
	else if ( oMD5.fromUrn(   strURN.c_str() ) )	// Got MD5
		pFile->m_oMD5   = oMD5;
	else if ( oBTH.fromUrn(   strURN.c_str() ) )	// Got BTH base32
		pFile->m_oBTH   = oBTH;
	else if ( oBTH.fromUrn< Hashes::base16Encoding >( strURN.c_str() ) )	// Got BTH base16
		pFile->m_oBTH   = oBTH;

	return true;
}

bool CG1Packet::ReadXML(CSchemaPtr& pSchema, CXMLElement*& pXML)
{
	uint32_t rem = GetRemaining();
	if ( rem == 0 )
		// End of packet
		return false;

	const uint8_t* p = GetCurrent();
	assert( *p == '<' || *p == '{' );

	// Find length of extension (till packet end, G1_PACKET_HIT_SEP or null bytes)
	uint32_t len = 0;
	for ( ; *p != G1_PACKET_HIT_SEP && *p && len < rem; ++p, ++len );

	p = GetCurrent();
	Seek( len, seekCurrent );

	uint8_t* pTmp = nullptr;
	if ( len >= 9 && memcmp( p, "{deflate}", 9 ) == 0 )
	{
		// Compressed text
		p += 9;
		len -= 9;

		// Deflate data
		uint32_t nRealSize;
		pTmp = CZLib::Decompress( p, len, &nRealSize );
		if ( ! pTmp )
		{
			delete [] pTmp;
			return false;
		}
		p = pTmp;
		len = nRealSize;
	}
	else if ( len >= 11 && memcmp( p, "{plaintext}", 11 ) == 0 )
	{
		// Plain text with long header
		p += 11;
		len -= 11;
	}
	else if ( len >= 2 && memcmp( p, "{}", 2 ) == 0 )
	{
		// Plain text with short header
		p += 2;
		len -= 2;
	}

	if ( len < 2 )
		// Too short
		return false;

	std::wstring strXML( UTF8Decode( (const char*)p, len ) );

	// Fix <tag attribute="valueZ/> -> <tag attribute="value"/>
	//		szXML[ i ] = '\"';

	// Decode XML
	pXML = CXMLElement::FromString( strXML.c_str() );
	if ( ! pXML )
		// Reconstruct XML from non-XML legacy data
		pXML = AutoDetectSchema( strXML.c_str() );

	delete [] pTmp;
	if ( SchemaCache.Normalize( pSchema, pXML ) )
		return true;

	// Invalid XML
	if ( pXML )
	{
		pXML->Delete();
		pXML = nullptr;
	}

	return false;
}

CXMLElement* CG1Packet::AutoDetectSchema(const wchar_t* pszInfo)
{
	if ( wcsstr( pszInfo, L" Kbps" ) != nullptr &&
		 wcsstr( pszInfo, L" kHz " ) != nullptr )
	{
		return AutoDetectAudio( pszInfo );
	}

	return nullptr;
}

CXMLElement* CG1Packet::AutoDetectAudio(const wchar_t* pszInfo)
{
	int32_t nBitrate	= 0;
	int32_t nFrequency	= 0;
	int32_t nMinutes	= 0;
	int32_t nSeconds	= 0;
	bool bVariable	= false;

	if ( std::swscanf( pszInfo, L"%i Kbps %i kHz %i:%i", &nBitrate, &nFrequency,
		&nMinutes, &nSeconds ) != 4 )
	{
		bVariable = true;
		if ( std::swscanf( pszInfo, L"%i Kbps(VBR) %i kHz %i:%i", &nBitrate, &nFrequency,
			&nMinutes, &nSeconds ) != 4 )
			return nullptr;
	}

	if ( CXMLElement* pXML = new CXMLElement( nullptr, L"audio" ) )
	{
		std::wstring strValue;
		strValue = std::to_wstring( nMinutes * 60 + nSeconds );
		pXML->AddAttribute( L"seconds", strValue.c_str() );

		strValue = bVariable ? std::format( L"{}~", nBitrate ) : std::to_wstring( nBitrate );
		pXML->AddAttribute( L"bitrate", strValue.c_str() );

		return pXML;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// UDP packet handler

bool CG1Packet::OnPacket(const sockaddr_in* pHost)
{

	SmartDump( pHost, true, false );

	if ( ! Settings.Gnutella1.EnableToday ) return true;

	switch ( m_nType )
	{
	case G1_PACKET_PING:
		return OnPing( pHost );
	case G1_PACKET_PONG:
		return OnPong( pHost );
	case G1_PACKET_VENDOR:
		return OnVendor( pHost );
	case G1_PACKET_QUERY:
		return OnQuery( pHost );
	case G1_PACKET_HIT:
		return OnCommonHit( pHost );
	case G1_PACKET_PUSH:
		return OnPush( pHost );

#ifdef _DEBUG
	default:
		std::wstring tmp;
		tmp = std::format( L"Unknown packet from {}.",  HostToString( pHost ).c_str()  );
		Debug( tmp.c_str() );
#endif // _DEBUG
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// PING packet handler for G1UDP

bool CG1Packet::OnPing(const sockaddr_in* pHost)
{

	bool bSCP = false;
	bool bDNA = false;

	if ( Settings.Gnutella1.EnableGGEP )
	{
		CGGEPBlock pGGEP;
		if ( pGGEP.ReadFromPacket( this ) )
		{
			if ( pGGEP.Find( GGEP_HEADER_SUPPORT_CACHE_PONGS  ) )
			{
				bSCP = true;
			}

			if ( pGGEP.Find( GGEP_HEADER_SUPPORT_GDNA  ) )
			{
				bDNA = true;
			}
		}
	}

	// Get statistics about how many files we are sharing
	uint64_t nMyVolume = 0;
	uint32_t nMyFiles = 0;
	LibraryMaps.GetStatistics( &nMyFiles, &nMyVolume );

	// Make a new pong packet, the response to a ping
	CG1Packet* pPong = New( G1_PACKET_PONG, m_nHops, m_oGUID );

	pPong->WriteShortLE( htons( Network.m_pHost.sin_port ) );
	pPong->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
	pPong->WriteLongLE( nMyFiles );
	pPong->WriteLongLE( (uint32_t)nMyVolume );

	if ( Settings.Gnutella1.EnableGGEP )
	{
		CGGEPBlock pGGEP;

		// TODO: Gnutella 1 DHT
		//	{
		//	}
		//}

		if ( CGGEPItem* pItem = pGGEP.Add( GGEP_HEADER_DAILY_AVERAGE_UPTIME ) )
		{
			pItem->WriteVary( Network.GetStableTime() );
		}

		// TODO: Gnutella 1 Client Locale
		//{
		//}

		// TODO: Gnutella 1 TLS
		//{
		//}

		if ( CGGEPItem* pItem = pGGEP.Add( GGEP_HEADER_VENDOR_INFO ) )
		{
			pItem->Write( VENDOR_CODE, 4 );
			pItem->WriteByte( (uint8_t)( ( theApp.m_nVersion[ 0 ] << 4 ) | theApp.m_nVersion[ 1 ] ) );
		}

		if ( bSCP )
		{
			GGEPWriteRandomCache( pGGEP, GGEP_HEADER_PACKED_IPPORTS );
		}

		if ( bDNA && Settings.Experimental.EnableDIPPSupport )
		{
			GGEPWriteRandomCache( pGGEP, GGEP_HEADER_GDNA_PACKED_IPPORTS );
		}

		pGGEP.Write( pPong );
	}

	Datagrams.Send( pHost, pPong );

	return true;
}

//////////////////////////////////////////////////////////////////////
// PONG packet handler

bool CG1Packet::OnPong(const sockaddr_in* pHost)
{

	if ( m_nLength < 14 )
	{
		return false;
	}

	uint16_t nPort     = ReadShortLE(); // 2 bytes, port number (do) of us? the remote computer? the computer that sent the packet?
	uint32_t nAddress = ReadLongLE();  // 4 bytes, IP address
	uint32_t nFiles   = ReadLongLE();  // 4 bytes, the number of files the source computer is sharing
	uint32_t nVolume  = ReadLongLE();  // 4 bytes, the total size of all those files

	if ( Security.IsDenied( (in_addr*)&nAddress ) )
	{
		return true;
	}

	(void)nFiles;
	(void)nVolume;

	std::wstring strVendorCode;
	char nVersion[ 4 ] = {};
	uint32_t nUptime = 0;
	bool bUltrapeer = false;
	bool bGDNA = false;
	int32_t nCachedHostsCount = -1;

	if ( m_nLength > 14 && Settings.Gnutella1.EnableGGEP )
	{
		CGGEPBlock pGGEP;
		if ( pGGEP.ReadFromPacket( this ) )
		{
			// Read vendor code
			if ( CGGEPItem* pVC = pGGEP.Find( GGEP_HEADER_VENDOR_INFO, 4  ) )
			{
				char szaVendor[ 5 ] = {};
				pVC->Read( szaVendor, 4 );
				strVendorCode = WideFromAscii( szaVendor );
				if ( pVC->m_nLength == 5 )
				{
					uint8_t nVersionPacked = pVC->ReadByte();
					nVersion[ 0 ] = ( nVersionPacked >> 4 ) & 0x0f;
					nVersion[ 1 ] = nVersionPacked & 0x0f;
				}
			}

			// Read daily uptime
			if ( CGGEPItem* pDU = pGGEP.Find( GGEP_HEADER_DAILY_AVERAGE_UPTIME, 1  ) )
			{
				pDU->Read( (void*)&nUptime, 4 );
			}

			if ( pGGEP.Find( GGEP_HEADER_UP_SUPPORT  ) )
			{
				bUltrapeer = true;
			}

			if ( pGGEP.Find( GGEP_HEADER_SUPPORT_GDNA  ) )
			{
				bGDNA = true;
			}

			nCachedHostsCount = GGEPReadCachedHosts( pGGEP );
		}
	}

	if ( bUltrapeer )
	{
		HostCache.Gnutella1.Add( (in_addr*)&nAddress, nPort, &pHost->sin_addr, 0, strVendorCode.c_str(), nUptime );

		if ( bGDNA )
			HostCache.G1DNA.Add( (in_addr*)&nAddress, nPort, &pHost->sin_addr, 0, strVendorCode.c_str(), nUptime );
	}

	// Update Gnutella UDPHC state
	if ( nCachedHostsCount > 0 )
	{
		if ( CDiscoveryService* pService = DiscoveryServices.GetByAddress(
			&(pHost->sin_addr) , ntohs( pHost->sin_port ),
			CDiscoveryService::dsGnutellaUDPHC ) )
		{
			pService->OnSuccess();
			pService->m_nHosts = nCachedHostsCount;
			pService->OnCopyGiven();
		}
	}

	return true;
}

bool CG1Packet::OnVendor(const sockaddr_in* pHost)
{
	if ( m_nLength < 8 || ! Settings.Gnutella1.VendorMsg )
	{
		return true;
	}

	// Read the vendor, function, and version numbers from the packet payload
	uint32_t nVendor  = ReadLongBE();  // 4 bytes, vendor code in ASCII characters, like "RAZA" (do)
	uint16_t nFunction = ReadShortLE(); // 2 bytes, function (do)
	uint16_t nVersion  = ReadShortLE(); // 2 bytes, version (do)

	if ( nVendor == 'LIME' )
	{
		if ( nFunction == 23 && nVersion == 2 )
		{
			// TODO: HEAD ping
			return true;
		}
	}

#ifdef _DEBUG
	std::wstring tmp;
	tmp = std::format( L"Received vendor packet from {} Function: {} Version: {}.", 
		HostToString( pHost ).c_str(),  nFunction,  nVersion  );
	Debug( tmp.c_str() );
#endif //_DEBUG
	pHost;

	return true;
}

bool CG1Packet::OnQuery(const sockaddr_in* pHost)
{

	// if the packet payload is too long
	if ( m_nLength > Settings.Gnutella1.MaximumQuery )
	{
		return false;
	}

	// if TTL is wrong
	if ( m_nTTL > 1 )
	{
		return true;
	}

	CQuerySearchPtr pSearch = CQuerySearch::FromPacket( this, (sockaddr*) pHost );
	if ( ! pSearch || pSearch->m_bDropMe )
	{
		if ( ! pSearch )
		{
			#ifdef _DEBUG
				 Debug( L"Malformed Query." );
			#endif
		}
		return true;
	}

	Network.OnQuerySearch( new CLocalSearch( pSearch, PROTOCOL_G1 ) );

	return true;
}

bool CG1Packet::OnCommonHit(const sockaddr_in* pHost)
{
	if ( m_nLength < 11 + Hashes::Guid::byteCount )
	{
		return false;
	}

	// if TTL is wrong
	if ( m_nTTL > 1 )
	{
		return true;
	}

	int32_t nHops = 0;
	CQueryHit* pHits = CQueryHit::FromG1Packet( this, &nHops );

	if ( pHits == nullptr )
	{
		#ifdef _DEBUG
			 Debug( L"Malformed Hit" );
		#endif
		return true;
	}

	if ( Security.IsDenied( &pHits->m_pAddress ) )
	{
		pHits->Delete();
		return true;
	}

	if ( ! pHits->m_bBogus )
	{
		// Don't route exceeded hits
		if ( nHops <= (int32_t)Settings.Gnutella1.MaximumTTL &&
			SearchManager.OnQueryHits( pHits ) )
		{
			Network.RouteHits( pHits, this );
		}
	}

	Network.OnQueryHits( pHits );

	return true;
}

bool CG1Packet::OnPush(const sockaddr_in* pHost)
{
	if ( m_nLength < 26 )
	{
		return false;
	}

	Hashes::Guid oClientID;
	Read( oClientID );
	uint32_t nFileIndex = ReadLongLE();  // 4 bytes, the file index
	uint32_t nAddress   = ReadLongLE();  // 4 bytes, the IP address of
	uint16_t nPort       = ReadShortLE(); // 2 bytes, the port number

	if ( Security.IsDenied( (in_addr*)&nAddress ) )
	{
		return true;
	}

	if ( m_nLength > 26 )
	{
		CGGEPBlock pGGEP;
		pGGEP.ReadFromPacket( this );
	}

	if ( ! nPort || ( m_nHops && (
		Network.IsFirewalledAddress( (in_addr*)&nAddress ) ||
		Network.IsReserved( (in_addr*)&nAddress ) ) ) )
	{
		return true;
	}

	if ( validAndEqual( oClientID, Hashes::Guid( MyProfile.oGUID ) ) )
	{
		Handshakes.PushTo( (in_addr*)&nAddress, nPort, nFileIndex );
		return true;
	}

	return true;
}

void GGEPReadHashItem(CGGEPItem* pItemPos,
	Hashes::Sha1Hash& oSHA1, Hashes::TigerHash& oTiger,
	Hashes::Ed2kHash& oED2K, Hashes::BtHash& oBTH,
	Hashes::Md5Hash& oMD5)
{
			switch ( pItemPos->m_pBuffer[0] )
			{
			case GGEP_H_SHA1:
				if ( pItemPos->m_nLength == 20 + 1 )
				{
					oSHA1 = reinterpret_cast< Hashes::Sha1Hash::RawStorage& >(
						pItemPos->m_pBuffer[ 1 ] );
				}
				break;

			case GGEP_H_BITPRINT:
				if ( pItemPos->m_nLength == 24 + 20 + 1 )
				{
					oSHA1 = reinterpret_cast< Hashes::Sha1Hash::RawStorage& >(
						pItemPos->m_pBuffer[ 1 ] );
					oTiger = reinterpret_cast< Hashes::TigerHash::RawStorage& >(
						pItemPos->m_pBuffer[ 21 ] );
				}
				break;

			case GGEP_H_MD5:
				if ( pItemPos->m_nLength == 16 + 1 )
				{
					oMD5 = reinterpret_cast< Hashes::Md5Hash::RawStorage& >(
						pItemPos->m_pBuffer[ 1 ] );
				}
				break;

			case GGEP_H_MD4:
				if ( pItemPos->m_nLength == 16 + 1 )
				{
					oED2K = reinterpret_cast< Hashes::Ed2kHash::RawStorage& >(
						pItemPos->m_pBuffer[ 1 ] );
				}
				break;

			case GGEP_H_UUID:
				// Unsupported
				break;

			default:
				break;
			}
}
