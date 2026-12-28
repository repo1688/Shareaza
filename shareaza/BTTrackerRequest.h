#pragma once

#include "Packet.h"
#include "ThreadImpl.h"

class CBENode;
class CBTTrackerPacket;
class CBTTrackerRequest;
class CDownload;
class CHttpRequest;


#pragma warning(push)
#pragma warning(disable:4200)
#pragma pack(push,1)

// BitTorrent UDP tracker connecting packet

#define bt_connection_magic	0x41727101980

typedef struct
{
	QWORD		connection_id;	// Must be initialized to 0x41727101980 in network byte order. This will identify the protocol.
	uint32_t		action;			// Action. in this case, 0 for connecting. See actions.
	uint32_t		transaction_id;	// Randomized by client.
} bt_udp_connecting_request_t;

typedef struct
{
	uint32_t		action;			// Describes the type of packet, in this case it should be 0, for connect. If 3 (for error) see errors.
	uint32_t		transaction_id;	// Must match the transaction_id sent from the client.
	QWORD		connection_id;	// A connection id, this is used when further information is exchanged with the tracker, to identify you. This connection id can be reused for multiple requests, but if it's cached for too long, it will not be valid anymore.
} bt_udp_connecting_response_t;

typedef struct
{
	uint32_t		action;			// The action, in this case 3, for error. See actions.
	uint32_t		transaction_id;	// Must match the transaction_id sent from the client.
	uint8_t		error_string[];	// The rest of the packet is a string describing the error.
} bt_udp_error_response_t;

// BitTorrent UDP tracker announcing packet

typedef struct
{
	QWORD		connection_id;	// The connection id acquired from establishing the connection.
	uint32_t		action;			// Action. in this case, 1 for announce. See actions.
	uint32_t		transaction_id;	// Randomized by client.
	uint8_t		info_hash[20];	// The info-hash of the torrent you want announce yourself in.
	uint8_t		peer_id[20];	// Your peer id.
	QWORD		downloaded;		// The number of byte you've downloaded in this session.
	QWORD		left;			// The number of bytes you have left to download until you're finished.
	QWORD		uploaded;		// The number of bytes you have uploaded in this session.
	uint32_t		event;			// The event, one of: update = 0; completed = 1; started = 2; stopped = 3.
	uint32_t		ip;				// Your ip address. Set to 0 if you want the tracker to use the sender of this UDP packet.
	uint32_t		key;			// A unique key that is randomized by the client.
	uint32_t		num_want;		// The maximum number of peers you want in the reply. Use -1 for default.
	uint16_t		port;			// The port you're listening on.
	uint16_t		extensions;		// See extensions
} bt_udp_announcing_request_t;

typedef struct
{
	uint32_t		ip;				// The ip of a peer in the swarm.
	uint16_t		port;			// The peer's listen port.
} bt_peer_t;

typedef struct
{
	uint32_t		action;			// The action this is a reply to. Should in this case be 1 for announce. If 3 (for error) see errors. See actions.
	uint32_t		transaction_id;	// Must match the transaction_id sent in the announce request.
	uint32_t		interval;		// The number of seconds you should wait until re-announcing yourself.
	uint32_t		leechers;		// The number of peers in the swarm that has not finished downloading.
	uint32_t		seeders;		// The number of peers in the swarm that has finished downloading and are seeding.
	bt_peer_t	peers[];		// The rest of the packet is a list of peers.
} bt_udp_announcing_response_t;

// BitTorrent UDP tracker scraping packet

typedef struct
{
	uint8_t		info_hash[20];	// The info hash that is to be scraped.
} bt_hash_t;

typedef struct
{
	QWORD		connection_id;	// The connection id retrieved from the establishing of the connection.
	uint32_t		action;			// The action, in this case, 2 for scrape. See actions.
	uint32_t		transaction_id;	// Randomized by client.
	bt_hash_t	info_hashes[];	// The rest of the packet is a list of info-hashes to scrape (limited by the MTU).
} bt_udp_scraping_request_t;

typedef struct
{
	uint32_t		seeders;		// The current number of connected seeds.
	uint32_t		downloaded;		// The number of times this torrent has been downloaded.
	uint32_t		leechers;		// The current number of connected leechers.
} bt_scrape_t;

typedef struct
{
	uint32_t		action;			// The action, should in this case be 2 for scrape. If 3 (for error) see errors.
	uint32_t		transaction_id;	// Must match the sent transaction id.
	bt_scrape_t	scrapes[];		// The rest of the packet contains the following structures once for each info-hash you asked in the scrape request.
} bt_udp_scraping_response_t;

// BitTorrent UDP tracker actions
enum { BTA_TRACKER_CONNECT, BTA_TRACKER_ANNOUNCE, BTA_TRACKER_SCRAPE, BTA_TRACKER_ERROR };

// BitTorrent UDP tracker events
typedef enum { BTE_TRACKER_UPDATE, BTE_TRACKER_COMPLETED, BTE_TRACKER_STARTED, BTE_TRACKER_STOPPED, BTE_TRACKER_SCRAPE } BTTrackerEvent;


