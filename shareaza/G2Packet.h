#pragma once

// #define DEBUG_G2 // Uncomment this to get beautiful dump in Packet Dump window

#include "Packet.h"

class CG1Packet;

typedef uint64_t G2_PACKET;

inline constexpr G2_PACKET MakeG2Packet(
	uint8_t a, uint8_t b, uint8_t c, uint8_t d,
	uint8_t e, uint8_t f, uint8_t g, uint8_t h)
{
	return (G2_PACKET)a
		| ( (G2_PACKET)b << 8 )
		| ( (G2_PACKET)c << 16 )
		| ( (G2_PACKET)d << 24 )
		| ( (G2_PACKET)e << 32 )
		| ( (G2_PACKET)f << 40 )
		| ( (G2_PACKET)g << 48 )
		| ( (G2_PACKET)h << 56 );
}

inline uint8_t G2TypeLen(G2_PACKET pType)
{
	for ( uint8_t nLen = 0 ; nLen < 8 ; ++nLen )
		if ( ( ( pType >> ( nLen * 8 ) ) & 0xFFULL ) == 0 )
			return nLen;
	return 8;
}

inline size_t G2PacketLen(G2_PACKET pType, size_t nLength)
{
	return 1 + ( ( nLength > 0xFFFF ) ? 3 : ( ( nLength > 0xFF ) ? 2 : 1 ) )
		+ G2TypeLen( pType ) + nLength;
}

//
// G2 Packet Flags
//

#define G2_FLAG_COMPOUND	0x04
#define G2_FLAG_BIG_ENDIAN	0x02

//
// G2 Packet Types
//

