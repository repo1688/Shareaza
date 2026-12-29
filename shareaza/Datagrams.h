#pragma once

#define DATAGRAM_HASH_SIZE		32
#define DATAGRAM_HASH_MASK		31

#pragma pack(push,1)

typedef struct
{
	CHAR	szTag[3];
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

	BOOL	Listen();
	BOOL	ListenIPv6();
	void	Disconnect();

	// True if the socket is valid, false if its closed
	inline BOOL IsValid(bool bIPv6 = false) const
	{
		if ( bIPv6 )
			return ( m_hSocketIPv6 != INVALID_SOCKET );
		else
			return ( m_hSocket[ 0 ] != INVALID_SOCKET );
	}

	// Avoid using this function directly, use !Network.IsFirewalled(CHECK_UDP) instead
	inline BOOL IsStable(bool bIPv6 = false) const
	{
		return IsValid(bIPv6) && ( bIPv6 ? m_bStableIPv6: m_bStable );
	}

	inline void SetStable(BOOL bStable = TRUE)
	{
		m_bStable = bStable;
	}

	inline void SetStableIPv6(BOOL bStable = TRUE)
	{
		m_bStableIPv6 = bStable;
	}

	BOOL	Send(const IN_ADDR* pAddress, uint16_t nPort, CPacket* pPacket, BOOL bRelease = TRUE, LPVOID pToken = NULL, BOOL bAck = TRUE);
	BOOL	Send(const IN6_ADDR* pAddress, uint16_t nPort, CPacket* pPacket, BOOL bRelease = TRUE, LPVOID pToken = NULL, BOOL bAck = TRUE);
	
	BOOL	Send(const SOCKADDR_IN* pHost, CPacket* pPacket, BOOL bRelease = TRUE, LPVOID pToken = NULL, BOOL bAck = TRUE);
	BOOL	Send(const SOCKADDR_IN6* pHost, CPacket* pPacket, BOOL bRelease = TRUE, LPVOID pToken = NULL, BOOL bAck = TRUE);
	
	void	PurgeToken(LPVOID pToken);
	void	OnRun();

protected:
	SOCKET			m_hSocketIPv6;		// IPv6 socket
	SOCKET			m_hSocket[ 5 ];		// [ 0 ] - Main Shareaza port (0.0.0.0:6346)
										// [ 1 ] - Broadcast Shareaza port (0.0.0.0:6346)
										// [ 2 ] - eD2K multi-cast port: 224.0.0.1:5000
										// [ 3 ] - G1 LimeWire multi-cast port: 234.21.81.1:6347
										// [ 4 ] - BitTorrent multi-cast port (http://bittorrent.org/beps/bep_0014.html): 239.192.152.143:6771
	uint16_t			m_nSequence;
	BOOL			m_bStable;
	BOOL			m_bStableIPv6;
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
	BOOL	TryWrite();
	void	ManageOutput();
	void	Remove(CDatagramOut* pDG);
	BOOL	ReserveOutput(CPacket* pPacket, BOOL bRelease);
	void	AttachOutput(CDatagramOut* pDG, uint8_t nHash, LPVOID pToken);

	BOOL	TryRead(int32_t nIndex);
	BOOL	TryReadIPv6();
	BOOL	OnDatagram(const SOCKADDR_IN* pHost, const uint8_t* pBuffer, uint32_t nLength);
	BOOL	OnDatagram(const SOCKADDR_IN6* pHost, const uint8_t* pBuffer, uint32_t nLength);
	BOOL	OnReceiveSGP(const SOCKADDR_IN* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	BOOL	OnReceiveSGP(const SOCKADDR_IN6* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	BOOL	OnAcknowledgeSGP(const SOCKADDR_IN* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	BOOL	OnAcknowledgeSGP(const SOCKADDR_IN6* pHost, const SGP_HEADER* pHeader, uint32_t nLength);
	void	ManagePartials();
	void	Remove(CDatagramIn* pDG, BOOL bReclaimOnly = FALSE);
};

extern CDatagrams Datagrams;