#pragma pack(pop)		// 1
#pragma warning(pop)	// C4200

//
// BitTorrent tracker source and source list
//

class CBTTrackerSource
{
public:
	CBTTrackerSource()
		: m_pPeerID	()
		, m_pAddress()
		, m_pAddressIPv6 ()
	{
	}

	CBTTrackerSource(const Hashes::BtGuid& pPeerID, const SOCKADDR_IN& pAddress)
		: m_pPeerID	( pPeerID )
		, m_pAddress( pAddress )
		, m_pAddressIPv6()
	{
	}

	CBTTrackerSource(const Hashes::BtGuid& pPeerID, const SOCKADDR_IN6& pAddress)
		: m_pPeerID	( pPeerID )
		, m_pAddress()
		, m_pAddressIPv6( pAddress )
	{
	}

	CBTTrackerSource(const CBTTrackerSource& source)
		: m_pPeerID	( source.m_pPeerID )
		, m_pAddress( source.m_pAddress )
		, m_pAddressIPv6 ( source.m_pAddressIPv6 )
	{
	}

	CBTTrackerSource& operator=(const CBTTrackerSource& source)
	{
		m_pPeerID = source.m_pPeerID;
		m_pAddress = source.m_pAddress;
		m_pAddressIPv6 = source.m_pAddressIPv6;
		return *this;
	}

	inline bool IsIPV6Source() const
	{
		if ( m_pAddress.sin_addr.s_addr == 0 )
		{
			if ( IN6_IS_ADDR_UNSPECIFIED( &m_pAddressIPv6.sin6_addr ) )
				return false;

			return true;
		}
		return false;
	}

	Hashes::BtGuid	m_pPeerID;
	SOCKADDR_IN		m_pAddress;
	SOCKADDR_IN6	m_pAddressIPv6;
};

typedef CListCompat< CBTTrackerSource > CBTTrackerSourceList;

//
// BitTorrent tracker packet
//

class CBTTrackerPacket : public CPacket
{
protected:
	CBTTrackerPacket();
	virtual ~CBTTrackerPacket();

public:
	uint32_t	m_nAction;
	uint32_t	m_nTransactionID;
	QWORD	m_nConnectionID;

	virtual void		Reset();
	virtual	void		ToBuffer(CBuffer* pBuffer, bool bTCP = true);
	static	CBTTrackerPacket*	ReadBuffer(CBuffer* pBuffer);
	virtual std::wstring		GetType() const;
	virtual std::wstring		ToHex()   const;
	virtual std::wstring		ToASCII() const;

// Packet Pool
protected:
	class CBTTrackerPacketPool : public CPacketPool
	{
	public:
		virtual ~CBTTrackerPacketPool() { Clear(); }
	protected:
		virtual void NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch);
		virtual void FreePoolImpl(CPacket* pPool);
	};

	static CBTTrackerPacketPool POOL;

// Allocation
public:
	static CBTTrackerPacket* New(uint32_t nAction, uint32_t nTransactionID, QWORD nConnectionID, const uint8_t* pBuffer = NULL, uint32_t nLength = 0);
	static CBTTrackerPacket* New(const uint8_t* pBuffer, uint32_t nLength);

	inline virtual void Delete()
	{
		POOL.Delete(  this  );
	}

	// Packet handler
	virtual BOOL OnPacket(const SOCKADDR_IN* pHost);

	friend class CBTTrackerPacket::CBTTrackerPacketPool;

private:
	CBTTrackerPacket(const CBTTrackerPacket&);
	CBTTrackerPacket& operator=(const CBTTrackerPacket&);
};

inline void CBTTrackerPacket::CBTTrackerPacketPool::NewPoolImpl(int32_t nSize, CPacket*& pPool, int32_t& nPitch)
{
	nPitch	= sizeof( CBTTrackerPacket );
	pPool	= new CBTTrackerPacket[ nSize ];
}

inline void CBTTrackerPacket::CBTTrackerPacketPool::FreePoolImpl(CPacket* pPacket)
{
	delete [] (CBTTrackerPacket*)pPacket;
}


//
// BitTorrent tracker request event notification interface
//

class CTrackerEvent
{
public:
	virtual void OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip, CBTTrackerRequest* pEvent) = 0;
};

//
// BitTorrent tracker request
//

class CBTTrackerRequest : public CThreadImpl
{
public:
	ULONG	AddRef();
	ULONG	Release();
	
	inline BTTrackerEvent GetEvent() const { return m_nEvent; }		// Tracker event (update, announce, etc.)
	inline uint32_t GetComplete() const { return m_nComplete; }		// Seeders
	inline uint32_t GetDownloaded() const { return m_nDownloaded; }	// Downloaded
	inline uint32_t GetIncomplete() const { return m_nIncomplete; }	// Leeches

