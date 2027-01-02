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
	std::wstring		m_sAddress;			// Host full address (unresolved)
	in_addr		m_pAddress;			// Host IP address
	in6_addr	m_pAddressIPv6;		// Host IPv6 address
	uint16_t		m_nPort;			// Host TCP port number
	uint16_t		m_nUDPPort;			// Host UDP port number
	CVendorPtr	m_pVendor;			// Vendor handler from VendorCache
	bool		m_bPriority;		// Host cannot be removed on failure
	uint32_t		m_nUserCount;		// G2 leaf count / ED2K user count
	uint32_t		m_nUserLimit;		// G2 leaf limit / ED2K user limit
	uint32_t		m_nFileLimit;		// ED2K-server file limit
	std::wstring		m_sName;			// Host name
	std::wstring		m_sDescription;		// Host description
	uint32_t		m_nTCPFlags;		// ED2K TCP flags (ED2K_SERVER_TCP_*)
	uint32_t		m_nUDPFlags;		// ED2K UDP flags (ED2K_SERVER_UDP_*)
	bool		m_bCheckedLocally;	// Host was successfully accessed via TCP or UDP
	std::wstring		m_sCountry;			// Country code
	std::wstring		m_sUser;			// User name on this server
	std::wstring		m_sPass;			// User password on this server

	// Attributes: Contact Times
	uint64_t		m_tAdded;			// Time when host was constructed (in ticks)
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
	in6_addr	m_nKeyHostIPv6;		// G2 query key host ipv6

	// Attributes: DHT
	bool			m_bDHT;			// Host is DHT capable (UNUSED)
	Hashes::BtGuid	m_oBtGUID;		// Host GUID (160 bit)
	// Phase 3: vector<BYTE> 替代原 MFC 动态字节数组

	// Attributes: Kademlia
	Hashes::Guid	m_oGUID;		// Host GUID (128 bit)
	uint8_t			m_nKADVersion;	// Kademlia version

	bool		ConnectTo(bool bAutomatic = false);
	std::wstring		ToString(bool bLong = true) const;	// "10.0.0.1:6346 2002-04-30T08:30Z"
	bool		IsExpired(uint32_t tNow) const;		// Is this host expired?
	bool		IsThrottled(uint32_t tNow) const;		// Is host temporary throttled down?
	bool		CanConnect(uint32_t tNow) const;		// Can we connect to this host now?
	bool		CanQuote(uint32_t tNow) const;			// Is this a recently seen host?
	bool		CanQuery(uint32_t tNow) const;			// Can we UDP query this host? (G2/ed2k)
	void		SetKey(uint32_t nKey, const in_addr* pHost = nullptr);
	void		SetKeyIPv6(uint32_t nKey, const in6_addr* pHost = nullptr);

	uint32_t		Seen() const;						// Get host last seen time
	std::wstring		Address() const;					// Get host address as string
	
	inline bool IsIPv6Host() const throw()
	{
		if ( m_pAddress.s_addr == 0 )
		{
			int32_t i = 0;

			for (; i < 16 && m_pAddressIPv6.s6_addr[i] == 0 ; i++ );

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

			for (; i < 16 && m_nKeyHostIPv6.s6_addr[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

protected:
	uint32_t			m_tSeen;		// Host last seen time

	// Return: true - if tSeen changed, false - otherwise.
	bool		Update(uint16_t nPort, uint32_t tSeen = 0, const wchar_t* pszVendor = nullptr, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	bool		FromXML(const tinyxml2::XMLElement* pNode);

	friend class CHostCacheList;

private:
	CHostCacheHost(const CHostCacheHost&);
};

typedef CHostCacheHost* CHostCacheHostPtr;

// 显式比较器：不特化 std::less<T>。libc++ 的 map/set 会把 std::less<Key>
// 归一化为透明比较器（std::less<void>）做合成比较，从而绕开 std::less<in_addr>
// 特化，导致无 operator< 的 POD 键无法编译。MSVC 与 libc++ 都尊重具名比较器。
struct CHostCacheAddrCompare
{
	inline bool operator()(const in_addr& _Left, const in_addr& _Right) const throw()
	{
		return ( ntohl( _Left.s_addr ) < ntohl( _Right.s_addr ) );
	}
};

struct CHostCacheAddr6Compare
{
	// 保持既有 MSVC 构建下的排序方向（逆序 memcmp）
	inline bool operator()(const in6_addr& _Left, const in6_addr& _Right) const throw()
	{
		return ( memcmp( &_Left, &_Right, sizeof( in6_addr ) ) > 0 );
	}
};

typedef std::multimap< in_addr, CHostCacheHostPtr, CHostCacheAddrCompare > CHostCacheMap;
typedef std::pair< in_addr, CHostCacheHostPtr > CHostCacheMapPair;
typedef std::multimap< in6_addr, CHostCacheHostPtr, CHostCacheAddr6Compare > CHostCacheMapIPv6;
typedef std::pair< in6_addr, CHostCacheHostPtr > CHostCacheMapPairIPv6;
typedef CHostCacheMap::iterator CHostCacheMapItr;
typedef CHostCacheMapIPv6::iterator CHostCacheMapItrIPv6;

struct CHostCacheHostLess
{
	inline bool operator()(const CHostCacheHostPtr& _Left, const CHostCacheHostPtr& _Right) const throw()
	{
		return ( _Left->Seen() > _Right->Seen() );
	}
};

typedef std::multiset< CHostCacheHostPtr, CHostCacheHostLess > CHostCacheIndex;
typedef std::pair < CHostCacheIndex::iterator, CHostCacheIndex::iterator > CHostCacheTimeItPair;
typedef CHostCacheIndex::const_iterator CHostCacheIterator;
typedef CHostCacheIndex::const_reverse_iterator CHostCacheRIterator;

struct good_host
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const bool& _bLocally) const throw()
	{
		return ( _Pair.second->m_nFailures == 0 &&
			( _Pair.second->m_bCheckedLocally || _bLocally ) );
	}
};

struct is_host
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const CHostCacheHostPtr& _bLocally) const throw()
	{
		return ( _Pair.second == _bLocally );
	}
};