const G2_PACKET G2_PACKET_NULL				= MakeG2Packet(  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_BODY				= MakeG2Packet( 'B', 'O', 'D', 'Y',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_BOGUS				= MakeG2Packet( 'B', 'O', 'G', 'U', 'S',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_BROWSE_HOST		= MakeG2Packet( 'B', 'H',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_BROWSE_PROFILE	= MakeG2Packet( 'B', 'U', 'P',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CACHED_HUB		= MakeG2Packet( 'C', 'H',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CACHED_SOURCES	= MakeG2Packet( 'C', 'S', 'C',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/CSC - Cached Source Count
const G2_PACKET G2_PACKET_CHAT_ACCEPT		= MakeG2Packet( 'A', 'C', 'C', 'E', 'P', 'T',  0 ,  0  );
const G2_PACKET G2_PACKET_CHAT_ACTION		= MakeG2Packet( 'A', 'C', 'T',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CHAT_ANSWER		= MakeG2Packet( 'C', 'H', 'A', 'T', 'A', 'N', 'S',  0  );
const G2_PACKET G2_PACKET_CHAT_AWAY			= MakeG2Packet( 'A', 'W', 'A', 'Y',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CHAT_DENY			= MakeG2Packet( 'D', 'E', 'N', 'Y',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CHAT_MESSAGE		= MakeG2Packet( 'C', 'M', 'S', 'G',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CHAT_REQUEST		= MakeG2Packet( 'C', 'H', 'A', 'T', 'R', 'E', 'Q',  0  );
const G2_PACKET G2_PACKET_COLLECTION		= MakeG2Packet( 'C', 'O', 'L', 'L', 'E', 'C', 'T',  0  );
const G2_PACKET G2_PACKET_COMMENT			= MakeG2Packet( 'C', 'O', 'M',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/COM - User Comment
const G2_PACKET G2_PACKET_CRAWL_ANS			= MakeG2Packet( 'C', 'R', 'A', 'W', 'L', 'A',  0 ,  0  );
const G2_PACKET G2_PACKET_CRAWL_REQ			= MakeG2Packet( 'C', 'R', 'A', 'W', 'L', 'R',  0 ,  0  );
const G2_PACKET G2_PACKET_CRAWL_REXT		= MakeG2Packet( 'R', 'E', 'X', 'T',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CRAWL_RGPS		= MakeG2Packet( 'R', 'G', 'P', 'S',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CRAWL_RLEAF		= MakeG2Packet( 'R', 'L', 'E', 'A', 'F',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CRAWL_RNAME		= MakeG2Packet( 'R', 'N', 'A', 'M', 'E',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_DESCRIPTIVE_NAME	= MakeG2Packet( 'D', 'N',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/DN - Descriptive Name (Generic) Criteria
const G2_PACKET G2_PACKET_DISCOVERY			= MakeG2Packet( 'D', 'I', 'S',  0 ,  0 ,  0 ,  0 ,  0  );	// Extension. UDP request for node /KHL (Ryo-oh-ki)
const G2_PACKET G2_PACKET_DISCOVERY_ANS		= MakeG2Packet( 'D', 'I', 'S', 'C', 'A',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_DISCOVERY_HUB		= MakeG2Packet( 'D', 'I', 'S', 'C', 'H',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_DISCOVERY_LOG		= MakeG2Packet( 'D', 'I', 'S', 'C', 'L',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_DISCOVERY_REQ		= MakeG2Packet( 'D', 'I', 'S', 'C', 'R',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_FILES				= MakeG2Packet( 'F', 'I', 'L', 'E', 'S',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_FROM_ADDRESS		= MakeG2Packet( 'F', 'R',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_FW				= MakeG2Packet( 'F', 'W',  0 ,  0 ,  0 ,  0 ,  0 ,  0  ); // Extension. LNI Firewall Flag. From GnucDNAR3
const G2_PACKET G2_PACKET_G1				= MakeG2Packet( 'G', '1',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_GPS				= MakeG2Packet( 'G', 'P', 'S',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_GROUP_ID			= MakeG2Packet( 'G',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/G - Group Identifier
const G2_PACKET G2_PACKET_HAW				= MakeG2Packet( 'H', 'A', 'W',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_HIT				= MakeG2Packet( 'Q', 'H', '2',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2 - Query Hit
const G2_PACKET G2_PACKET_HIT_DESCRIPTOR	= MakeG2Packet( 'H',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H - Hit Descriptor
const G2_PACKET G2_PACKET_HIT_GROUP			= MakeG2Packet( 'H', 'G',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/HG - Hit Group Descriptor
const G2_PACKET G2_PACKET_HIT_WRAP			= MakeG2Packet( 'Q', 'H', '1',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_HIT_ALT			= MakeG2Packet( 'A', 'L', 'T',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/ALT - Alternate Locations 
const G2_PACKET G2_PACKET_HIT_CREATION_TIME	= MakeG2Packet( 'C', 'T',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/CT - Creation Time
const G2_PACKET G2_PACKET_HORIZON			= MakeG2Packet( 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_HUB				= MakeG2Packet( 'H', 'U', 'B',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_HUB_STATUS		= MakeG2Packet( 'H', 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_INTEREST			= MakeG2Packet( 'I',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_KHL				= MakeG2Packet( 'K', 'H', 'L',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_KHL_ANS			= MakeG2Packet( 'K', 'H', 'L', 'A',  0 ,  0 ,  0 ,  0  );	// Answer on G2_PACKET_KHL_REQ packet below
const G2_PACKET G2_PACKET_KHL_REQ			= MakeG2Packet( 'K', 'H', 'L', 'R',  0 ,  0 ,  0 ,  0  );	// UDPKHL request used for "ukhl:"-caches during G2 boot process
const G2_PACKET G2_PACKET_LEAF				= MakeG2Packet( 'L', 'E', 'A', 'F',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_LIBRARY_STATUS	= MakeG2Packet( 'L', 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_LNI				= MakeG2Packet( 'L', 'N', 'I',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_METADATA			= MakeG2Packet( 'M', 'D',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/MD - Metadata
const G2_PACKET G2_PACKET_NAME				= MakeG2Packet( 'N', 'A', 'M', 'E',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NEIGHBOUR_HUB		= MakeG2Packet( 'N', 'H',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NEIGHBOUR_LEAF	= MakeG2Packet( 'N', 'L',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// Extension. /CRAWL leaf info
const G2_PACKET G2_PACKET_NICK				= MakeG2Packet( 'N', 'I', 'C', 'K',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NODE_ADDRESS		= MakeG2Packet( 'N', 'A',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NODE_GUID			= MakeG2Packet( 'G', 'U',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NODE_INFO			= MakeG2Packet( 'N', 'I',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// Obsolete. Equal to G2_PACKET_NODE_ADDRESS
const G2_PACKET G2_PACKET_OBJECT_ID			= MakeG2Packet( 'I', 'D',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/ID - Object Identifier
const G2_PACKET G2_PACKET_PARTIAL			= MakeG2Packet( 'P', 'A', 'R', 'T',  0 ,  0 ,  0 ,  0  );	// /QH2/H/PART - Partial Content Tag
const G2_PACKET G2_PACKET_PEER_BUSY			= MakeG2Packet( 'B', 'U', 'S', 'Y',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PEER_FIREWALLED	= MakeG2Packet( 'F', 'W',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PEER_STATUS		= MakeG2Packet( 'S', 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PEER_UNSTABLE		= MakeG2Packet( 'U', 'N', 'S', 'T', 'A',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PHYSICAL_FOLDER	= MakeG2Packet( 'P', 'F',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PING				= MakeG2Packet( 'P', 'I',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PONG				= MakeG2Packet( 'P', 'O',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PROFILE			= MakeG2Packet( 'U', 'P', 'R', 'O',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PROFILE_AVATAR	= MakeG2Packet( 'U', 'P', 'R', 'O', 'A', 'V', 'T', 'R' );
const G2_PACKET G2_PACKET_PROFILE_CHALLENGE	= MakeG2Packet( 'U', 'P', 'R', 'O', 'C',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PROFILE_DELIVERY	= MakeG2Packet( 'U', 'P', 'R', 'O', 'D',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PUSH				= MakeG2Packet( 'P', 'U', 'S', 'H',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QHT				= MakeG2Packet( 'Q', 'H', 'T',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QKY				= MakeG2Packet( 'Q', 'K', 'Y',  0 ,  0 ,  0 ,  0 ,  0  );	// Extension. /Q2 query key without /Q2/UDP
const G2_PACKET G2_PACKET_QUERY				= MakeG2Packet( 'Q', '2',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_ACK			= MakeG2Packet( 'Q', 'A',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_ADDRESS		= MakeG2Packet( 'Q', 'N', 'A',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_CACHED		= MakeG2Packet( 'C', 'A', 'C', 'H', 'E', 'D',  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_DONE		= MakeG2Packet( 'D',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_KEY			= MakeG2Packet( 'Q', 'K',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_KEY_ANS		= MakeG2Packet( 'Q', 'K', 'A',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_KEY_REQ		= MakeG2Packet( 'Q', 'K', 'R',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_REFRESH		= MakeG2Packet( 'R', 'E', 'F',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_SEARCH		= MakeG2Packet( 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_QUERY_WRAP		= MakeG2Packet( 'Q', '1',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// Obsolete
const G2_PACKET G2_PACKET_RELAY				= MakeG2Packet( 'R', 'E', 'L', 'A', 'Y',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_REQUEST_ADDRESS	= MakeG2Packet( 'R', 'N', 'A',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_RETRY_AFTER		= MakeG2Packet( 'R', 'A',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_SELF				= MakeG2Packet( 'S', 'E', 'L', 'F',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_SEND_ADDRESS		= MakeG2Packet( 'S', 'N', 'A',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_SIZE				= MakeG2Packet( 'S', 'Z',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/SZ - Object Size
const G2_PACKET G2_PACKET_SIZE_RESTRICTION	= MakeG2Packet( 'S', 'Z', 'R',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_TIMESTAMP			= MakeG2Packet( 'T', 'S',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_TO				= MakeG2Packet( 'T', 'O',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_UDP				= MakeG2Packet( 'U', 'D', 'P',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_URL				= MakeG2Packet( 'U', 'R', 'L',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/URL - Universal Resource Location
const G2_PACKET G2_PACKET_URN				= MakeG2Packet( 'U', 'R', 'N',  0 ,  0 ,  0 ,  0 ,  0  );	// /QH2/H/URN - Universal Resource Name
const G2_PACKET G2_PACKET_USER_GUID			= MakeG2Packet( 'U', 'S', 'E', 'R', 'G', 'U', 'I', 'D' );
const G2_PACKET G2_PACKET_VENDOR			= MakeG2Packet( 'V',  0 ,  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_VERSION			= MakeG2Packet( 'C', 'V',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_VIRTUAL_FOLDER	= MakeG2Packet( 'V', 'F',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_XML				= MakeG2Packet( 'X', 'M', 'L',  0 ,  0 ,  0 ,  0 ,  0  );
// GnucDNA Extensions
const G2_PACKET G2_PACKET_CONNECT_REQUEST	= MakeG2Packet( 'C', 'R',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_MODE_CHANGE_REQ	= MakeG2Packet( 'M', 'C', 'R',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_MODE_CHANGE_ACK	= MakeG2Packet( 'M', 'C', 'A',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PRIVATE_MESSAGE	= MakeG2Packet( 'P', 'M',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_IDENT				= MakeG2Packet( 'I', 'D', 'E', 'N', 'T',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_TEST_FIREWALL		= MakeG2Packet( 'T', 'F', 'W',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CLOSE				= MakeG2Packet( 'C', 'L', 'O', 'S', 'E',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_dna				= MakeG2Packet( 'd', 'n', 'a',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_HUB_ABLE			= MakeG2Packet( 'H', 'A',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_PEER_BEHINDROUTER	= MakeG2Packet( 'R', 'T', 'R',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CPU_AND_MEMORY	= MakeG2Packet( 'H', 'A',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_UPTIME			= MakeG2Packet( 'U', 'P',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NETWORK_BANDWIDTH	= MakeG2Packet( 'N', 'B', 'W',  0 ,  0 ,  0 ,  0 ,  0  );
// Shareaza Plus Extras
const G2_PACKET G2_PACKET_WEB_FW_CHECK		= MakeG2Packet( 'J', 'C', 'T',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_NAT_DESC			= MakeG2Packet( 'N', 'A', 'T',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_SFL_DESC			= MakeG2Packet( 'S', 'F', 'L',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_VER_DESC			= MakeG2Packet( 'V', 'E', 'R',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_AGENT_NAME		= MakeG2Packet( 'A', 'N',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_AGENT_VERSION		= MakeG2Packet( 'A', 'V',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_VENDORCODE		= MakeG2Packet( 'V', 'C',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_FOLDERNAME		= MakeG2Packet( 'F', 'N',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_SRC_IP_AND_PORT	= MakeG2Packet( 'S', 'I', 'P', 'P',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_DST_IP_AND_PORT	= MakeG2Packet( 'D', 'I', 'P', 'P',  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_G2DESC			= MakeG2Packet( 'G', '2',  0 ,  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_UDPKHL_DESC		= MakeG2Packet( 'U', 'D', 'P', 'K', 'H', 'L',  0 ,  0  );
const G2_PACKET G2_PACKET_PEER_NOTFIREWALLED= MakeG2Packet( 'N', 'F', 'W',  0 ,  0 ,  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_TCP_NOT_FIREWALLED= MakeG2Packet( 'T', 'C', 'P', 'N', 'F', 'W',  0 ,  0  );
const G2_PACKET G2_PACKET_UDP_NOT_FIREWALLED= MakeG2Packet( 'U', 'D', 'P', 'N', 'F', 'W',  0 ,  0  );
const G2_PACKET G2_PACKET_TCP_FIREWALLED	= MakeG2Packet( 'T', 'C', 'P', 'F', 'W',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_UDP_FIREWALLED	= MakeG2Packet( 'U', 'D', 'P', 'F', 'W',  0 ,  0 ,  0  );
const G2_PACKET G2_PACKET_CONNECT			= MakeG2Packet( 'C', 'O', 'N', 'N', 'E', 'C', 'T',  0  );
const G2_PACKET G2_PACKET_CONNECT_ACK		= MakeG2Packet( 'C', 'O', 'N', 'N', 'A', 'C', 'K',  0  );
const G2_PACKET G2_PACKET_YOURIP			= MakeG2Packet( 'Y', 'O', 'U', 'R', 'I', 'P',  0 ,  0  );	// Your IP extension for KHL/KHLA
const G2_PACKET G2_PACKET_HASHED_URN		= MakeG2Packet( 'H', 'U', 'R', 'N',  0 ,  0 ,  0 ,  0  );	// hashed URNs
const G2_PACKET G2_PACKET_HASHED_KEYWORD	= MakeG2Packet( 'H', 'K', 'E', 'Y',  0 ,  0 ,  0 ,  0  );	// hashed keywords

//
// G2 SS
//

#define G2_SS_PUSH		0x01
#define G2_SS_BUSY		0x02
#define G2_SS_STABLE	0x04

class CG2Packet : public CPacket
{
// Construction
protected:
	CG2Packet();
	virtual ~CG2Packet();

// Attributes
public:
	G2_PACKET	m_nType;
	bool		m_bCompound;

// Operations
public:
	void	WritePacket(CG2Packet* pPacket);
	void	WritePacket(G2_PACKET nType, uint32_t nLength, bool bCompound = false);
	bool	ReadPacket(G2_PACKET& nType, uint32_t& nLength, bool* pbCompound = nullptr);
	bool	SkipCompound();
	bool	SkipCompound(uint32_t& nLength, uint32_t nRemaining = 0);
	bool	GetTo(Hashes::Guid& oGUID);
	bool	SeekToWrapped();
public:
	virtual void	Reset();
	CG2Packet*		Clone() const;
	virtual std::wstring	ReadString(uint32_t nMaximum = 0xFFFFFFFF);
	virtual void	WriteString(const wchar_t* pszString, bool bNull = true);
	virtual int32_t		GetStringLen(const wchar_t* pszString) const;
	virtual void	ToBuffer(CBuffer* pBuffer, bool bTCP = true);

#ifdef _DEBUG
	virtual void	Debug(const wchar_t* pszReason) const;
#endif // _DEBUG

public:
	static CG2Packet* ReadBuffer(CBuffer* pBuffer);

	virtual void	WriteString(const char* pszString, bool bNull = true);

// Inlines
public:
	inline bool IsType(G2_PACKET nType) const
	{
		return nType == m_nType;
	}

	virtual std::wstring GetType() const;

#ifdef DEBUG_G2
	virtual std::wstring ToASCII() const;
	std::wstring Dump(uint32_t nTotal);
#endif // DEBUG_G2

// Packet Pool
protected:
	class CG2PacketPool : public CPacketPool
	{
	public:
		virtual ~CG2PacketPool() { Clear(); }
	protected:
		virtual void NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch);
		virtual void FreePoolImpl(CPacket* pPool);
	};

	static CG2PacketPool POOL;

// Construction
public:
	inline static CG2Packet* New(G2_PACKET nType = G2_PACKET_NULL, bool bCompound = false)
	{
		CG2Packet* pPacket = (CG2Packet*)POOL.New();

		if ( nType != G2_PACKET_NULL )
		{
			pPacket->m_nType = nType;
		}

		pPacket->m_bCompound = bCompound;

		return pPacket;
	}

	static CG2Packet* New(uint8_t* pSource);
	static CG2Packet* New(G2_PACKET nType, CG1Packet* pWrap, int32_t nMinTTL = 255);

	inline virtual void Delete()
	{
		POOL.Delete(  this  );
	}

	// Packet handler
	virtual bool OnPacket(const sockaddr_in* pHost);
	virtual bool OnPacket(const sockaddr_in6* pHost);

protected:
	bool OnPing(const sockaddr_in* pHost);
	bool OnPing(const sockaddr_in6* pHost);
	bool OnPong(const sockaddr_in* pHost);
	bool OnPong(const sockaddr_in6* pHost);
	bool OnQuery(const sockaddr* pHost);
	bool OnQueryAck(const sockaddr_in* pHost);
	bool OnCommonHit(const sockaddr_in* pHost);
	bool OnQueryKeyRequest(const sockaddr_in* pHost);
	bool OnQueryKeyAnswer(const sockaddr_in* pHost);
	bool OnPush(const sockaddr* pHost);
	bool OnCrawlRequest(const sockaddr_in* pHost);
	bool OnCrawlAnswer(const sockaddr_in* pHost);
	bool OnDiscovery(const sockaddr_in* pHost);
	bool OnKHL(const sockaddr_in* pHost);
	bool OnKHLA(const sockaddr_in* pHost);
	bool OnKHLR(const sockaddr_in* pHost);

	friend class CG2Packet::CG2PacketPool;

private:
	CG2Packet(const CG2Packet&);
};

inline void CG2Packet::CG2PacketPool::NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch)
{
	nPitch	= sizeof(CG2Packet);
	pPool	= new CG2Packet[ nSize ];
}

inline void CG2Packet::CG2PacketPool::FreePoolImpl(CPacket* pPacket)
{
	delete [] (CG2Packet*)pPacket;
}
