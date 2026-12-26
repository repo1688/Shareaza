#pragma once

#include "Packet.h"

class CBENode;

// http://wiki.theory.org/BitTorrentSpecification

#define BT_PROTOCOL_HEADER			"\023BitTorrent protocol"
#define BT_PROTOCOL_HEADER_LEN		20

#define DEFAULT_BT_MCAST_ADDRESS	"239.192.152.143"
#define DEFAULT_BT_MCAST_PORT		6771

// Protocol flags					   7 6 5 4 3 2 1 0
#define BT_FLAG_EXTENSION			0x0000100000000000ui64
#define BT_FLAG_DHT_PORT			0x0100000000000000ui64
#define BT_FLAG_FAST_PEERS			0x0400000000000000ui64
#define BT_FLAG_NAT_TRAVERSAL		0x0800000000000000ui64

//
// Packet Types
//

#define BT_PACKET_CHOKE				0
#define BT_PACKET_UNCHOKE			1
#define BT_PACKET_INTERESTED		2
#define BT_PACKET_NOT_INTERESTED	3
#define BT_PACKET_HAVE				4
#define BT_PACKET_BITFIELD			5
#define BT_PACKET_REQUEST			6
#define BT_PACKET_PIECE				7
#define BT_PACKET_CANCEL			8
#define BT_PACKET_DHT_PORT			9
#define BT_PACKET_EXTENSION			20	// Extension Protocol - http://www.bittorrent.org/beps/bep_0010.html

#define BT_PACKET_HANDSHAKE			128	// Shareaza Extension Protocol
#define BT_PACKET_SOURCE_REQUEST	129
#define BT_PACKET_SOURCE_RESPONSE	130

#define BT_PACKET_KEEPALIVE			255

// Packet extensions (for BT_PACKET_EXTENSION)

#define BT_EXTENSION_HANDSHAKE		0
#define BT_EXTENSION_UT_PEX			1
#define BT_EXTENSION_UT_METADATA	2	// Extension for Peers to Send Metadata Files - http://www.bittorrent.org/beps/bep_0009.html
#define BT_EXTENSION_LT_TEX			3	// Tracker exchange extension - http://www.bittorrent.org/beps/bep_0028.html

#define BT_EXTENSION_NOP			255	// Packet without standard header i.e. bencoded data only

// Packet extensions (for BT_PACKET_HANDSHAKE)

#define BT_HANDSHAKE_SOURCE			2	// Source Exchange extension

// Packet metadata type (for EXTENDED_PACKET_UT_METADATA)

#define UT_METADATA_REQUEST			0
#define UT_METADATA_DATA			1
#define UT_METADATA_REJECT			2

inline const char* const BT_DICT_ADDED			= "added";
inline const char* const BT_DICT_ADDED_F		= "added.f";
inline const char* const BT_DICT_ADDED6			= "added6";
inline const char* const BT_DICT_ADDED6_F		= "added6.f";
inline const char* const BT_DICT_ANNOUNCE_PEER	= "announce_peer";
inline const char* const BT_DICT_COMPLETE		= "complete";
inline const char* const BT_DICT_DATA			= "a";
inline const char* const BT_DICT_DOWNLOADED		= "downloaded";
inline const char* const BT_DICT_DROPPED		= "dropped";
inline const char* const BT_DICT_DROPPED6		= "dropped6";
inline const char* const BT_DICT_ERROR			= "e";
inline const char* const BT_DICT_ERROR_LONG		= "error";
inline const char* const BT_DICT_EXT_MSG		= "m";					// Dictionary of supported extension messages
inline const char* const BT_DICT_FAILURE		= "failure reason";
inline const char* const BT_DICT_FILES			= "files";
inline const char* const BT_DICT_FIND_NODE		= "find_node";
inline const char* const BT_DICT_GET_PEERS		= "get_peers";
inline const char* const BT_DICT_ID				= "id";
inline const char* const BT_DICT_INCOMPLETE		= "incomplete";
inline const char* const BT_DICT_INTERVAL		= "interval";
inline const char* const BT_DICT_LT_TEX			= "lt_tex";
inline const char* const BT_DICT_METADATA_SIZE	= "metadata_size";
inline const char* const BT_DICT_MSG_TYPE		= "msg_type";
inline const char* const BT_DICT_NAME			= "name";
inline const char* const BT_DICT_NICKNAME		= "nickname";
inline const char* const BT_DICT_NODES			= "nodes";
inline const char* const BT_DICT_PEERS			= "peers";
inline const char* const BT_DICT_PEERS6			= "peers6";
inline const char* const BT_DICT_PEER_ID		= "peer id";
inline const char* const BT_DICT_PEER_IP		= "ip";
inline const char* const BT_DICT_PEER_PORT		= "port";
inline const char* const BT_DICT_PEER_URL		= "url";
inline const char* const BT_DICT_PIECE			= "piece";
inline const char* const BT_DICT_PING			= "ping";
inline const char* const BT_DICT_PORT			= "p";					// Local TCP listen port
inline const char* const BT_DICT_QUERY			= "q";
inline const char* const BT_DICT_RESPONSE		= "r";
inline const char* const BT_DICT_REQQ			= "reqq";
inline const char* const BT_DICT_SRC_EXCHANGE	= "source-exchange";
inline const char* const BT_DICT_TOKEN			= "token";
inline const char* const BT_DICT_TOTAL_SIZE		= "total_size";
inline const char* const BT_DICT_TRACKERS		= "tr";					// Tracker List hash
inline const char* const BT_DICT_TRANSACT_ID	= "t";
inline const char* const BT_DICT_TYPE			= "y";
inline const char* const BT_DICT_USER_AGENT		= "user-agent";
inline const char* const BT_DICT_UT_METADATA	= "ut_metadata";
inline const char* const BT_DICT_UT_PEX			= "ut_pex";
inline const char* const BT_DICT_VALUES			= "values";
inline const char* const BT_DICT_VENDOR			= "v";					// Client name and version (as a utf-8 string)
inline const char* const BT_DICT_YOURIP			= "yourip";				// External IP (IPv4 or IPv6)
inline const char* const BT_DICT_YOURIPPORT		= "ip";				    // External IP Port (IPv4 or IPv6) http://www.rasterbar.com/products/libtorrent/dht_sec.html
inline const char* const BT_DICT_IPV6			= "ipv6";
inline const char* const BT_DICT_IPV4			= "ipv4";
//
// Packet
//

