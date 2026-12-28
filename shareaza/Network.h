#pragma once

#include "ThreadImpl.h"
#include "Settings.h"
#include <uv.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "libssl.lib")
#pragma comment(lib, "libcrypto.lib")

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

// mingw-w64 的 ws2ipdef.h 未提供 MSVC SDK 的 IN6_IS_ADDR_GLOBAL，
// 按 MSVC ws2ipdef.h 相同语义补齐：非特殊前缀（高 4 位不全 0 也不全 F）的
// 全局单播地址，排除 v4 兼容/映射、回环、组播、链路本地与站点本地。
#if defined(__MINGW32__)
inline BOOLEAN IN6_IS_ADDR_GLOBAL( CONST IN6_ADDR* pAddress )
{
	ULONG High = ( pAddress->s6_bytes[ 0 ] & 0xf0u );
	return (BOOLEAN)( ( High != 0 ) && ( High != 0xf0 ) );
}
#endif

class CNetwork : public CThreadImpl
{
public:
	CNetwork();
	~CNetwork();

// Attributes
public:
	std::unique_ptr< CRouteCache >	NodeRoute;
	std::unique_ptr< CRouteCache >	QueryRoute;
	std::unique_ptr< CQueryKeys >	QueryKeys;
	std::unique_ptr< CUPnP >		UPnPFinder;			// UPnP

	CMutexEx		m_pSection;
	SOCKADDR_IN		m_pHost;					// Structure (Windows Sockets) which holds address of the local machine
	SOCKADDR_IN6	m_pHostIPv6;				// Structure (Windows Sockets) which holds address of the local machine
	
	BOOL			m_bAutoConnect;
	volatile bool	m_bConnected;				// Network has finished initializing and is connected
	uint64_t			m_tStartedConnecting;		// The time Shareaza started trying to connect
	TRISTATE		m_bUPnPPortsForwarded;		// UPnP values are assigned when the discovery is complete

protected:
	std::string		m_sHostName;
	mutable CRazaCriticalSection	m_pHASection;
	CListCompat< ULONG >	m_pHostAddresses;

