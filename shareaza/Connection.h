// CConnection holds a socket used to communicate with a remote computer, and is the root of a big inheritance tree
// http://shareazasecurity.be/wiki/index.php?title=Developers.Code.CConnection

#pragma once

#include "Buffer.h"
#include "Packet.h"
#define OPENSSL_NO_STDIO
#include <openssl/ssl.h>
#include <openssl/err.h>


// A socket connection to a remote computer on the Internet running peer-to-peer software
class CConnection
{
// Construction
protected:
	CConnection(PROTOCOLID nProtocol = PROTOCOL_ANY);
	virtual ~CConnection();

// Attributes
public:
	sockaddr_in	m_pHost;		// The remote computer's IP address in Windows Sockets format
	sockaddr_in6 m_pHostIPv6;		// The remote computer's IPv6 address in Windows Sockets format
	std::wstring		m_sAddress;		// The same IP address in a string like "1.2.3.4"
	std::wstring		m_sCountry;		// The two letter country code of this host
	std::wstring		m_sCountryName;	// The full name of the country
	bool		m_bInitiated;	// True if we initiated the connection, false if the remote computer connected to us
	bool		m_bConnected;	// True when the socket is connected
	uint64_t		m_tConnected;	// The tick count when the socket connection was made
	uv_os_sock_t		m_hSocket;		// The actual Windows socket for the Internet connection to the remote computer
	std::wstring		m_sUserAgent;	// The name of the program the remote computer is running
	bool		m_bClientExtended;// Does the remote computer support extended functions i.e. running under Shareaza or compatible mod? In practice, this means can we use chat, browse, etc...
	std::wstring		m_sLastHeader;	// The handshake header that ReadHeaders most recently read
	PROTOCOLID	m_nProtocol;	// Detected protocol

// Buffers access
protected:
	// Class that looks like CBuffer* but with syncronization
	
	bool		m_bAutoDelete;				// Delete this object in Close() method
	bool		m_bPeerClosed;				// Set by OnRead when recv() returns 0

private:
	std::recursive_mutex*	m_pInputSection;
	CBuffer*			m_pInput;			// Data from the remote computer, will be compressed if the remote computer is sending compressed data
	std::recursive_mutex*	m_pOutputSection;
	CBuffer*			m_pOutput;			// Data to send to the remote computer, will be compressed if we are sending the remote computer compressed data
	int32_t			m_nQueuedRun;				// The queued run state of 0, 1, or 2 (do)
	const wchar_t*	m_pszDelayCloseReason;		// Reason for DelayClose()

	CConnection(const CConnection&);
	SSL* sslConnection;
	bool m_bTLSHandshaked;
	bool m_bTLSClientStart;

public:
	inline std::recursive_mutex* InputSection() const throw()
	{
		return m_pInputSection;
	}

	inline std::recursive_mutex* OutputSection() const throw()
	{
		return m_pOutputSection;
	}

	inline CBuffer* GetInput() const throw()
	{
		return m_pInput;
	}

	inline CBuffer* GetOutput() const throw()
	{
		return m_pOutput;
	}

// Operations
public:
	// Exchange data with the other computer, measure bandwidth, and work with headers
	virtual bool DoRun();	// libuv-driven readiness path: read, write and run protocol state
	void QueueRun();		// (do) may no longer be in use
	void Measure();			// Measure the bandwidth, setting nMeasure in the bandwidth meters for each direction
	void MeasureIn();		// Measure the incoming bandwidth, setting nMeasure in the bandwidth meter
	void MeasureOut();		// Measure the outgoing bandwidth, setting nMeasure in the bandwidth meter
	bool ReadHeaders();		// Read text headers sitting in the input buffer
	bool SendMyAddress();	// If we are listening on a port, tell the other computer our IP address and port number

	void SendHTML(HttpPage nPage);
	void LogOutgoing();

	// True if the socket is valid, false if its closed
	inline bool IsValid() const throw()
	{
		return ( m_hSocket != static_cast< uv_os_sock_t >( -1 ) );
	}

