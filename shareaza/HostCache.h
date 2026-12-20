#pragma once

class CNeighbour;
class CG1Packet;
class CHostCacheHost;
class CHostCacheList;
class CHostCache;

namespace tinyxml2 { class XMLElement; }

#include "VendorCache.h"

// History:
// 14 - Added m_sCountry
// 15 - Added m_bDHT and m_oBtGUID (ryo-oh-ki)
// 16 - Added m_nUDPPort, m_oGUID and m_nKADVersion (ryo-oh-ki)
// 17 - Added m_tConnect (ryo-oh-ki)
// 18 - Added m_sUser and m_sPass (ryo-oh-ki)
// 19 - Added m_sAddress (ryo-oh-ki)
// 20 - Added m_pAddressIPv6 (ivan386)
// 21 - Added m_nKeyHostIPv6 (ivan386)



class CHostCacheHost
{
public:
	CHostCacheHost(PROTOCOLID nProtocol);

	// Attributes: Host Information
	PROTOCOLID	m_nProtocol;		// Host protocol (PROTOCOL_*)
	CString		m_sAddress;			// Host full address (unresolved)
	IN_ADDR		m_pAddress;			// Host IP address
	IN6_ADDR	m_pAddressIPv6;		// Host IPv6 address
	uint16_t		m_nPort;			// Host TCP port number
	uint16_t		m_nUDPPort;			// Host UDP port number
	CVendorPtr	m_pVendor;			// Vendor handler from VendorCache
	BOOL		m_bPriority;		// Host cannot be removed on failure
	uint32_t		m_nUserCount;		// G2 leaf count / ED2K user count
	uint32_t		m_nUserLimit;		// G2 leaf limit / ED2K user limit
	uint32_t		m_nFileLimit;		// ED2K-server file limit
	CString		m_sName;			// Host name
	CString		m_sDescription;		// Host description
	uint32_t		m_nTCPFlags;		// ED2K TCP flags (ED2K_SERVER_TCP_*)
	uint32_t		m_nUDPFlags;		// ED2K UDP flags (ED2K_SERVER_UDP_*)
	BOOL		m_bCheckedLocally;	// Host was successfully accessed via TCP or UDP
	CString		m_sCountry;			// Country code
	CString		m_sUser;			// User name on this server
	CString		m_sPass;			// User password on this server

	// Attributes: Contact Times
	uint32_t		m_tAdded;			// Time when host was constructed (in ticks)
	uint32_t		m_tRetryAfter;		// G2 retry time according G2_PACKET_RETRY_AFTER packet (in seconds)
	uint32_t		m_tConnect;			// TCP last connect time (in seconds)
	uint32_t		m_tQuery;			// G2 / ED2K / BitTorrent query time (in seconds)
	uint32_t		m_tAck;				// Time when we sent something requires acknowledgment (0 - not required)
	uint32_t		m_tStats;			// ED2K stats UDP request
	uint32_t		m_tFailure;			// Last failure time
	uint32_t		m_nFailures;		// Failures counter
	uint32_t		m_nDailyUptime;		// Daily uptime

	// Attributes: Query Keys
	uint32_t		m_tKeyTime;			// G2 time when query key was received
	uint32_t		m_nKeyValue;		// G2 query key
	uint32_t		m_nKeyHost;			// G2 query key host
	IN6_ADDR	m_nKeyHostIPv6;		// G2 query key host ipv6

	// Attributes: DHT
	BOOL			m_bDHT;			// Host is DHT capable (UNUSED)
	Hashes::BtGuid	m_oBtGUID;		// Host GUID (160 bit)
	// Phase 3: vector<BYTE> 替代原 MFC 动态字节数组
	std::vector< uint8_t >	m_Token;		// Host access token

	// Attributes: Kademlia
	Hashes::Guid	m_oGUID;		// Host GUID (128 bit)
	uint8_t			m_nKADVersion;	// Kademlia version

	bool		ConnectTo(BOOL bAutomatic = FALSE);
	CString		ToString(bool bLong = true) const;	// "10.0.0.1:6346 2002-04-30T08:30Z"
	bool		IsExpired(uint32_t tNow) const;		// Is this host expired?
	bool		IsThrottled(uint32_t tNow) const;		// Is host temporary throttled down?
	bool		CanConnect(uint32_t tNow) const;		// Can we connect to this host now?
	bool		CanQuote(uint32_t tNow) const;			// Is this a recently seen host?
	bool		CanQuery(uint32_t tNow) const;			// Can we UDP query this host? (G2/ed2k)
	void		SetKey(uint32_t nKey, const IN_ADDR* pHost = NULL);
	void		SetKeyIPv6(uint32_t nKey, const IN6_ADDR* pHost = NULL);