	struct ipv6_compare {
		inline bool operator()(const IN6_ADDR& _Left, const IN6_ADDR& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( IN6_ADDR ) ) > 0 );
		}
	};

	typedef std::set< IN6_ADDR, ipv6_compare > ipv6_set;
	ipv6_set m_pHostAddressesIPv6;

	uint32_t			m_nUPnPTier;				// UPnP tier number (0..UPNP_MAX)
	uint64_t			m_tUPnPMap;					// Time of last UPnP port mapping
	BOOL			m_bHomeNetworkNAT;				// Home network NAT> LAN NAT> Internet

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
	mutable CRazaCriticalSection	m_pLookupsSection;

	class CJob
	{
	public:
		enum JobType { Null, Hit, Search };

		CJob(JobType nType = Null, void* pData = NULL, int32_t nStage = 0)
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

		CJob& operator=(const CJob& oJob)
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
	CRazaCriticalSection	m_pJobSection;	// m_oJobs synchronization
	CListCompat< CJob >		m_oJobs;

	// Process asynchronous jobs (hits, searches, etc.)
	void		RunJobs();
	void		ClearJobs();

	// Handle and destroy query searches
	bool		ProcessQuerySearch(CNetwork::CJob& oJob);

	// Handle and destroy query hits
	bool		ProcessQueryHits(CNetwork::CJob& oJob);

	// libuv getaddrinfo completion
	static void OnResolve(uv_getaddrinfo_t* req, int status, addrinfo* res);
	void HandleResolved(const ResolveStruct* pResolve, const IN_ADDR* pAddress);

	// Cancel pending libuv DNS requests
	void		ClearResolve();

	// Restore WinINet connection to Internet
	bool		InternetConnect();

	bool		PreRun();
	void		OnRun();
	void		PostRun();

// Operations
public:
	// Initialize network: Windows Sockets, Windows Firewall, UPnP NAT.
	BOOL		Init();
	// Shutdown network
	void		Clear();
	BOOL		IsSelfIP(const IN_ADDR& nAddress) const;
	BOOL		IsSelfIP(const IN6_ADDR& nAddress) const;
	bool		IsAvailable() const;
	bool		IsConnected() const;
	bool		IsListening() const;
	bool		IsListeningIPv6() const;
	bool		IsWellConnected() const;
	bool		IsStable() const;
	bool		IsStableIPv6() const;
	BOOL		IsFirewalled(int32_t nCheck = CHECK_UDP) const;
	uint32_t		GetStableTime() const;
	BOOL		IsConnectedTo(const IN_ADDR* pAddress) const;
	BOOL		IsConnectedTo(const IN6_ADDR* pAddress) const;
	BOOL		ReadyToTransfer(uint64_t tNow) const;		// Are we ready to start downloading?

	BOOL		Connect(BOOL bAutoConnect = FALSE);
	void		Disconnect();
	BOOL		ConnectTo(const wchar_t* pszAddress, int32_t nPort = 0, PROTOCOLID nProtocol = PROTOCOL_NULL, BOOL bNoUltraPeer = FALSE);
	BOOL		AcquireLocalAddress(SOCKET hSocket, bool bPort = false, const IN_ADDR* pFromAddress = NULL, const IN6_ADDR* pFromIPv6Address = NULL);
	BOOL		AcquireLocalAddress(const wchar_t* pszHeader, uint16_t nPort = 0, const IN_ADDR* pFromAddress = NULL, const IN6_ADDR* pFromIPv6Address = NULL);
	BOOL		AcquireLocalAddress(const IN_ADDR& pAddress, uint16_t nPort = 0, const IN_ADDR* pFromAddress = NULL);
	BOOL		AcquireLocalAddress(const IN6_ADDR& pAddress, uint16_t nPort = 0, const IN6_ADDR* pFromAddress = NULL);
	static BOOL	Resolve(const wchar_t* pszHost, int32_t nPort, SOCKADDR_IN* pHost, BOOL bNames = TRUE);
	BOOL		AsyncResolve(const wchar_t* pszAddress, uint16_t nPort, PROTOCOLID nProtocol, uint8_t nCommand);
	// Pending network name resolves queue size
	UINT		GetResolveCount() const;
	BOOL		IsReserved(const IN_ADDR* pAddress) const;
	BOOL		IsReserved(const IN6_ADDR* pAddress) const;
	uint16_t		RandomPort() const;
	void		CreateID(Hashes::Guid& oID);
	BOOL		IsFirewalledAddress(const IN_ADDR* pAddress, BOOL bIncludeSelf = FALSE, BOOL bIgnoreLocalIP = Settings.Connection.IgnoreLocalIP) const;
	BOOL		IsFirewalledAddress(const IN6_ADDR* pAddress, BOOL bIncludeSelf = FALSE, BOOL bIgnoreLocalIP = Settings.Connection.IgnoreLocalIP) const;
	BOOL		IsValidAddressFor(const IN_ADDR* pForAddress, const IN_ADDR* pAddress) const;
	BOOL		IsValidAddressFor(const IN6_ADDR* pForAddress, const IN6_ADDR* pAddress) const;
	BOOL		IsHomeNetwork(const IN_ADDR* pAddress) const;
	BOOL		IsLocalAreaNetwork(const IN_ADDR* pAddress) const;
	int32_t			GetNetworkLevel(const IN_ADDR* pAddress) const;
	int32_t			GetNetworkLevel(const IN6_ADDR* pAddress) const;
	IN_ADDR		GetMyAddressFor(const IN_ADDR* pAddress) const;
	IN6_ADDR	GetMyAddressFor(const IN6_ADDR* pAddress) const;
	uint16_t		GetPort() const;

	BOOL		GetNodeRoute(const Hashes::Guid& oGUID, CNeighbour** ppNeighbour, SOCKADDR_IN* pEndpoint);
	BOOL		RoutePacket(CG2Packet* pPacket);
	BOOL		SendPush(const Hashes::Guid& oGUID, uint32_t nIndex = 0);
	BOOL		RouteHits(CQueryHit* pHits, CPacket* pPacket);
	// Handle push for downloads, chats and browsers
	BOOL		OnPush(const Hashes::Guid& oGUID, CConnection* pConnection);

	// Add query search to queue
	void		OnQuerySearch(CLocalSearch* pSearch);

	// Add query hit to queue
	void		OnQueryHits(CQueryHit* pHits);

	// Safe way to accept socket
	static SOCKET AcceptSocket(SOCKET hSocket, SOCKADDR_IN* addr, LPCONDITIONPROC lpfnCondition, DWORD_PTR dwCallbackData = 0);
	static SOCKET AcceptSocket(SOCKET hSocket, SOCKADDR_IN6* addr, LPCONDITIONPROC lpfnCondition, DWORD_PTR dwCallbackData = 0);

	// Safe way to close socket
	static void	CloseSocket(SOCKET& hSocket, const bool bForce);
	// Safe way to send TCP data
	static int32_t Send(SOCKET s, const char* buf, int32_t len);
	static int32_t SSLSend(SSL* s, const char* buf, int32_t len);
	// Safe way to send UDP data
	static int32_t SendTo(SOCKET s, const char* buf, int32_t len, const SOCKADDR_IN* pTo);
	static int32_t SendTo(SOCKET s, const char* buf, int32_t len, const SOCKADDR_IN6* pTo);
	// Safe way to receive TCP data
	static int32_t Recv(SOCKET s, char* buf, int32_t len);
	static int32_t SSLRecv(SSL* s, char* buf, int32_t len);
	// Safe way to receive UDP data
	static int32_t RecvFrom(SOCKET s, char* buf, int32_t len, SOCKADDR_IN* pFrom);
	static int32_t RecvFrom(SOCKET s, char* buf, int32_t len, SOCKADDR_IN6* pFrom);
	// Safe way to call InternetOpen
	static HINTERNET InternetOpen();
	// Safe way to call InternetOpenUrl
	static HINTERNET InternetOpenUrl(HINTERNET hInternet, const wchar_t* lpszUrl, const wchar_t* lpszHeaders, uint32_t dwHeadersLength, uint32_t dwFlags);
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