	// Tracker request interval (in seconds)
	inline uint32_t GetInterval() const { return std::min( std::max( m_nInterval, uint32_t( 60 * 2 ) ), uint32_t( 60 * 60 ) ); }

	// Retrieve peers
	inline POSITION GetSources() const
	{
		if ( m_pSources.empty() ) return NULL;
		auto pIt = new CListCompat<CBTTrackerSource>::const_iterator( m_pSources.begin() );
		return (POSITION)pIt;
	}
	inline const CBTTrackerSource& GetNextSource(POSITION& rPosition) const
	{
		auto pIt = (CListCompat<CBTTrackerSource>::const_iterator*)rPosition;
		const CBTTrackerSource& val = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pSources.end() )
		{
			delete pIt;
			rPosition = NULL;
		}
		return val;
	}

    static std::wstring Escape(const Hashes::BtHash& oBTH);
    static std::wstring Escape(const Hashes::BtGuid& oGUID);

	void Cancel();

	BOOL OnConnect(CBTTrackerPacket* pPacket);
	BOOL OnAnnounce(CBTTrackerPacket* pPacket);
	BOOL OnScrape(CBTTrackerPacket* pPacket);
	BOOL OnError(CBTTrackerPacket* pPacket);

protected:
	std::atomic<LONG>			m_dwRef;			// Reference counter
	bool						m_bHTTP;			// HTTP - TRUE, UDP - FALSE.
	std::wstring						m_sURL;				// Tracker full URL
	SOCKADDR_IN					m_pHost;			// Resolved tracker address (UDP)
	Hashes::BtHash				m_oBTH;				// BitTorrent Info Hash (Base32)
	Hashes::BtGuid				m_pPeerID;			// Shareaza Peer ID
	QWORD						m_nTorrentUploaded;
	QWORD						m_nTorrentDownloaded;
	QWORD						m_nTorrentLeft;
	CDownload*					m_pDownload;		// Handle of owner download
	std::wstring						m_sName;			// Name of download
	std::wstring						m_sAddress;			// Tracker original URL
	std::unique_ptr< CHttpRequest >	m_pRequest;			// HTTP request object
	BTTrackerEvent				m_nEvent;			// Tracker event (update, announce, etc.)
	uint32_t						m_nNumWant;			// Number of peers wanted
	QWORD						m_nConnectionID;	// UDP tracker connection ID
	uint32_t						m_nTransactionID;	// UDP tracker transaction ID
	CTrackerEvent*				m_pOnTrackerEvent;	// Callback
	uint32_t						m_nComplete;		// Seeders
	uint32_t						m_nDownloaded;		// Downloaded
	uint32_t						m_nIncomplete;		// Leeches
	uint32_t						m_nInterval;		// Tracker request interval (in seconds)
	CBTTrackerSourceList		m_pSources;			// Peers

	CBTTrackerRequest(CDownload* pDownload, BTTrackerEvent nEvent, uint32_t nNumWant, CTrackerEvent* pOnTrackerEvent);
	virtual ~CBTTrackerRequest();

	void ProcessHTTP();
	void ProcessUDP();
	void Process(const CBENode* pRoot);
	void OnRun();
	void OnTrackerEvent(bool bSuccess, const wchar_t* pszReason, const wchar_t* pszTip = NULL);

	friend class CBTTrackerRequests;

private:
	CBTTrackerRequest(const CBTTrackerRequest&);
	CBTTrackerRequest& operator=(const CBTTrackerRequest&);
};

struct CBTTrackerRequestDeleter
{
	void operator()( CBTTrackerRequest* pRequest ) const throw()
	{
		if ( pRequest )
			pRequest->Release();
	}
};
typedef std::unique_ptr< CBTTrackerRequest, CBTTrackerRequestDeleter > CBTTrackerRequestPtr;

//
// BitTorrent Tracker request manager
//

class CBTTrackerRequests
{
public:
	CBTTrackerRequests();
	~CBTTrackerRequests();

	// Create tracker request. Return: transaction ID (0 if error).
	uint32_t Request(CDownload* pDownload, BTTrackerEvent nEvent, uint32_t nNumWant = 0, CTrackerEvent* pOnTrackerEvent = NULL);

	CBTTrackerRequest* Lookup(uint32_t nTransactionID) const;

	BOOL Check(uint32_t nTransactionID) const;

	// Cancel tracker request
	void Cancel(uint32_t nTransactionID);

	// Cancel all requests
	void Clear();

protected:
	// Phase 3: CMap<DWORD,DWORD,CBTTrackerRequest*,CBTTrackerRequest*> → std::unordered_map
	typedef std::unordered_map< uint32_t, CBTTrackerRequest* > CBTTrackerRequestMap;

	mutable CRazaCriticalSection	m_pSection;
	CBTTrackerRequestMap		m_pTrackerRequests;	// Tracker ID to tracker pointer map

	void Remove(uint32_t nTransactionID);
	CBTTrackerRequest* GetFirst() const;

	friend class CBTTrackerRequest;
};

extern CBTTrackerRequests TrackerRequests;