struct is_host_ipv6
{
	inline bool operator()(const CHostCacheMapPairIPv6& _Pair, const CHostCacheHostPtr& _bLocally) const throw()
	{
		return ( _Pair.second == _bLocally );
	}
};

struct is_address
{
	inline bool operator()(const CHostCacheMapPair& _Pair, const wchar_t* _bLocally) const throw()
	{
		return ( RazaStrICmp( _Pair.second->m_sAddress.c_str(), _bLocally ) == 0 );
	}
};

struct is_address_ipv6
{
	inline bool operator()(const CHostCacheMapPairIPv6& _Pair, const wchar_t* _bLocally) const throw()
	{
		return ( RazaStrICmp( _Pair.second->m_sAddress.c_str(), _bLocally ) == 0 );
	}
};

class CHostCacheList
{
public:
	CHostCacheList(PROTOCOLID nProtocol);
	virtual ~CHostCacheList();

	PROTOCOLID			m_nProtocol;
	uint32_t				m_nCookie;
	mutable std::recursive_timed_mutex		m_pSection;

	CHostCacheHostPtr	Add(const in_addr* pAddress, uint16_t nPort, const in_addr* pFromAddress = nullptr, uint32_t tSeen = 0, const wchar_t* pszVendor = nullptr, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0, const wchar_t* szAddress = nullptr);
	CHostCacheHostPtr	AddIPv6(const in6_addr* pAddress, uint16_t nPort, const in6_addr* pFromAddress = nullptr, uint32_t tSeen = 0, const wchar_t* pszVendor = nullptr, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0, const wchar_t* szAddress = nullptr);
	// Add host in form of "{IP|FQDN}[:Port][ SeenTime]"
	CHostCacheHostPtr 	Add(const wchar_t* pszHost, uint16_t nPort = 0, const in_addr* pFromAddress = nullptr, uint32_t tSeen = 0, const wchar_t* pszVendor = nullptr, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	void				Update(CHostCacheHostPtr pHost, uint16_t nPort = 0, uint32_t tSeen = 0, const wchar_t* pszVendor = nullptr, uint32_t nUptime = 0, uint32_t nCurrentLeaves = 0, uint32_t nLeafLimit = 0);
	CHostCacheIterator	Remove(CHostCacheHostPtr pHost);
	void				Remove(const in_addr* pAddress);
	void				Remove(const in6_addr* pAddress);
	void				SanityCheck();
	void				OnResolve(const wchar_t* szAddress, const in_addr* pAddress, uint16_t nPort);
	void				OnFailure(const in_addr* pAddress, uint16_t nPort, bool bRemove = true);
	void				OnFailure(const in6_addr* pAddress, uint16_t nPort, bool bRemove = true);
	void				OnFailure(const wchar_t* szAddress, bool bRemove = true);
	CHostCacheHostPtr 	OnSuccess(const in_addr* pAddress, uint16_t nPort, bool bUpdate = true);
	CHostCacheHostPtr 	OnSuccess(const in6_addr* pAddress, uint16_t nPort, bool bUpdate = true);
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

	inline CHostCacheHostPtr Find(const in_addr* pAddress) const throw()
	{
		if ( pAddress->s_addr == INADDR_ANY ||
			 pAddress->s_addr == INADDR_NONE )
			return nullptr;
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		CHostCacheMap::const_iterator i = m_Hosts.find( *pAddress );
		return ( i != m_Hosts.end() ) ? (*i).second : nullptr;
	}

	inline CHostCacheHostPtr Find(const in6_addr* pAddress) const throw()
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		CHostCacheMapIPv6::const_iterator i = m_HostsIPv6.find( *pAddress );
		return ( i != m_HostsIPv6.end() ) ? (*i).second : nullptr;
	}