	inline bool IsIPv6Host() const throw()
	{
		if ( m_pHost.sin_addr.s_addr == INADDR_ANY || m_pHost.sin_addr.s_addr == INADDR_NONE )
		{
			int32_t i = 0;

			for (; i < 16 && m_pHostIPv6.sin6_addr.s6_addr[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

	inline bool IsOutputExist() const throw()
	{
		std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );

		return ( m_pOutput != nullptr );
	}

	inline bool IsInputExist() const throw()
	{
		std::lock_guard< std::recursive_mutex > oOutputLock( *m_pInputSection );

		return ( m_pInput != nullptr );
	}

	inline uint32_t GetOutputLength() const throw()
	{
		std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );

		return m_pOutput->m_nLength;
	}

	inline uint32_t GetInputLength() const throw()
	{
		std::lock_guard< std::recursive_mutex > oOutputLock( *m_pInputSection );

		return m_pInput->m_nLength;
	}

	inline void WriteReversed(const void* pData, const size_t nLength) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			m_pOutput->AddReversed( pData, nLength );
		}
		OnOutputQueued();
	}

	virtual void OnOutputQueued() throw() {}

	inline void Write(const void* pData, const size_t nLength) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			m_pOutput->Add( pData, nLength );
		}
		OnOutputQueued();
	}

	inline void Write(const char* pszText) throw() { Write( (const void*)pszText, strlen( pszText ) ); }
	inline void Write(const char* pszText, const size_t nLength) throw() { Write( (const void*)pszText, nLength ); }

	inline void Write(const std::wstring& strData, const uint32_t nCodePage = RazaEncodingAnsi) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			m_pOutput->Print( strData, nCodePage );
		}
		OnOutputQueued();
	}

	inline void Write(const CBuffer* pBuffer) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			m_pOutput->Add( pBuffer->m_pBuffer, pBuffer->m_nLength );
		}
		OnOutputQueued();
	}

	inline void Write(CPacket* pPacket) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			pPacket->ToBuffer( m_pOutput );
		}
		OnOutputQueued();
	}

	template
		<
		typename Descriptor,
		template< typename > class StoragePolicy,
		template< typename > class CheckingPolicy,
		template< typename > class ValidationPolicy
		>
	inline void Write(Hashes::Hash< Descriptor, StoragePolicy,
		CheckingPolicy, ValidationPolicy >& oHash) throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			m_pOutput->Add( &oHash[ 0 ], oHash.byteCount );
		}
		OnOutputQueued();
	}

	template
		<
		typename Descriptor,
		template< typename > class StoragePolicy,
		template< typename > class CheckingPolicy,
		template< typename > class ValidationPolicy
		>
	inline void Read(Hashes::Hash< Descriptor, StoragePolicy,
		CheckingPolicy, ValidationPolicy >& oHash) throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		m_pInput->Read( &oHash[ 0 ], oHash.byteCount );
	}

	inline bool Read(void* pData, const size_t nLength) throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		return m_pInput->Read( pData, nLength );
	}

	inline bool Read(std::wstring& strData, bool bPeek = false) throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		return m_pInput->ReadLine( strData, bPeek );
	}

	inline void RemoveFromInput(const size_t nLength) throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		m_pInput->Remove( nLength );
	}

	inline void Prefix(const char* pszText, const size_t nLength) throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		m_pInput->Prefix( pszText, nLength );
	}

	inline uint8_t PeekAt(const size_t nPos) const throw()
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		return m_pInput->m_pBuffer[ nPos ];
	}

	inline bool StartsWith(const char* pszString, const size_t nLength)
	{
		std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );

		return m_pInput->StartsWith( pszString, nLength, false );
	}

	inline bool StartsWith(const char* pszString) { return StartsWith( pszString, strlen( pszString ) ); }

	inline void CreateBuffers() throw()
	{
		{
			std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );
			if ( ! m_pInput )
				m_pInput = new CBuffer();
		}
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			if ( ! m_pOutput )
				m_pOutput = new CBuffer();
		}
	}

	inline void DestroyBuffers() throw()
	{
		if ( m_pInputSection )
		{
			std::lock_guard< std::recursive_mutex > oInputLock( *m_pInputSection );
			delete m_pInput;
			m_pInput = nullptr;
		}
		if ( m_pOutputSection )
		{
			std::lock_guard< std::recursive_mutex > oOutputLock( *m_pOutputSection );
			delete m_pOutput;
			m_pOutput = nullptr;
		}
	}

