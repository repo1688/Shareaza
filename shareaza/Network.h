#pragma once

#include "ThreadImpl.h"
#include "Settings.h"
#include <uv.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

class CBuffer;
class CConnection;
class CG2Packet;
class CLocalSearch;
class CNeighbour;
class CPacket;
class CQueryHit;
class CQueryKeys;
class CQuerySearch;
class CRouteCache;
class CUPnP;


enum // It is used from CNetwork::IsFirewalled
{
	CHECK_BOTH, CHECK_TCP, CHECK_UDP, CHECK_IP, CHECK_TCP6, CHECK_UDP6, CHECK_IP6
};

enum // AsyncResolver command
{
	RESOLVE_ONLY,				// Resolve and update host cache
	RESOLVE_CONNECT_ULTRAPEER,	// Resolve, update host cache and connect as ultrapeer
	RESOLVE_CONNECT,			// Resolve, update host cache and connect
	RESOLVE_DISCOVERY			// Resolve and update discovery services
};

class CNetwork : public CThreadImpl
{
public:
	CNetwork();
	~CNetwork();

// Attributes
public:
	CRouteCache*	NodeRoute;
	CRouteCache*	QueryRoute;
	CQueryKeys*		QueryKeys;
	CUPnP*			UPnPFinder;			// UPnP

	std::recursive_timed_mutex		m_pSection;
	sockaddr_in		m_pHost;					// Structure (Windows Sockets) which holds address of the local machine
	sockaddr_in6	m_pHostIPv6;				// Structure (Windows Sockets) which holds address of the local machine
	
	bool			m_bAutoConnect;
	volatile bool	m_bConnected;				// Network has finished initializing and is connected
	uint64_t			m_tStartedConnecting;		// The time Shareaza started trying to connect
	TRISTATE		m_bUPnPPortsForwarded;		// UPnP values are assigned when the discovery is complete

protected:
	std::string		m_sHostName;
	mutable std::recursive_mutex	m_pHASection;
	std::list< uint32_t >	m_pHostAddresses;

	struct ipv6_compare {
		inline bool operator()(const in6_addr& _Left, const in6_addr& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( in6_addr ) ) > 0 );
		}
	};

	typedef std::set< in6_addr, ipv6_compare > ipv6_set;
	ipv6_set m_pHostAddressesIPv6;

	uint32_t			m_nUPnPTier;				// UPnP tier number (0..UPNP_MAX)
	uint64_t			m_tUPnPMap;					// Time of last UPnP port mapping
	bool			m_bHomeNetworkNAT;				// Home network NAT> LAN NAT> Internet

	typedef struct
	{
		std::wstring		m_sAddress;
		PROTOCOLID	m_nProtocol;
		uint16_t		m_nPort;
		uint8_t		m_nCommand;
		bool		m_bCancelled;
	} ResolveStruct;

	typedef std::unordered_map< uv_getaddrinfo_t*, ResolveStruct* > CResolveMap;

	CResolveMap					m_pLookups;
	mutable std::recursive_mutex	m_pLookupsSection;

	class CJob
	{
	public:
		enum JobType { Null, Hit, Search };

		CJob(JobType nType = Null, void* pData = nullptr, int32_t nStage = 0)
			: m_nType( nType )
			, m_pData( pData )
			, m_nStage( nStage )
		{
		}

		CJob(const CJob& oJob)
			: m_nType( oJob.m_nType )
			, m_pData( oJob.m_pData )
			, m_nStage( oJob.m_nStage )
		{
		}

		CJob& Assign(const CJob& oJob)
		{
			m_nType = oJob.m_nType;
			m_pData = oJob.m_pData;
			m_nStage = oJob.m_nStage;
			return *this;
		}

		void Next()
		{
			++ m_nStage;
		}

		JobType GetType() const
		{
			return m_nType;
		}

		void* GetData() const
		{
			return m_pData;
		}

		int32_t GetStage() const
		{
			return m_nStage;
		}

	protected:
		JobType	m_nType;
		void*	m_pData;
		int32_t		m_nStage;
	};
	std::recursive_mutex	m_pJobSection;	// m_oJobs synchronization
	std::list< CJob >		m_oJobs;

	// Process asynchronous jobs (hits, searches, etc.)
	void		RunJobs();
	void		ClearJobs();

	// Handle and destroy query searches
	bool		ProcessQuerySearch(CNetwork::CJob& oJob);

	// Handle and destroy query hits
	bool		ProcessQueryHits(CNetwork::CJob& oJob);

	// libuv getaddrinfo completion
	static void OnResolve(uv_getaddrinfo_t* req, int status, addrinfo* res);
	void HandleResolved(const ResolveStruct* pResolve, const in_addr* pAddress);

	// Cancel pending libuv DNS requests
	void		ClearResolve();

	bool		PreRun();
	void		OnRun();
	void		PostRun();