	inline CHostCacheHostPtr Find(const wchar_t* szAddress) const throw()
	{
		if ( ! szAddress || ! *szAddress )
			return nullptr;
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		CHostCacheMap::const_iterator i = m_Hosts.begin();
		for ( ; i != m_Hosts.end(); ++i )
			if ( is_address()( *i, szAddress ) ) break;

		if ( i == m_Hosts.end() )
		{
			CHostCacheMapIPv6::const_iterator i6 = m_HostsIPv6.begin();
			for ( ; i6 != m_HostsIPv6.end(); ++i6 )
				if ( is_address_ipv6()( *i6, szAddress ) ) break;

			return ( i6 != m_HostsIPv6.end() ) ? (*i6).second : nullptr;
		}

		return ( i != m_Hosts.end() ) ? (*i).second : nullptr;
	}

	inline bool Check(const CHostCacheHostPtr pHost) const throw()
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		return std::find( m_HostsTime.begin(), m_HostsTime.end(), pHost ) !=
			m_HostsTime.end();
	}

	inline uint32_t CountHosts(const bool bCountUncheckedLocally = false) const throw()
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
		uint32_t nCount = 0;
		for ( CHostCacheMap::const_iterator i = m_Hosts.begin(); i != m_Hosts.end(); ++i )
			if ( good_host()( *i, bCountUncheckedLocally ) ) ++nCount;
		return nCount;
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

	bool				Load();
	bool				Save();
	void				Clear();

	// Import DC++, ED2K or Kademlia file. Returns imported host count.
	int32_t					Import(const wchar_t* pszFile, bool bFreshOnly = false);
	// Import DC++ hub list .xml.bz2-file. Returns imported host count.
	int32_t					ImportHubList(uv_file hFile);
	// Import eDonkey2000 servers .met-file. Returns imported host count.
	int32_t					ImportMET(uv_file hFile);
	// Import Kademlia nodes .dat-file. Returns imported host count.
	int32_t					ImportNodes(uv_file hFile);

	bool				CheckMinimumServers(PROTOCOLID nProtocol);
	CHostCacheHostPtr	Find(const in_addr* pAddress) const;
	CHostCacheHostPtr	Find(const in6_addr* pAddress) const;
	CHostCacheHostPtr	Find(const wchar_t* szAddress) const;
	bool				Check(const CHostCacheHostPtr pHost) const;
	void				Remove(CHostCacheHostPtr pHost);
	void				SanityCheck();
	void				OnResolve(PROTOCOLID nProtocol, const wchar_t* szAddress, const in_addr* pAddress = nullptr, uint16_t nPort = 0);
	void				OnFailure(const in_addr* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bRemove = true);
	void				OnFailure(const in6_addr* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bRemove = true);
	void				OnSuccess(const in_addr* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bUpdate = true);
	void				OnSuccess(const in6_addr* pAddress, uint16_t nPort, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bUpdate = true);
	void				PruneOldHosts();

	bool EnoughServers(PROTOCOLID nProtocol, uint32_t* nCount = nullptr) const;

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
			return nullptr;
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
			return nullptr;
		}
	}

protected:
	std::list< CHostCacheList* >	m_pList;
	mutable std::recursive_mutex	m_pSection;
	uint32_t						m_tLastPruneTime;

	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);
	int32_t					LoadDefaultServers(PROTOCOLID nProtocol);
	void					ProcessServerLine(std::wstring strLine, PROTOCOLID nProtocol, int32_t& nServers);
};

extern CHostCache HostCache;