	uint32_t		Seen() const;						// Get host last seen time
	CString		Address() const;					// Get host address as string
	
	inline bool IsIPv6Host() const throw()
	{
		if ( m_pAddress.s_addr == 0 )
		{
			int32_t i = 0;

			for (; i < 8 && m_pAddressIPv6.u.Word[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

	inline bool IsIPv6KeyHost() const throw()
	{
		if ( m_nKeyHost == 0 )
		{
			int32_t i = 0;

			for (; i < 8 && m_nKeyHostIPv6.u.Word[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

protected:
	uint32_t			m_tSeen;		// Host last seen time

	// Return: true - if tSeen changed, false - otherwise.
	bool		Update(uint16_t nPort, uint32_t tSeen = 0, LPCTSTR pszVendor = NULL, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	bool		FromXML(const tinyxml2::XMLElement* pNode);

	friend class CHostCacheList;

private:
	CHostCacheHost(const CHostCacheHost&);
	CHostCacheHost& operator=(const CHostCacheHost&);
};

typedef CHostCacheHost* CHostCacheHostPtr;

template<>
struct std::less< IN_ADDR > : public std::binary_function< IN_ADDR, IN_ADDR, bool>
{
	inline bool operator()(const IN_ADDR& _Left, const IN_ADDR& _Right) const throw()
	{
		return ( ntohl( _Left.s_addr ) < ntohl( _Right.s_addr ) );
	}
};

template<>
struct std::less< IN6_ADDR > : public std::binary_function< IN6_ADDR, IN6_ADDR, bool>
{
	inline bool operator()(const IN6_ADDR& _Left, const IN6_ADDR& _Right) const throw()
	{
		return ( memcmp( &_Left, &_Right, sizeof( IN6_ADDR ) ) > 0 );
	}
};

typedef std::multimap< IN_ADDR, CHostCacheHostPtr > CHostCacheMap;
typedef std::pair< IN_ADDR, CHostCacheHostPtr > CHostCacheMapPair;
typedef std::multimap< IN6_ADDR, CHostCacheHostPtr > CHostCacheMapIPv6;
typedef std::pair< IN6_ADDR, CHostCacheHostPtr > CHostCacheMapPairIPv6;
typedef CHostCacheMap::iterator CHostCacheMapItr;
typedef CHostCacheMapIPv6::iterator CHostCacheMapItrIPv6;

template<>
struct std::less< CHostCacheHostPtr > : public std::binary_function< CHostCacheHostPtr, CHostCacheHostPtr, bool>
{
	inline bool operator()(const CHostCacheHostPtr& _Left, const CHostCacheHostPtr& _Right) const throw()
	{
		return ( _Left->Seen() > _Right->Seen() );
	}
};

typedef std::multiset< CHostCacheHostPtr > CHostCacheIndex;
typedef std::pair < CHostCacheIndex::iterator, CHostCacheIndex::iterator > CHostCacheTimeItPair;
typedef CHostCacheIndex::const_iterator CHostCacheIterator;
typedef CHostCacheIndex::const_reverse_iterator CHostCacheRIterator;

struct good_host : public std::binary_function< CHostCacheMapPair, BOOL, bool>
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const BOOL& _bLocally) const throw()
	{
		return ( _Pair.second->m_nFailures == 0 &&
			( _Pair.second->m_bCheckedLocally || _bLocally ) );
	}
};

struct is_host : public std::binary_function< CHostCacheMapPair, CHostCacheHostPtr, bool>
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const CHostCacheHostPtr& _bLocally) const throw()
	{
		return ( _Pair.second == _bLocally );
	}
};

struct is_host_ipv6 : public std::binary_function< CHostCacheMapPairIPv6, CHostCacheHostPtr, bool>
{
	inline bool operator()(const CHostCacheMapPairIPv6& _Pair, const CHostCacheHostPtr& _bLocally) const throw()
	{
		return ( _Pair.second == _bLocally );
	}
};

struct is_address : public std::binary_function< CHostCacheMapPair, LPCTSTR, bool>
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const LPCTSTR& _bLocally) const throw()
	{
		return ( _Pair.second->m_sAddress.CompareNoCase( _bLocally ) == 0 );
	}
};

struct is_address_ipv6 : public std::binary_function< CHostCacheMapPairIPv6, LPCTSTR, bool>
{
	inline bool operator()(const CHostCacheMapPairIPv6& _Pair, const LPCTSTR& _bLocally) const throw()
	{
		return ( _Pair.second->m_sAddress.CompareNoCase( _bLocally ) == 0 );
	}
};

class CHostCacheList
{
public:
	CHostCacheList(PROTOCOLID nProtocol);
	virtual ~CHostCacheList();

	PROTOCOLID			m_nProtocol;
	uint32_t				m_nCookie;
	mutable CRazaMutex		m_pSection;

	CHostCacheHostPtr	Add(const IN_ADDR* pAddress, uint16_t nPort, const IN_ADDR* pFromAddress = NULL, uint32_t tSeen = 0, LPCTSTR pszVendor = NULL, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0, LPCTSTR szAddress = NULL);
	CHostCacheHostPtr	AddIPv6(const IN6_ADDR* pAddress, uint16_t nPort, const IN6_ADDR* pFromAddress = NULL, uint32_t tSeen = 0, LPCTSTR pszVendor = NULL, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0, LPCTSTR szAddress = NULL);
	// Add host in form of "{IP|FQDN}[:Port][ SeenTime]"
	CHostCacheHostPtr 	Add(LPCTSTR pszHost, uint16_t nPort = 0, const IN_ADDR* pFromAddress = NULL, uint32_t tSeen = 0, LPCTSTR pszVendor = NULL, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	void				Update(CHostCacheHostPtr pHost, uint16_t nPort = 0, uint32_t tSeen = 0, LPCTSTR pszVendor = NULL, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	CHostCacheIterator	Remove(CHostCacheHostPtr pHost);
	void				Remove(const IN_ADDR* pAddress);
	void				Remove(const IN6_ADDR* pAddress);
	void				SanityCheck();
	void				OnResolve(LPCTSTR szAddress, const IN_ADDR* pAddress, uint16_t nPort);
	void				OnFailure(const IN_ADDR* pAddress, uint16_t nPort, bool bRemove = true);
	void				OnFailure(const IN6_ADDR* pAddress, uint16_t nPort, bool bRemove = true);
	void				OnFailure(LPCTSTR szAddress, bool bRemove = true);
	CHostCacheHostPtr 	OnSuccess(const IN_ADDR* pAddress, uint16_t nPort, bool bUpdate = true);
	CHostCacheHostPtr 	OnSuccess(const IN6_ADDR* pAddress, uint16_t nPort, bool bUpdate = true);
	void				PruneOldHosts(uint32_t tNow);
	void				Clear();
	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);

	inline CHostCacheIterator Begin() const throw()
	{
		return m_HostsTime.begin();
	}

	inline CHostCacheIterator End() const throw()
	{
		return m_HostsTime.end();
	}

	inline CHostCacheRIterator RBegin() const throw()
	{
		return m_HostsTime.rbegin();
	}

	inline CHostCacheRIterator REnd() const throw()
	{
		return m_HostsTime.rend();
	}

	inline bool IsEmpty() const throw()
	{
		return m_HostsTime.empty();
	}

	inline uint32_t GetCount() const throw()
	{
		return (uint32_t)m_HostsTime.size();
	}

	inline CHostCacheHostPtr Find(const IN_ADDR* pAddress) const throw()
	{
		if ( pAddress->s_addr == INADDR_ANY ||
			 pAddress->s_addr == INADDR_NONE )
			return NULL;
		CQuickLock oLock( m_pSection );
		CHostCacheMap::const_iterator i = m_Hosts.find( *pAddress );
		return ( i != m_Hosts.end() ) ? (*i).second : NULL;
	}

	inline CHostCacheHostPtr Find(const IN6_ADDR* pAddress) const throw()
	{
		CQuickLock oLock( m_pSection );
		CHostCacheMapIPv6::const_iterator i = m_HostsIPv6.find( *pAddress );
		return ( i != m_HostsIPv6.end() ) ? (*i).second : NULL;
	}

	inline CHostCacheHostPtr Find(LPCTSTR szAddress) const throw()
	{
		if ( ! szAddress || ! *szAddress )
			return NULL;
		CQuickLock oLock( m_pSection );
		CHostCacheMap::const_iterator i =
			std::find_if( m_Hosts.begin(), m_Hosts.end(),
			std::bind2nd( is_address(), szAddress ) );

		if ( i == m_Hosts.end() )
		{
			CHostCacheMapIPv6::const_iterator i =
			std::find_if( m_HostsIPv6.begin(), m_HostsIPv6.end(),
			std::bind2nd( is_address_ipv6(), szAddress ) );
			
			return ( i != m_HostsIPv6.end() ) ? (*i).second : NULL;
		}

		return ( i != m_Hosts.end() ) ? (*i).second : NULL;
	}

	inline bool Check(const CHostCacheHostPtr pHost) const throw()
	{
		CQuickLock oLock( m_pSection );
		return std::find( m_HostsTime.begin(), m_HostsTime.end(), pHost ) !=
			m_HostsTime.end();
	}

	inline uint32_t CountHosts(const BOOL bCountUncheckedLocally = FALSE) const throw()
	{
		CQuickLock oLock( m_pSection );
		return (uint32_t)(size_t) std::count_if( m_Hosts.begin(), m_Hosts.end(),
			std::bind2nd( good_host(), bCountUncheckedLocally ) );
	}

protected:
	CHostCacheMap				m_Hosts;		// Hosts map (sorted by IP)
	CHostCacheMapIPv6			m_HostsIPv6;	// Hosts map (sorted by IPv6)
	CHostCacheIndex				m_HostsTime;	// Host index (sorted from newer to older)

	void				PruneHosts();
};


class CHostCache
{
public:
	CHostCache();

	CHostCacheList	Gnutella1;
	CHostCacheList	Gnutella2;
	CHostCacheList	eDonkey;
	CHostCacheList	G1DNA;
	CHostCacheList	BitTorrent;
	CHostCacheList	Kademlia;
	CHostCacheList	DC;

	BOOL				Load();
	BOOL				Save();
	void				Clear();

	// Import DC++, ED2K or Kademlia file. Returns imported host count.
	int32_t					Import(LPCTSTR pszFile, BOOL bFreshOnly = FALSE);
	// Import DC++ hub list .xml.bz2-file. Returns imported host count.
	int32_t					ImportHubList(CFile* pFile);
	// Import eDonkey2000 servers .met-file. Returns imported host count.
	int32_t					ImportMET(CFile* pFile);
	// Import Kademlia nodes .dat-file. Returns imported host count.
	int32_t					ImportNodes(CFile* pFile);

	bool				CheckMinimumServers(PROTOCOLID nProtocol);
	CHostCacheHostPtr	Find(const IN_ADDR* pAddress) const;
	CHostCacheHostPtr	Find(const IN6_ADDR* pAddress) const;
	CHostCacheHostPtr	Find(LPCTSTR szAddress) const;
	BOOL				Check(const CHostCacheHostPtr pHost) const;
	void				Remove(CHostCacheHostPtr pHost);
	void				SanityCheck();
	void				OnResolve(PROTOCOLID nProtocol, LPCTSTR szAddress, const IN_ADDR* pAddress = NULL, uint16_t nPort = 0);
	void				OnFailure(const IN_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bRemove = true);
	void				OnFailure(const IN6_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bRemove = true);
	void				OnSuccess(const IN_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bUpdate = true);
	void				OnSuccess(const IN6_ADDR* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bUpdate = true);
	void				PruneOldHosts();

	bool EnoughServers(PROTOCOLID nProtocol, uint32_t* nCount = NULL) const;

	inline CHostCacheList* ForProtocol(PROTOCOLID nProtocol)
	{
		switch ( nProtocol )
		{
		case PROTOCOL_G1:
			return &Gnutella1;
		case PROTOCOL_G2:
			return &Gnutella2;
		case PROTOCOL_ED2K:
			return &eDonkey;
		case PROTOCOL_BT:
			return &BitTorrent;
		case PROTOCOL_KAD:
			return &Kademlia;
		case PROTOCOL_DC:
			return &DC;
		default:
			return NULL;
		}
	}

	inline const CHostCacheList* ForProtocol(PROTOCOLID nProtocol) const
	{
		switch ( nProtocol )
		{
		case PROTOCOL_G1:
			return &Gnutella1;
		case PROTOCOL_G2:
			return &Gnutella2;
		case PROTOCOL_ED2K:
			return &eDonkey;
		case PROTOCOL_BT:
			return &BitTorrent;
		case PROTOCOL_KAD:
			return &Kademlia;
		case PROTOCOL_DC:
			return &DC;
		default:
			return NULL;
		}
	}

protected:
	CListCompat< CHostCacheList* >	m_pList;
	mutable CRazaCriticalSection	m_pSection;
	uint32_t						m_tLastPruneTime;

	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);
	int32_t					LoadDefaultServers(PROTOCOLID nProtocol);
};

extern CHostCache HostCache;