// Operations
public:
	// Initialize network: Windows Sockets, Windows Firewall, UPnP NAT.
	bool		Init();
	// Shutdown network
	void		Clear();
	bool		IsSelfIP(const in_addr& nAddress) const;
	bool		IsSelfIP(const in6_addr& nAddress) const;
	bool		IsAvailable() const;
	bool		IsConnected() const;
	bool		IsListening() const;
	bool		IsListeningIPv6() const;
	bool		IsWellConnected() const;
	bool		IsStable() const;
	bool		IsStableIPv6() const;
	bool		IsFirewalled(int32_t nCheck = CHECK_UDP) const;
	uint32_t		GetStableTime() const;
	bool		IsConnectedTo(const in_addr* pAddress) const;
	bool		IsConnectedTo(const in6_addr* pAddress) const;
	bool		ReadyToTransfer(uint64_t tNow) const;		// Are we ready to start downloading?

	bool		Connect(bool bAutoConnect = false);
	void		Disconnect();
	bool		ConnectTo(const wchar_t* pszAddress, int32_t nPort = 0, PROTOCOLID nProtocol = PROTOCOL_NULL, bool bNoUltraPeer = false);
	bool		AcquireLocalAddress(uv_os_sock_t hSocket, bool bPort = false, const in_addr* pFromAddress = nullptr, const in6_addr* pFromIPv6Address = nullptr);
	bool		AcquireLocalAddress(const wchar_t* pszHeader, uint16_t nPort = 0, const in_addr* pFromAddress = nullptr, const in6_addr* pFromIPv6Address = nullptr);
	bool		AcquireLocalAddress(const in_addr& pAddress, uint16_t nPort = 0, const in_addr* pFromAddress = nullptr);
	bool		AcquireLocalAddress(const in6_addr& pAddress, uint16_t nPort = 0, const in6_addr* pFromAddress = nullptr);
	static bool	Resolve(const wchar_t* pszHost, int32_t nPort, sockaddr_in* pHost, bool bNames = true);
	bool		AsyncResolve(const wchar_t* pszAddress, uint16_t nPort, PROTOCOLID nProtocol, uint8_t nCommand);
	// Pending network name resolves queue size
	uint32_t		GetResolveCount() const;
	bool		IsReserved(const in_addr* pAddress) const;
	bool		IsReserved(const in6_addr* pAddress) const;
	uint16_t		RandomPort() const;
	void		CreateID(Hashes::Guid& oID);
	bool		IsFirewalledAddress(const in_addr* pAddress, bool bIncludeSelf = false, bool bIgnoreLocalIP = Settings.Connection.IgnoreLocalIP) const;
	bool		IsFirewalledAddress(const in6_addr* pAddress, bool bIncludeSelf = false, bool bIgnoreLocalIP = Settings.Connection.IgnoreLocalIP) const;
	bool		IsValidAddressFor(const in_addr* pForAddress, const in_addr* pAddress) const;
	bool		IsValidAddressFor(const in6_addr* pForAddress, const in6_addr* pAddress) const;
	bool		IsHomeNetwork(const in_addr* pAddress) const;
	bool		IsLocalAreaNetwork(const in_addr* pAddress) const;
	int32_t			GetNetworkLevel(const in_addr* pAddress) const;
	int32_t			GetNetworkLevel(const in6_addr* pAddress) const;
	in_addr		GetMyAddressFor(const in_addr* pAddress) const;
	in6_addr	GetMyAddressFor(const in6_addr* pAddress) const;
	uint16_t		GetPort() const;

	bool		GetNodeRoute(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour, sockaddr_in* pEndpoint);
	bool		RoutePacket(CG2Packet* pPacket);
	bool		SendPush(const Hashes::Guid& oGUID, uint32_t nIndex = 0);
	bool		RouteHits(CQueryHit* pHits, CPacket* pPacket);
	// Handle push for downloads, chats and browsers
	bool		OnPush(const Hashes::Guid& oGUID, CConnection* pConnection);

	// Add query search to queue
	void		OnQuerySearch(CLocalSearch* pSearch);

	// Add query hit to queue
	void		OnQueryHits(CQueryHit* pHits);

	// Safe way to accept socket
	static uv_os_sock_t AcceptSocket(uv_os_sock_t hSocket, sockaddr_in* addr);
	static uv_os_sock_t AcceptSocket(uv_os_sock_t hSocket, sockaddr_in6* addr);

	// Safe way to close socket
	static void	CloseSocket(uv_os_sock_t& hSocket, const bool bForce);
	// Safe way to send TCP data
	static int32_t Send(uv_os_sock_t s, const char* buf, int32_t len);
	static int32_t SSLSend(SSL* s, const char* buf, int32_t len);
	// Safe way to send UDP data
	static int32_t SendTo(uv_os_sock_t s, const char* buf, int32_t len, const sockaddr_in* pTo);
	static int32_t SendTo(uv_os_sock_t s, const char* buf, int32_t len, const sockaddr_in6* pTo);
	// Safe way to receive TCP data
	static int32_t Recv(uv_os_sock_t s, char* buf, int32_t len);
	static int32_t SSLRecv(SSL* s, char* buf, int32_t len);
	// Safe way to receive UDP data
	static int32_t RecvFrom(uv_os_sock_t s, char* buf, int32_t len, sockaddr_in* pFrom);
	static int32_t RecvFrom(uv_os_sock_t s, char* buf, int32_t len, sockaddr_in6* pFrom);
	// Safe way to call WSACleanup
	static void Cleanup();

	// Create TCP and UDP port mappings
	void MapPorts();
	// Remove TCP and UDP port mappings
	void DeletePorts();
	// UPnP success (called by UPnP-services)
	void OnMapSuccess();
	// UPnP error (called by UPnP-services)
	void OnMapFailed();

	friend class CHandshakes;
	friend class CNeighbours;
};

extern CNetwork Network;