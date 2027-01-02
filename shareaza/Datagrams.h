#pragma once

#define DATAGRAM_HASH_SIZE		32
#define DATAGRAM_HASH_MASK		31

#pragma pack(push,1)

typedef struct
{
	char	szTag[3];
	uint8_t	nFlags;
	uint16_t	nSequence;
	uint8_t	nPart;
	uint8_t	nCount;
} SGP_HEADER;

#pragma pack(pop)

#define SGP_TAG_2		"GND"
#define SGP_DEFLATE		0x01
#define SGP_ACKNOWLEDGE	0x02

typedef struct
{
	uint32_t		nTotal;
	uint64_t		tLast;
	uint32_t		nMeasure;
	uint32_t		pHistory[24];
	uint64_t		pTimes[24];
	uint32_t		nPosition;
	uint64_t		tLastAdd;
	uint64_t		tLastSlot;
} UDPBandwidthMeter;

class CBuffer;
class CDatagramIn;
class CDatagramOut;
class CPacket;


class CDatagrams
{
public:
	CDatagrams();
	~CDatagrams();

	uint32_t				m_nInBandwidth;
	uint32_t				m_nInFrags;
	uint32_t				m_nInPackets;

	uint32_t				m_nOutBandwidth;
	uint32_t				m_nOutFrags;
	uint32_t				m_nOutPackets;

	bool	Listen();
	bool	ListenIPv6();
	void	Disconnect();

	// True if the socket is valid, false if its closed
	inline bool IsValid(bool bIPv6 = false) const
	{
		if ( bIPv6 )
			return ( m_hSocketIPv6 != static_cast< uv_os_sock_t >( -1 ) );
		else
			return ( m_hSocket[ 0 ] != static_cast< uv_os_sock_t >( -1 ) );
	}

	// Avoid using this function directly, use !Network.IsFirewalled(CHECK_UDP) instead
	inline bool IsStable(bool bIPv6 = false) const
	{
		return IsValid(bIPv6) && ( bIPv6 ? m_bStableIPv6: m_bStable );
	}

	inline void SetStable(bool bStable = true)
	{
		m_bStable = bStable;
	}

	inline void SetStableIPv6(bool bStable = true)
	{
		m_bStableIPv6 = bStable;
	}

	bool	Send(const in_addr* pAddress, uint16_t nPort, CPacket* pPacket, bool bRelease = true, void * pToken = nullptr, bool bAck = true);
	bool	Send(const in6_addr* pAddress, uint16_t nPort, CPacket* pPacket, bool bRelease = true, void * pToken = nullptr, bool bAck = true);
	
	bool	Send(const sockaddr_in* pHost, CPacket* pPacket, bool bRelease = true, void * pToken = nullptr, bool bAck = true);
	bool	Send(const sockaddr_in6* pHost, CPacket* pPacket, bool bRelease = true, void * pToken = nullptr, bool bAck = true);
	
	void	PurgeToken(void * pToken);
	void	OnRun();

protected:
	uv_os_sock_t			m_hSocketIPv6;		// IPv6 socket
	uv_os_sock_t			m_hSocket[ 5 ];		// [ 0 ] - Main Shareaza port (0.0.0.0:6346)
										// [ 1 ] - Broadcast Shareaza port (0.0.0.0:6346)
										// [ 2 ] - eD2K multi-cast port: 224.0.0.1:5000
										// [ 3 ] - G1 LimeWire multi-cast port: 234.21.81.1:6347
										// [ 4 ] - BitTorrent multi-cast port (http://bittorrent.org/beps/bep_0014.html): 239.192.152.143:6771
	uint16_t			m_nSequence;
	bool			m_bStable;
	bool			m_bStableIPv6;
	uint64_t			m_tLastWrite;

	CBuffer*		m_pBufferBuffer;	// Output buffers
	uint32_t			m_nBufferBuffer;	// Number of output buffers (Settings.Gnutella2.UdpBuffers)
	CBuffer*		m_pBufferFree;		// List of free output buffers
	uint32_t			m_nBufferFree;		// Number of items in list of free output buffers

	CDatagramIn*	m_pInputBuffer;
	uint32_t			m_nInputBuffer;
	CDatagramIn*	m_pInputFree;
	CDatagramIn*	m_pInputFirst;
	CDatagramIn*	m_pInputLast;
	CDatagramIn*	m_pInputHash[ DATAGRAM_HASH_SIZE ];

	CDatagramOut*	m_pOutputBuffer;
	uint32_t			m_nOutputBuffer;
	CDatagramOut*	m_pOutputFree;
	CDatagramOut*	m_pOutputFirst;
	CDatagramOut*	m_pOutputLast;
	CDatagramOut*	m_pOutputHash[ DATAGRAM_HASH_SIZE ];

	UDPBandwidthMeter	m_mInput;
	UDPBandwidthMeter	m_mOutput;

	// Buffer for current incoming UDP packet. It's global since CDatagrams
	// process one packet at once only. Maximal UDP size 64KB + 1. Zero terminated.
	uint8_t			m_pReadBuffer[ 65537 ];

	void	Measure();
	bool	TryWrite();
	void	ManageOutput();
	void	Remove(CDatagramOut* pDG);
	bool	ReserveOutput(CPacket* pPacket, bool bRelease);
	void	AttachOutput(CDatagramOut* pDG, uint8_t nHash, void * pToken);

	bool	TryRead(int32_t nIndex);
	bool	TryReadIPv6();
	bool	OnDatagram(const sockaddr_in* pHost, const uint8_t* pBuffer, uint32_t nLength);
	bool	OnDatagram(const sockaddr_in6* pHost, const uint8_t* pBuffer, uint32_t nLength);
	bool	OnReceiveSGP(const sockaddr_in* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	bool	OnReceiveSGP(const sockaddr_in6* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	bool	OnAcknowledgeSGP(const sockaddr_in* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	bool	OnAcknowledgeSGP(const sockaddr_in6* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	void	ManagePartials();
	void	Remove(CDatagramIn* pDG, bool bReclaimOnly = false);
};

extern CDatagrams Datagrams;