class CBTPacket : public CPacket
{
protected:
	CBTPacket();
	virtual ~CBTPacket();

public:
	uint8_t				m_nType;
	uint8_t				m_nExtension;	// Extension type if packet type is a BT_PACKET_EXTENSION
	std::unique_ptr< CBENode > m_pNode;		// Extension decoded data

	virtual void		Reset();
	virtual	void		ToBuffer(CBuffer* pBuffer, bool bTCP = true);
	static	CBTPacket*	ReadBuffer(CBuffer* pBuffer);
	virtual void		SmartDump(const SOCKADDR_IN* pAddress, BOOL bUDP, BOOL bOutgoing, DWORD_PTR nNeighbourUnique = 0);
	virtual void		SmartDump(const SOCKADDR_IN6* pAddress, BOOL bUDP, BOOL bOutgoing, DWORD_PTR nNeighbourUnique = 0);
	virtual std::wstring		GetType() const;
	virtual std::wstring		ToHex()   const;
	virtual std::wstring		ToASCII() const;

	inline static bool IsEncoded(uint8_t nType)
	{
		return
			nType == BT_PACKET_EXTENSION ||
			nType == BT_PACKET_HANDSHAKE ||
			nType == BT_PACKET_SOURCE_REQUEST ||
			nType == BT_PACKET_SOURCE_RESPONSE;
	}

	bool HasEncodedData() const;

// Packet Pool
protected:
	class CBTPacketPool : public CPacketPool
	{
	public:
		virtual ~CBTPacketPool() { Clear(); }
	protected:
		virtual void NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch);
		virtual void FreePoolImpl(CPacket* pPool);
	};

	static CBTPacketPool POOL;

// Allocation
public:
	static CBTPacket* New(uint8_t nType = BT_PACKET_EXTENSION, uint8_t nExtension = BT_EXTENSION_NOP, const uint8_t* pBuffer = NULL, uint32_t nLength = 0);

	inline virtual void Delete()
	{
		POOL.Delete(  this  );
	}

	// Packet handler
	virtual BOOL OnPacket(const SOCKADDR_IN* pHost);
	virtual BOOL OnPacket(const SOCKADDR_IN6* pHost);

//	BOOL OnPing(const SOCKADDR_IN* pHost);
//	BOOL OnError(const SOCKADDR_IN* pHost);

	friend class CBTPacket::CBTPacketPool;

private:
	CBTPacket(const CBTPacket&);
	CBTPacket& operator=(const CBTPacket&);
};

inline void CBTPacket::CBTPacketPool::NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch)
{
	nPitch	= sizeof(CBTPacket);
	pPool	= new CBTPacket[ nSize ];
}

inline void CBTPacket::CBTPacketPool::FreePoolImpl(CPacket* pPacket)
{
	delete [] (CBTPacket*)pPacket;
}

#pragma pack(push,1)

typedef struct
{
	uint32_t	nLength;
	uint8_t	nType;
	uint32_t	nPiece;
	uint32_t	nOffset;
} BT_PIECE_HEADER;

#pragma pack(pop)

//
// BitTorrent DHT
//

class CDHT
{
public:
	CDHT();

	// Initialize DHT library and load initial hosts
	void Connect();

	// Save hosts from DHT library to host cache and shutdown
	void Disconnect();

	// Search for hash (and announce it if needed)
	void Search(const Hashes::BtHash& oBTH, bool bSeed = false, bool bAnnounce = true );

	// Ping this host
	bool Ping(const IN_ADDR* pAddress, uint16_t nPort);
	bool Ping(const IN6_ADDR* pAddress, uint16_t nPort);

	// Run this periodically
	void OnRun();

	// Packet processor
	void OnPacket(const SOCKADDR_IN* pHost, CBTPacket* pPacket);
	void OnPacket(const SOCKADDR_IN6* pHost, CBTPacket* pPacket);

protected:
	bool	m_bConnected;

	static void OnEvent(void* closure, int32_t evt, const uint8_t* info_hash, const void* data, size_t data_len);
};

extern CDHT DHT;