// Overrides
public:
	// Make a connection, accept a connection, copy a connection, and close a connection
	virtual bool ConnectTo(const sockaddr_in* pHost);                  // Connect to an IP address and port number
	virtual bool ConnectTo(const sockaddr_in6* pHost);
	virtual bool ConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual bool ConnectTo(const in6_addr* pAddress, uint16_t nPort);
	virtual bool SSLConnectTo(const in_addr* pAddress, uint16_t nPort);
	virtual bool SSLConnectTo(const in6_addr* pAddress, uint16_t nPort);
	// Native OpenSSL TLS helpers on an already-connected socket (FTPS / HTTPS)
	bool PrepareTLS();
	bool HandshakeTLS();
	bool StartTLS();
	virtual void AcceptFrom(uv_os_sock_t hSocket, sockaddr_in* pHost); // Accept a connection from a remote computer
	virtual void AcceptFrom(uv_os_sock_t hSocket, sockaddr_in6* pHost); // Accept a connection from a remote computer
	virtual void AttachTo(CConnection* pConnection);             // Copy a connection (do)
	virtual void Close(const wchar_t* pszReason = nullptr);		// Disconnect from the remote computer
	virtual void DelayClose(const wchar_t* pszReason);		// Send the buffer then close the socket, record the error given

	// Read and write data through the socket, and look at headers
	virtual bool OnRun();                // (do) just returns true
	virtual bool OnConnected();          // (do) just returns true
	virtual bool OnRead();               // Read data waiting in the socket into the input buffer
	virtual bool OnSSLRead();               // Read data waiting in the socket into the input buffer
	virtual bool OnWrite();              // Move the contents of the output buffer into the socket
	virtual bool OnSSLWrite();              // Move the contents of the output buffer into the socket
	virtual void OnDropped(); 			 // (do) empty
	virtual bool OnHeaderLine(std::wstring& strHeader, std::wstring& strValue); // Processes a single line from the headers
	virtual bool OnHeadersComplete();    // (do) just returns true

// Statics
public:
	// Hard-coded settings for the bandwidth transfer meter
	static const uint64_t	METER_SECOND	= 1000000000ull;				// 1 second in nanoseconds (uv_hrtime)
	static const uint64_t	METER_MINIMUM	= METER_SECOND / 10ull;			// Granuality of bandwidth meter, 1/10th of a second
	static const uint64_t	METER_LENGTH	= 60ull;						// Number of slots in the bandwidth meter
	static const uint64_t	METER_PERIOD	= METER_MINIMUM * METER_LENGTH;	// The time that the bandwidth meter keeps information for

	// Keep track of how fast we are reading or writing bytes to a socket
	typedef struct
	{
		// Options to limit bandwidth
		uint32_t*	pLimit;		// Points to a DWORD that holds the limit for this bandwidth meter

		// Transfer statistics
		uint32_t	nTotal;		// The total number of bytes read or written
		uint64_t	tLast;		// The time the last read or write happened
		uint32_t	nMeasure;	// The average speed in bytes per second over the last METER_PERIOD

		// The arrays of byte counts and times
		uint32_t			pHistory[METER_LENGTH];	// Records of a number of bytes transferred
		uint64_t			pTimes[METER_LENGTH];	// The times each of these transfers happened
		uint32_t			nPosition;				// The next spot in the array to use
		mutable uint64_t	tLastLimit;				// When we last calculated the limit
		uint64_t			tLastSlot;				// When we started using this time slot

		void	Add(const uint32_t nBytes, const uint64_t tNow);					// Add to History and Time arrays
		uint32_t	CalculateLimit (uint64_t tNow, bool bMaxMode = true) const;	// Work out the limit
		uint32_t	CalculateUsage (uint64_t tTime ) const;						// Work out the meter usage from a given time
																			// ( optimal for time periods more than METER_LENGTH / 2 )
		uint32_t	CalculateUsage (uint64_t tTime, bool bShortPeriod ) const;		// Work out the meter usage from a given time
																			// ( optimal for time periods less than METER_LENGTH / 2 )
	} TCPBandwidthMeter;

	// Structures to control bandwidth in each direction
	TCPBandwidthMeter m_mInput;		// Input TCP bandwidth meter
	TCPBandwidthMeter m_mOutput;	// Output TCP bandwidth meter
};
