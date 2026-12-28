// CConnection holds a socket used to communicate with a remote computer, and is the root of a big inheritance tree
// http://shareazasecurity.be/wiki/index.php?title=Developers.Code.CConnection

#include "StdAfx.h"
#include "UVLoop.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Connection.h"
#include "Network.h"
#include "Security.h"
#include "Buffer.h"
#include "VendorCache.h"




//////////////////////////////////////////////////////////////////////
// CConnection construction

// Make a new CConnection object
CConnection::CConnection(PROTOCOLID nProtocol)
	: m_bInitiated			( FALSE )
	, m_bConnected			( FALSE )
	, m_tConnected			( 0 )
	, m_hSocket				( INVALID_SOCKET )
	, m_pInput				( NULL )
	, m_pOutput				( NULL )
	, m_bClientExtended		( FALSE )
	, m_nQueuedRun			( 0 )
	, m_nProtocol			( nProtocol )
	, m_pszDelayCloseReason	( NULL )
	, m_bAutoDelete			( FALSE )
	, m_bPeerClosed			( FALSE )
	, sslConnection			( NULL )
	, m_bTLSHandshaked		( FALSE )
	, m_bTLSClientStart		( FALSE )
{
	ZeroMemory( &m_pHost, sizeof( m_pHost ) );
	m_pHost.sin_family = AF_INET;
	ZeroMemory( &m_pHostIPv6, sizeof( m_pHostIPv6 ) );
	m_pHostIPv6.sin6_family = AF_INET6;
	ZeroMemory( &m_mInput, sizeof( m_mInput ) );
	ZeroMemory( &m_mOutput, sizeof( m_mOutput ) );
	m_pInputSection = new CRazaCriticalSection();
	m_pOutputSection = new CRazaCriticalSection();
}

//////////////////////////////////////////////////////////////////////
// CConnection attach to an existing connection

// Call to copy a connection object to this one (do)
// Takes another connection object
void CConnection::AttachTo(CConnection* pConnection)
{
	// Make sure the socket isn't valid yet
	assert( ! IsValid() );								// Make sure the socket here isn't valid yet
	assert( RazaIsValidAddress( pConnection, sizeof( *pConnection ) ) );
	assert( pConnection->IsValid() );					// And make sure its socket exists

	DestroyBuffers();

	CQuickLock oOutputLock( *pConnection->m_pOutputSection );
	CQuickLock oInputLock( *pConnection->m_pInputSection );

	// Copy values from the given CConnection object to this one
	m_pHost				= pConnection->m_pHost;
	m_pHostIPv6			= pConnection->m_pHostIPv6;
	m_sAddress			= pConnection->m_sAddress;
	m_sCountry			= pConnection->m_sCountry;
	m_sCountryName		= pConnection->m_sCountryName;
	m_hSocket			= pConnection->m_hSocket;
	m_bInitiated		= pConnection->m_bInitiated;
	m_bConnected		= pConnection->m_bConnected;
	m_tConnected		= pConnection->m_tConnected;
	m_pInputSection		= pConnection->m_pInputSection;
	pConnection->m_pInputSection = NULL;
	m_pInput			= pConnection->m_pInput;
	m_pOutputSection	= pConnection->m_pOutputSection;
	pConnection->m_pOutputSection = NULL;
	m_pOutput			= pConnection->m_pOutput;
	m_sUserAgent		= pConnection->m_sUserAgent;
	m_bClientExtended	= pConnection->m_bClientExtended;
	m_nQueuedRun		= pConnection->m_nQueuedRun;
	if ( m_nProtocol <= PROTOCOL_NULL && pConnection->m_nProtocol > PROTOCOL_NULL )
		m_nProtocol		= pConnection->m_nProtocol;
	m_pszDelayCloseReason	= pConnection->m_pszDelayCloseReason;

	// Record the current time in the input and output TCP bandwidth meters
	m_mInput.tLast = m_mOutput.tLast = uv_hrtime();

	// Invalidate the socket in the given connection object so it's just here now
	pConnection->m_hSocket	= INVALID_SOCKET;

	// Null the input and output pointers
	pConnection->m_pInput	= NULL;
	pConnection->m_pOutput	= NULL;

	// Zero the memory of the input and output TCPBandwidthMeter objects
	ZeroMemory( &pConnection->m_mInput, sizeof( m_mInput ) );
	ZeroMemory( &pConnection->m_mOutput, sizeof( m_mOutput ) );
}

// Delete this CConnection object
CConnection::~CConnection()
{
	m_bAutoDelete = FALSE;

	CConnection::Close();

	// Delete and mark null the input and output buffers
	DestroyBuffers();
	delete m_pInputSection;
	delete m_pOutputSection;
}

void CConnection::LogOutgoing()
{
	CLockedBuffer pOutput( GetOutput() );
	if ( pOutput->m_nLength )
	{
		std::string msg( (const char*)pOutput->m_pBuffer, pOutput->m_nLength );
		wprintf( L"%s << %s\n", m_sAddress.c_str(), WideFromAscii( msg.c_str() ).c_str() );
	}
}

//////////////////////////////////////////////////////////////////////
// CConnection connect to

// Connect this CConnection object to a remote computer on the Internet
// Takes pHost, a pointer to a SOCKADDR_IN structure, which is MFC's way of holding an IP address and port number
// Returns true if connected
BOOL CConnection::ConnectTo(const SOCKADDR_IN* pHost)
{
	// Call the next ConnectTo method, and return the result
	return ConnectTo( &pHost->sin_addr, htons( pHost->sin_port ) );
}

BOOL CConnection::ConnectTo(const SOCKADDR_IN6* pHost)
{
	// Call the next ConnectTo method, and return the result
	return ConnectTo( &pHost->sin6_addr, htons( pHost->sin6_port ) );
}

// Connect this CConnection object to a remote computer on the Internet
// Takes pAddress, a Windows Sockets structure that holds an IP address, and takes the port number seprately
// Returns true if connected
BOOL CConnection::ConnectTo(const IN_ADDR* pAddress, uint16_t nPort)
{
	// Make sure the socket isn't already connected somehow
	if ( IsValid() )
		return FALSE;

	// Make sure we have an address and a nonzero port number
	if ( pAddress == NULL || nPort == 0 )
		return FALSE;

	// S_un.S_addr is the IP as a single unsigned 4-byte long
	if ( pAddress->S_un.S_addr == 0 )
		return FALSE;

	// The IP address is in the security list of government and corporate addresses we want to avoid
	if ( Security.IsDenied( pAddress ) )
	{
		// Report that we aren't connecting to this IP address and return false
		wprintf( L"Security manager barred a connection to %s.\n", WideFromAscii( inet_ntoa( *pAddress ) ).c_str() );
		return FALSE;
	}

	// The IN_ADDR structure we just got passed isn't the same as the one already stored in this object
	if ( pAddress != &m_pHost.sin_addr )
	{
		// Zero the memory of the entire SOCKADDR_IN structure m_pHost, and then copy in the sin_addr part
		ZeroMemory( &m_pHost, sizeof(m_pHost) );
		m_pHost.sin_addr = *pAddress;
	}

	// Fill in more parts of the m_pHost structure
	m_pHost.sin_family	= AF_INET;							// PF_INET means just normal IPv4, not IPv6 yet
	m_pHost.sin_port	= htons( nPort );					// Copy the port number into the m_pHost structure
	m_sAddress			= WideFromAscii( inet_ntoa( m_pHost.sin_addr ) );	// Save the IP address as a string of text


	// Create a socket and store it in m_hSocket
	m_hSocket = socket( PF_INET, SOCK_STREAM, IPPROTO_TCP );
	if ( ! IsValid() )	// Now, make sure it has been created
	{
		wprintf( L"Failed to create socket. (1st Try)\n" );
		// Second attempt
		m_hSocket = socket( PF_INET, SOCK_STREAM, IPPROTO_TCP );
		if ( ! IsValid() )
		{
			wprintf( L"Failed to create socket. (2nd Try)\n" );
			return FALSE;
		}
	}

	// Disables the Nagle algorithm for send coalescing
	VERIFY( setsockopt( m_hSocket, IPPROTO_TCP, TCP_NODELAY, "\x01", 1 ) == 0 );

	// Allows the socket to be bound to an address that is already in use
	VERIFY( setsockopt( m_hSocket, SOL_SOCKET, SO_REUSEADDR, "\x01", 1 ) == 0 );

	// Choose asynchronous, non-blocking reading and writing on our new socket
	u_long dwValue = 1;
	ioctlsocket( m_hSocket, FIONBIO, &dwValue );

	// If the OutHost string in connection settings has an IP address written in it
	if ( Settings.Connection.OutHost.length() )
	{
		// Read the text and copy the IP address and port into a new local MFC SOCKADDR_IN structure called pOutgoing
		SOCKADDR_IN pOutgoing;
		Network.Resolve( Settings.Connection.OutHost.c_str(), 0, &pOutgoing );

		// S_addr is the IP address as a single long number, if it's not zero
		if ( pOutgoing.sin_addr.S_un.S_addr )
		{
			// Call bind in Windows Sockets to associate the local address with the socket
			bind(
				m_hSocket,				// Our socket
				(SOCKADDR*)&pOutgoing,	// The IP address this computer appears to have on the Internet (do)
				sizeof(SOCKADDR_IN) );	// Tell bind how many bytes it can read at the pointer
		}
	}

	DestroyBuffers();

	// Try to connect to the remote computer
	if ( WSAConnect(
		m_hSocket,					// Our socket
		(SOCKADDR*)&m_pHost,		// The remote IP address and port number
		sizeof(SOCKADDR_IN),		// How many bytes the function can read
		NULL, NULL, NULL, NULL ) )	// No advanced features
	{
		// If no error occurs, WSAConnect returns 0, so if we're here an error happened
		int32_t nError = WSAGetLastError(); // Get the last Windows Sockets error number

		// An error of "would block" is normal because connections can't be made instantly and this is a non-blocking socket
		if ( nError != WSAEWOULDBLOCK )
		{
			CNetwork::CloseSocket( m_hSocket, true );

			return FALSE;
		}
	}

	CreateBuffers();

	// Record that we initiated this connection, and when it happened
	m_bInitiated	= TRUE;
	m_tConnected	= uv_hrtime();

	// Record one more outgoing connection in the statistics

	// The connection was successfully attempted
	return TRUE;
}

BOOL CConnection::ConnectTo(const IN6_ADDR* pAddress, uint16_t nPort)
{
	if ( IsValid() )
		return FALSE;

	// Make sure we have an address and a nonzero port number
	if ( pAddress == NULL || nPort == 0 )
		return FALSE;

	// The IN_ADDR structure we just got passed isn't the same as the one already stored in this object
	if ( pAddress != &m_pHostIPv6.sin6_addr )
	{
		// Zero the memory of the entire SOCKADDR_IN structure m_pHost, and then copy in the sin_addr part
		ZeroMemory( &m_pHostIPv6, sizeof(m_pHostIPv6) );
		m_pHostIPv6.sin6_addr = *pAddress;
	}

	// Fill in more parts of the m_pHost structure
	m_pHostIPv6.sin6_family	= AF_INET6;							// AF_INET6 means just normal IPv6
	m_pHostIPv6.sin6_port	= htons( nPort );					// Copy the port number into the m_pHost structure
	m_sAddress			= IPv6ToString( &m_pHostIPv6.sin6_addr );	// Save the IP address as a string of text

	// Create a socket and store it in m_hSocket
	m_hSocket = socket( AF_INET6, SOCK_STREAM, IPPROTO_TCP );
	if ( ! IsValid() )	// Now, make sure it has been created
	{
		wprintf( L"Failed to create socket. (1st Try)\n" );
		// Second attempt
		m_hSocket = socket( AF_INET6, SOCK_STREAM, IPPROTO_TCP );
		if ( ! IsValid() )
		{
			wprintf( L"Failed to create socket. (2nd Try)\n" );
			return FALSE;
		}
	}

	// Disables the Nagle algorithm for send coalescing

	// Allows the socket to be bound to an address that is already in use
	VERIFY( setsockopt( m_hSocket, SOL_SOCKET, SO_REUSEADDR, "\x01", 1 ) == 0 );

	// Choose asynchronous, non-blocking reading and writing on our new socket
	u_long dwValue = 1;
	ioctlsocket( m_hSocket, FIONBIO, &dwValue );

	DestroyBuffers();

	// Try to connect to the remote computer
	if ( WSAConnect(
		m_hSocket,					// Our socket
		(SOCKADDR*)&m_pHostIPv6,		// The remote IP address and port number
		sizeof(SOCKADDR_IN6),		// How many bytes the function can read
		NULL, NULL, NULL, NULL ) )	// No advanced features
	{
		// If no error occurs, WSAConnect returns 0, so if we're here an error happened
		int32_t nError = WSAGetLastError(); // Get the last Windows Sockets error number

		// An error of "would block" is normal because connections can't be made instantly and this is a non-blocking socket
		if ( nError != WSAEWOULDBLOCK )
		{
			CNetwork::CloseSocket( m_hSocket, true );

			return FALSE;
		}
	}

	CreateBuffers();

	// Record that we initiated this connection, and when it happened
	m_bInitiated	= TRUE;
	m_tConnected	= uv_hrtime();

	// Record one more outgoing connection in the statistics

	// The connection was successfully attempted
	return TRUE;
}

BOOL CConnection::SSLConnectTo(const IN_ADDR* pAddress, uint16_t nPort)
{
	// Make sure the socket isn't already connected somehow
	if (IsValid())
		return FALSE;

	// Make sure we have an address and a nonzero port number
	if (pAddress == NULL || nPort == 0)
		return FALSE;

	// S_un.S_addr is the IP as a single unsigned 4-byte long
	if (pAddress->S_un.S_addr == 0)
		return FALSE;

	// The IP address is in the security list of government and corporate addresses we want to avoid
	if (Security.IsDenied(pAddress))
	{
		// Report that we aren't connecting to this IP address and return false
		wprintf( L"Security manager barred a connection to %s.\n", WideFromAscii( inet_ntoa( *pAddress ) ).c_str() );
		return FALSE;
	}

	// The IN_ADDR structure we just got passed isn't the same as the one already stored in this object
	if (pAddress != &m_pHost.sin_addr)
	{
		// Zero the memory of the entire SOCKADDR_IN structure m_pHost, and then copy in the sin_addr part
		ZeroMemory(&m_pHost, sizeof(m_pHost));
		m_pHost.sin_addr = *pAddress;
	}

	// Fill in more parts of the m_pHost structure
	m_pHost.sin_family = AF_INET;							// PF_INET means just normal IPv4, not IPv6 yet
	m_pHost.sin_port = htons(nPort);					// Copy the port number into the m_pHost structure
	m_sAddress = WideFromAscii(inet_ntoa(m_pHost.sin_addr));	// Save the IP address as a string of text


	// Create a socket and store it in m_hSocket
	m_hSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (!IsValid())	// Now, make sure it has been created
	{
		wprintf( L"Failed to create socket. (1st Try)\n" );
		// Second attempt
		m_hSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (!IsValid())
		{
			wprintf( L"Failed to create socket. (2nd Try)\n" );
			return FALSE;
		}
	}

	// Disables the Nagle algorithm for send coalescing

	// Allows the socket to be bound to an address that is already in use

	// Choose asynchronous, non-blocking reading and writing on our new socket
	//DWORD dwValue = 1;

	// If the OutHost string in connection settings has an IP address written in it
	if (Settings.Connection.OutHost.length())
	{
		// Read the text and copy the IP address and port into a new local MFC SOCKADDR_IN structure called pOutgoing
		SOCKADDR_IN pOutgoing;
		Network.Resolve(Settings.Connection.OutHost.c_str(), 0, &pOutgoing);

		// S_addr is the IP address as a single long number, if it's not zero
		if (pOutgoing.sin_addr.S_un.S_addr)
		{
			// Call bind in Windows Sockets to associate the local address with the socket
			bind(
				m_hSocket,				// Our socket
				(SOCKADDR*)&pOutgoing,	// The IP address this computer appears to have on the Internet (do)
				sizeof(SOCKADDR_IN));	// Tell bind how many bytes it can read at the pointer
		}
	}

	DestroyBuffers();

	// Try to connect to the remote computer
	if (WSAConnect(
		m_hSocket,					// Our socket
		(SOCKADDR*)&m_pHost,		// The remote IP address and port number
		sizeof(SOCKADDR_IN),		// How many bytes the function can read
		NULL, NULL, NULL, NULL))	// No advanced features
	{
		// If no error occurs, WSAConnect returns 0, so if we're here an error happened
		int32_t nError = WSAGetLastError(); // Get the last Windows Sockets error number

		// An error of "would block" is normal because connections can't be made instantly and this is a non-blocking socket
		if (nError != WSAEWOULDBLOCK)
		{
			CNetwork::CloseSocket(m_hSocket, true);

			return FALSE;
		}
	}

	// Perform the native OpenSSL TLS handshake on the connected socket
	if ( ! StartTLS() )
	{
		wprintf( L"SSL_connect failed\n" );
		CNetwork::CloseSocket(m_hSocket, true);
		return FALSE;
	}

	wprintf( L"SSL context created\n" );

	CreateBuffers();

	// Record that we initiated this connection, and when it happened
	m_bInitiated = TRUE;
	m_tConnected = uv_hrtime();

	// Record one more outgoing connection in the statistics

	// The connection was successfully attempted
	return TRUE;
}

BOOL CConnection::PrepareTLS()
{
	if ( ! IsValid() || sslConnection != NULL )
		return FALSE;

	SSL_library_init();
	SSL_load_error_strings();
	SSL_CTX* ctx = SSL_CTX_new( TLS_client_method() );
	if ( ctx == NULL )
		return FALSE;

	sslConnection = SSL_new( ctx );
	SSL_CTX_free( ctx );
	if ( sslConnection == NULL )
		return FALSE;

	if ( SSL_set_fd( sslConnection, (int32_t)m_hSocket ) != 1 )
	{
		SSL_free( sslConnection );
		sslConnection = NULL;
		return FALSE;
	}

	SSL_set_connect_state( sslConnection );
	m_bTLSHandshaked = FALSE;
	// Both explicit/implicit FTPS control channels and passive FTPS data channels
	// initiate TLS from the client side; let their poll loop drive the handshake
	// once the underlying TCP connection has completed.
	m_bTLSClientStart = TRUE;
	return TRUE;
}

BOOL CConnection::HandshakeTLS()
{
	if ( sslConnection == NULL )
		return FALSE;
	if ( m_bTLSHandshaked )
		return TRUE;

	int nResult = SSL_do_handshake( sslConnection );
	if ( nResult == 1 )
	{
		m_bTLSHandshaked = TRUE;
		return TRUE;
	}

	int nError = SSL_get_error( sslConnection, nResult );
	if ( nError == SSL_ERROR_WANT_READ || nError == SSL_ERROR_WANT_WRITE )
		return TRUE;

	return FALSE;
}

BOOL CConnection::StartTLS()
{
	if ( ! PrepareTLS() )
		return FALSE;

	m_bTLSClientStart = TRUE;
	int nResult = SSL_connect( sslConnection );
	if ( nResult == 1 )
	{
		m_bTLSHandshaked = TRUE;
		return TRUE;
	}

	// Non-blocking sockets routinely return WANT_READ/WANT_WRITE; the libuv
	// poll loop completes the handshake via HandshakeTLS() in OnSSLRead().
	int nError = SSL_get_error( sslConnection, nResult );
	if ( nError == SSL_ERROR_WANT_READ || nError == SSL_ERROR_WANT_WRITE )
		return TRUE;

	wprintf( L"SSL_connect failed (OpenSSL error %d).\n", nError );
		SSL_free( sslConnection );
		sslConnection = NULL;
		m_bTLSHandshaked = FALSE;
		m_bTLSClientStart = FALSE;
		return FALSE;
}

BOOL CConnection::SSLConnectTo(const IN6_ADDR* pAddress, uint16_t nPort)
{
	//TODO: make it ready for IPV6
	if (IsValid())
		return FALSE;

	// Make sure we have an address and a nonzero port number
	if (pAddress == NULL || nPort == 0)
		return FALSE;

	// The IN_ADDR structure we just got passed isn't the same as the one already stored in this object
	if (pAddress != &m_pHostIPv6.sin6_addr)
	{
		// Zero the memory of the entire SOCKADDR_IN structure m_pHost, and then copy in the sin_addr part
		ZeroMemory(&m_pHostIPv6, sizeof(m_pHostIPv6));
		m_pHostIPv6.sin6_addr = *pAddress;
	}

	// Fill in more parts of the m_pHost structure
	m_pHostIPv6.sin6_family = AF_INET6;							// AF_INET6 means just normal IPv6
	m_pHostIPv6.sin6_port = htons(nPort);					// Copy the port number into the m_pHost structure
	m_sAddress = IPv6ToString(&m_pHostIPv6.sin6_addr);	// Save the IP address as a string of text

	// Create a socket and store it in m_hSocket
	m_hSocket = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
	if (!IsValid())	// Now, make sure it has been created
	{
		wprintf( L"Failed to create socket. (1st Try)\n" );
		// Second attempt
		m_hSocket = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
		if (!IsValid())
		{
			wprintf( L"Failed to create socket. (2nd Try)\n" );
			return FALSE;
		}
	}

	// Disables the Nagle algorithm for send coalescing

	// Allows the socket to be bound to an address that is already in use
	VERIFY(setsockopt(m_hSocket, SOL_SOCKET, SO_REUSEADDR, "\x01", 1) == 0);

	// Choose asynchronous, non-blocking reading and writing on our new socket
	u_long dwValue = 1;
	ioctlsocket(m_hSocket, FIONBIO, &dwValue);

	DestroyBuffers();

	// Try to connect to the remote computer
	if (WSAConnect(
		m_hSocket,					// Our socket
		(SOCKADDR*)&m_pHostIPv6,		// The remote IP address and port number
		sizeof(SOCKADDR_IN6),		// How many bytes the function can read
		NULL, NULL, NULL, NULL))	// No advanced features
	{
		// If no error occurs, WSAConnect returns 0, so if we're here an error happened
		int32_t nError = WSAGetLastError(); // Get the last Windows Sockets error number

		// An error of "would block" is normal because connections can't be made instantly and this is a non-blocking socket
		if (nError != WSAEWOULDBLOCK)
		{
			CNetwork::CloseSocket(m_hSocket, true);

			return FALSE;
		}
	}

	CreateBuffers();

	// Record that we initiated this connection, and when it happened
	m_bInitiated = TRUE;
	m_tConnected = uv_hrtime();

	// Record one more outgoing connection in the statistics

	// The connection was successfully attempted
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CConnection accept an incoming connection

// Called when a remote computer wants to connect to us
// When WSAAccept accepted the connection, it created a new socket hSocket for it and wrote the remote IP in pHost
void CConnection::AcceptFrom(SOCKET hSocket, SOCKADDR_IN* pHost)
{
	// Make sure the newly accepted socket is valid
	assert( ! IsValid() );

	// Record the connection information here
	m_hSocket		= hSocket;							// Keep the socket here
	m_pHost			= *pHost;							// Copy the remote IP address into this object
	m_sAddress		= WideFromAscii( inet_ntoa( m_pHost.sin_addr ) );	// Store it as a string also


	// Make new input and output buffer objects
	assert( m_pInput == NULL );
	assert( m_pOutput == NULL );
	CreateBuffers();

	// Facts about the connection
	m_bInitiated	= FALSE;			// We didn't initiate this connection
	m_bConnected	= TRUE;				// We're connected right now
	m_tConnected	= uv_hrtime();	// Record the time this happened

	// Choose asynchronous, non-blocking reading and writing on the new socket
	u_long dwValue = 1;
	ioctlsocket( m_hSocket, FIONBIO, &dwValue );

	// Record one more incoming connection in the statistics
}

void CConnection::AcceptFrom(SOCKET hSocket, SOCKADDR_IN6* pHost)
{
	// Make sure the newly accepted socket is valid
	assert( ! IsValid() );

	// Record the connection information here
	m_hSocket		= hSocket;							// Keep the socket here
	m_pHostIPv6		= *pHost;							// Copy the remote IP address into this object
	m_sAddress		= IPv6ToString( &m_pHostIPv6.sin6_addr );	// Store it as a string also


	// Make new input and output buffer objects
	assert( m_pInput == NULL );
	assert( m_pOutput == NULL );
	CreateBuffers();

	// Facts about the connection
	m_bInitiated	= FALSE;			// We didn't initiate this connection
	m_bConnected	= TRUE;				// We're connected right now
	m_tConnected	= uv_hrtime();	// Record the time this happened

	// Choose asynchronous, non-blocking reading and writing on the new socket
	u_long dwValue = 1;
	ioctlsocket( m_hSocket, FIONBIO, &dwValue );

	// Record one more incoming connection in the statistics
}

//////////////////////////////////////////////////////////////////////
// CConnection close

// Call to close the connection represented by this object
void CConnection::Close(const wchar_t* pszReason)
{
	// Make sure this object exists, and is located entirely within the program's memory space
	assert( this != NULL );
	assert( RazaIsValidAddress( this, sizeof(*this) ) );

	if ( pszReason != NULL )
	{
		if ( wcscmp( pszReason, L"Client %s has a prohibited user agent \"%s\", banning." ) == 0 )
		{
			std::wstring sComment;
			sComment = std::format( L"Client {{}} has a prohibited user agent \"{{}}\", banning.", m_sAddress.c_str(), m_sUserAgent.c_str() );
			Security.Ban( &m_pHost.sin_addr, ban2Hours, FALSE, sComment.c_str() );

			wprintf( L"Client %s has a prohibited user agent \"%s\", banning.\n", m_sAddress.c_str(), m_sUserAgent.c_str() );
		}
		else if ( wcscmp( pszReason, L"Connection to %s rejected (%s)." ) == 0 )
			wprintf( L"Connection to %s rejected (%s).\n", m_sAddress.c_str(), m_sUserAgent.c_str() );
		else
			wprintf( pszReason, m_sAddress.c_str() );
	}

	if ( sslConnection != NULL )
	{
		// SSL_new() holds its own reference to the SSL_CTX, which PrepareTLS()
		// already released; SSL_free() drops that last reference.
		SSL_free( sslConnection );
		sslConnection = NULL;
		m_bTLSHandshaked = FALSE;
		m_bTLSClientStart = FALSE;
	}

	CNetwork::CloseSocket( m_hSocket, false );

	// This connection object isn't connected any longer
	m_bConnected = FALSE;

	if ( m_bAutoDelete )
		delete this;
}

// Close the connection, but not until we've written the buffered outgoing data first
// Takes the reason we're closing the connection, or NULL by default
void CConnection::DelayClose(const wchar_t* pszReason)
{
	assert( pszReason != NULL );

	// Clear input buffer
	{
		CQuickLock oInputLock( *m_pInputSection );
		m_pInput->Clear();
	}

	// Disable incoming data
	shutdown( m_hSocket, SD_RECEIVE );

	if ( ! m_bInitiated )
		// Prolong ban (if any) for income connection
		Security.Complain( &m_pHost.sin_addr );

	m_pszDelayCloseReason = pszReason;

	// Have the connection object write all the outgoing data soon
	QueueRun();
}

//////////////////////////////////////////////////////////////////////
// CConnection run function

// Talk to the other computer, write the output buffer to the socket and read from the socket to the input buffer
// Readiness is supplied by libuv (uv_poll_t / CUVWakeup / CTransfers).
// Return true if this worked, false if we've lost the connection
BOOL CConnection::DoRun()
{
	if ( ! IsValid() )
		return OnRun();

	// Non-blocking connect: neither SO_ERROR (0 while pending) nor getpeername()
	// (may return the peer address early on Windows) proves completion. select()
	// for write readiness is the reliable cross-platform signal, followed by SO_ERROR.
	if ( ! m_bConnected )
	{
		fd_set writefds = {};
		FD_SET( m_hSocket, &writefds );
		const timeval tvZero = { 0, 0 };
		const int nReady = select( 0, NULL, &writefds, NULL, &tvZero );
		if ( nReady == 0 )
			return TRUE;	// Still connecting

		int nErr = 0;
		int nLen = sizeof( nErr );
		if ( nReady < 0 || getsockopt( m_hSocket, SOL_SOCKET, SO_ERROR, (char*)&nErr, &nLen ) != 0 || nErr != 0 )
		{
			OnDropped();
			return FALSE;
		}

		m_bConnected = TRUE;
		m_tConnected = m_mInput.tLast = m_mOutput.tLast = uv_hrtime();
		Network.AcquireLocalAddress( m_hSocket );

		if ( ! OnConnected() )
			return FALSE;
	}

	m_nQueuedRun = 1;

	if ( ! OnWrite() )
		return FALSE;

	m_bPeerClosed = FALSE;
	if ( ! OnRead() )
		return FALSE;

	if ( m_bPeerClosed )
	{
		m_mInput.pLimit = NULL;
		OnDropped();
		return FALSE;
	}

	if ( ! OnRun() )
		return FALSE;

	if ( m_nQueuedRun == 2 && ! OnWrite() )
		return FALSE;

	m_nQueuedRun = 0;
	return TRUE;
}

// Call OnWrite if DoRun has just succeeded (do)
void CConnection::QueueRun()
{
	// If the queued run state is 1 or 2, make it 2, if it's 0, call OnWrite now (do)
	if ( m_nQueuedRun )
		m_nQueuedRun = 2;	// The queued run state is not 0, make it 2 and do nothing else here
	else
		OnWrite();			// The queued run state is 0, do a write (do)
}

//////////////////////////////////////////////////////////////////////
// CConnection socket event handlers

// Objects that inherit from CConnection have OnConnected methods that do things, unlike this one
BOOL CConnection::OnConnected()
{
	// Just return true
	return TRUE;
}

// Objects that inherit from CConnection have OnDropped methods that do things, unlike this one
void CConnection::OnDropped()
{
	// Do nothing
}

// Objects that inherit from CConnection have OnRun methods that do things, unlike this one
BOOL CConnection::OnRun()
{
	if ( m_pszDelayCloseReason )
	{
		CLockedBuffer pOutputLocked( GetOutput() );

		// If there is nothing to send
		if ( pOutputLocked->m_nLength == 0 )
		{
			Close( m_pszDelayCloseReason );
			return FALSE;
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CConnection read event handler

// Read data waiting in the socket into the input buffer
// Non-blocking sockets return WSAEWOULDBLOCK while waiting for I/O; any other
// error means the connection is dead and must be closed, otherwise Windows
// libuv keeps reporting AFD_POLL_DISCONNECT / AFD_POLL_SEND and spins the loop.
static bool IsFatalSocketError( int nError )
{
	return nError != WSAEWOULDBLOCK && nError != WSAEINTR &&
		nError != WSAEINPROGRESS && nError != WSAENOBUFS;
}

BOOL CConnection::OnRead()
{
	if ( sslConnection != NULL )
		return OnSSLRead();

	int nFatalError = 0;
	CQuickLock oInputLock( *m_pInputSection );

	// Make sure the socket is valid
	if ( ! IsValid() )
		return FALSE;

	if ( m_pszDelayCloseReason )
		return TRUE;

	uint64_t tNow		= uv_hrtime();	// The time right now
	uint32_t nLimit	= ~0ul;				// Make the limit huge

	// If we need to worry about throttling bandwidth, calculate nLimit, the number of bytes we are allowed to read now
	if ( m_mInput.pLimit							// If there is a limit
		&& *m_mInput.pLimit							// And that limit isn't 0
		&& Settings.Live.BandwidthScale <= 100 )	// And the bandwidth scale isn't at MAX
	{
		// Work out what the bandwidth limit is
		nLimit = m_mInput.CalculateLimit( tNow );
	}

	nLimit = std::min( nLimit, (uint32_t)INT_MAX );

	// Start the total at 0
	uint32_t nTotal = 0ul;

	// Read bytes from the socket until the limit has run out
	while ( nLimit )
	{
		// Limit nLength to the free buffer space or the maximum size of an int
		uint32_t nLength = m_pInput->GetBufferFree();

		if ( nLength )
			// Limit nLength to the speed limit
			nLength = std::min( nLimit, nLength );
		else
			// Limit nLength to the maximum receive size
			nLength = std::min( nLimit, uint32_t( 16384 ) );	// Receive up to 16KB blocks from the socket

		// Exit loop if the buffer isn't big enough to hold the data
		if ( ! m_pInput->EnsureBuffer( nLength ) )
			break;

		// Read the bytes from the socket and record how many are actually read
		int32_t nRead = CNetwork::Recv( m_hSocket, (char*)m_pInput->GetDataEnd(), (int32_t)nLength );

		// Zero means the peer performed an orderly shutdown
		if ( nRead == 0 )
		{
			m_bPeerClosed = TRUE;
			break;
		}

		// Exit loop if an error occurs
		if ( nRead < 0 )
		{
			const int nError = WSAGetLastError();
			if ( IsFatalSocketError( nError ) ) nFatalError = nError;
			break;
		}

		m_pInput->m_nLength	+= nRead;	// Add to the buffer size
		nTotal				+= nRead;	// Add to the total
		nLimit				-= nRead;	// Adjust the limit
	}

	// If some bytes were read, add # bytes to bandwidth meter
	if ( nTotal ) m_mInput.Add( nTotal, tNow );

	// Fatal socket error: the caller closes the connection on DoRun() failure.
	return ( nFatalError == 0 );
}

BOOL CConnection::OnSSLRead()
{
	CQuickLock oInputLock(*m_pInputSection);

	// Make sure the socket is valid
	if (!IsValid())
		return FALSE;

	if (m_pszDelayCloseReason)
		return TRUE;

	if ( ! HandshakeTLS() )
		return FALSE;
	if ( ! m_bTLSHandshaked )
		return TRUE;

	uint64_t tNow = uv_hrtime();	// The time right now
	uint32_t nLimit = ~0ul;				// Make the limit huge

	// If we need to worry about throttling bandwidth, calculate nLimit, the number of bytes we are allowed to read now
	if (m_mInput.pLimit							// If there is a limit
		&& *m_mInput.pLimit							// And that limit isn't 0
		&& Settings.Live.BandwidthScale <= 100)	// And the bandwidth scale isn't at MAX
	{
		// Work out what the bandwidth limit is
		nLimit = m_mInput.CalculateLimit(tNow);
	}

	nLimit = std::min(nLimit, (uint32_t)INT_MAX);

	// Start the total at 0
	uint32_t nTotal = 0ul;

	// Read bytes from the socket until the limit has run out
	while (nLimit)
	{
		// Limit nLength to the free buffer space or the maximum size of an int
		uint32_t nLength = m_pInput->GetBufferFree();

		if (nLength)
			// Limit nLength to the speed limit
			nLength = std::min(nLimit, nLength);
		else
			// Limit nLength to the maximum receive size
			nLength = std::min( nLimit, uint32_t( 16384 ) );	// Receive up to 16KB blocks from the socket

		// Exit loop if the buffer isn't big enough to hold the data
		if (!m_pInput->EnsureBuffer(nLength))
			break;

		// Read the bytes from the socket and record how many are actually read
		int32_t nRead = CNetwork::SSLRecv(sslConnection, (char*)m_pInput->GetDataEnd(), (int32_t)nLength);

		// Exit loop if nothing is left or an error occurs
		if (nRead <= 0)
		{
			int nSSLError = SSL_get_error( sslConnection, nRead );
			if ( nSSLError == SSL_ERROR_ZERO_RETURN )
				m_bPeerClosed = TRUE;
			break;
		}

		m_pInput->m_nLength += nRead;	// Add to the buffer size
		nTotal += nRead;	// Add to the total
		nLimit -= nRead;	// Adjust the limit
	}


	// If some bytes were read, add # bytes to bandwidth meter
	if (nTotal) m_mInput.Add(nTotal, tNow);

	// Report success
	return TRUE;
}


//////////////////////////////////////////////////////////////////////
// CConnection write event handler

// Call to send the contents of the output buffer to the remote computer
BOOL CConnection::OnWrite()
{
	if ( sslConnection != NULL )
		return OnSSLWrite();

	int nFatalError = 0;
	CQuickLock oOutputLock( *m_pOutputSection );

	// Make sure the socket is valid
	if ( ! IsValid() )
		return FALSE;

	// If there is nothing to send, we succeed without doing anything
	if ( m_pOutput->m_nLength == 0 )
		return TRUE;

	uint64_t tNow		= uv_hrtime();	// The time right now
	uint32_t nLimit	= ~0ul;				// Make the limit huge

	// If we need to worry about throttling bandwidth, calculate nLimit, the number of bytes we are allowed to write now
	if ( m_mOutput.pLimit							// If there is a limit
		&& *m_mOutput.pLimit						// And that limit isn't 0
		&& Settings.Live.BandwidthScale <= 100 )	// And the bandwidth scale isn't at MAX
	{
		// Work out what the bandwidth limit is
		nLimit = m_mOutput.CalculateLimit( tNow, Settings.Uploads.ThrottleMode == 0 );
	}

	nLimit = std::min( std::min( nLimit, m_pOutput->GetCount() ), (uint32_t)INT_MAX );

	// Point to the data to write
	const uint8_t* pData = m_pOutput->GetData();

	// Start the total at 0
	uint32_t nTotal = 0ul;

	// Write bytes to the socket until our limit has run out
	while ( nLimit )
	{
		// Send the bytes to the socket and record how many are actually sent
		int32_t nSend = CNetwork::Send( m_hSocket, (const char*)pData, (int32_t)nLimit );

		// Exit loop if nothing is left or an error occurs
		if ( nSend <= 0 )
		{
			if ( nSend < 0 )
			{
				const int nError = WSAGetLastError();
				if ( IsFatalSocketError( nError ) ) nFatalError = nError;
			}
			break;
		}

		pData	+= nSend;	// Move forward past the sent data
		nTotal	+= nSend;	// Add to the total
		nLimit	-= nSend;	// Adjust the limit
	}

	// Remove sent bytes from the buffer
	m_pOutput->Remove( nTotal );

	// If some bytes were sent, add # bytes to bandwidth meter
	if ( nTotal ) m_mOutput.Add( nTotal, tNow );

	// Fatal socket error: the caller closes the connection on DoRun() failure.
	return ( nFatalError == 0 );
}

BOOL CConnection::OnSSLWrite()
{
	CQuickLock oOutputLock(*m_pOutputSection);

	// Make sure the socket is valid
	if (!IsValid())
		return FALSE;

	// A passive FTPS data channel does not write until its TLS handshake completes;
	// a client-initiated TLS channel (HTTPS / implicit FTPS) advances the handshake here.
	if ( sslConnection != NULL && ! m_bTLSHandshaked )
	{
		if ( ! m_bTLSClientStart )
			return TRUE;
		return HandshakeTLS();
	}

	// If there is nothing to send, we succeed without doing anything
	if (m_pOutput->m_nLength == 0)
		return TRUE;

	uint64_t tNow = uv_hrtime();	// The time right now
	uint32_t nLimit = ~0ul;				// Make the limit huge

	// If we need to worry about throttling bandwidth, calculate nLimit, the number of bytes we are allowed to write now
	if (m_mOutput.pLimit							// If there is a limit
		&& *m_mOutput.pLimit						// And that limit isn't 0
		&& Settings.Live.BandwidthScale <= 100)	// And the bandwidth scale isn't at MAX
	{
		// Work out what the bandwidth limit is
		nLimit = m_mOutput.CalculateLimit(tNow, Settings.Uploads.ThrottleMode == 0);
	}

	nLimit = std::min(std::min(nLimit, m_pOutput->GetCount()), (uint32_t)INT_MAX);

	// Point to the data to write
	const uint8_t* pData = m_pOutput->GetData();

	// Start the total at 0
	uint32_t nTotal = 0ul;

	// Write bytes to the socket until our limit has run out
	while (nLimit)
	{
		// Send the bytes to the socket and record how many are actually sent
		int32_t nSend = CNetwork::SSLSend(sslConnection, (const char*)pData, (int32_t)nLimit);

		// Exit loop if nothing is left or an error occurs
		if (nSend <= 0)
			break;

		pData += nSend;	// Move forward past the sent data
		nTotal += nSend;	// Add to the total
		nLimit -= nSend;	// Adjust the limit
	}

	// Remove sent bytes from the buffer
	m_pOutput->Remove(nTotal);


	// If some bytes were sent, add # bytes to bandwidth meter
	if (nTotal) m_mOutput.Add(nTotal, tNow);

	// Report success
	return TRUE;
}


//////////////////////////////////////////////////////////////////////
// CConnection measure

// Calculate the input and output speeds for this connection
void CConnection::Measure()
{
	// Time period for bytes
	uint64_t tCutoff = uv_hrtime() - METER_PERIOD;
	
	// Calculate Input and Output seperately
	m_mInput.nMeasure  = m_mInput.CalculateUsage( tCutoff )  / ( METER_PERIOD / METER_SECOND );
	m_mOutput.nMeasure = m_mOutput.CalculateUsage( tCutoff ) / ( METER_PERIOD / METER_SECOND );
}

// Calculate the input speed for this connection
void CConnection::MeasureIn()
{
	// Time period for bytes
	uint64_t tCutoff = uv_hrtime() - METER_PERIOD;
	
	// Calculate input speed
	m_mInput.nMeasure  = m_mInput.CalculateUsage( tCutoff )  / ( METER_PERIOD / METER_SECOND );
}

// Calculate the output speed for this connection
void CConnection::MeasureOut()
{
	// Time period for bytes
	uint64_t tCutoff = uv_hrtime() - METER_PERIOD;
	
	// Calculate output speed
	m_mOutput.nMeasure = m_mOutput.CalculateUsage( tCutoff ) / ( METER_PERIOD / METER_SECOND );
}

//////////////////////////////////////////////////////////////////////
// CConnection HTML header reading

// Remove the headers from the input buffer, handing each to OnHeaderLine
BOOL CConnection::ReadHeaders()
{
	std::wstring strLine;
	while ( Read( strLine ) ) // ReadLine will return false when there are no more lines
	{
		// If the line is more than 256 KB, change it to the line too long error code 
		if ( strLine.length() > 256 * 1024 ) strLine = L"#LINE_TOO_LONG#";

		// Find the first colon in the line
		int32_t nPos = strLine.find(  L":"  );

		// The line is empty, it's just a \n character
		if ( strLine.empty() )
		{
			// Empty the last header member variable (do)
			m_sLastHeader.clear();

			// Call the OnHeadersComplete method for the most advanced class that inherits from CConnection
			return OnHeadersComplete();
		} // The line starts with a space
		else if ( iswspace( strLine[  0  ] ) ) // Get the first character in the string, and see if its a space
		{
			// The last header has length
			if ( m_sLastHeader.length() )
			{
				// Trim the spaces from both ends of the line, and see if it still has length
				strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
				strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
				if ( strLine.length() > 0 )
				{
					// Give OnHeaderLine the last header and this line
					if ( !OnHeaderLine( m_sLastHeader, strLine ) )
						return FALSE;
				}
			}

		} // The colon is at a distance greater than 1 and less than 64
		else if ( nPos > 1 && nPos < 64 ) // ":a" is 0 and "a:a" is 1, but "aa:a" is greater than 1
		{
			// The line is like "header:value", copy out both parts
			std::wstring strHeader	= strLine.substr( 0,  nPos  );
			std::wstring strValue	= strLine.substr( std::min( size_t(  nPos + 1  ), strLine.size() ) );
			m_sLastHeader = strHeader;

			// Trim spaces from both ends of the value, and see if it still has length
			strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) );
			strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );

			// Give OnHeaderLine this last header, and its value
			if ( !OnHeaderLine( strHeader, strValue ) )
				return FALSE;
		}
	}

	// Send the contents of the output buffer to the remote computer
	OnWrite();
	return TRUE;
}

// Takes a header and its value
// Reads and processes popular Gnutella headers
// Returns true to have ReadHeaders keep going
BOOL CConnection::OnHeaderLine(std::wstring& strHeader, std::wstring& strValue)
{
	wprintf( L"%s >> %s: %s\n", m_sAddress.c_str(), strHeader.c_str(), strValue.c_str() );

	// It's the user agent header
	if ( _wcsicmp( strHeader.c_str(), L"User-Agent" ) == 0 )
	{
		// Copy the value into the user agent member string
		m_sUserAgent = strValue; // This tells what software the remote computer is running
		m_bClientExtended = VendorCache.IsExtended( m_sUserAgent.c_str() );

	} // It's the remote IP header
	else if ( _wcsicmp( strHeader.c_str(), L"Remote-IP" ) == 0
			  || _wcsicmp( strHeader.c_str(), L"Host" ) == 0 )
	{
		// Add this address to our record of them
		Network.AcquireLocalAddress( strValue.c_str(), 0, &m_pHost.sin_addr, &m_pHostIPv6.sin6_addr );
	
	} // It's the x my address, listen IP, or node header, like "X-My-Address: 10.254.0.16:6349"
	else if (  _wcsicmp( strHeader.c_str(), L"X-My-Address" ) == 0
			|| _wcsicmp( strHeader.c_str(), L"Listen-IP" ) == 0
			|| _wcsicmp( strHeader.c_str(), L"X-Node" ) == 0
			|| _wcsicmp( strHeader.c_str(), L"Node" ) == 0 )
	{
		// Find another colon in the value
		int32_t nColon = strValue.find(  L"]:"  );
		if ( nColon > 0 )
			nColon++;
		else
			nColon = strValue.find(  ':'  );

		// If the remote computer first contacted us and the colon is there but not first
		if ( ! m_bInitiated && nColon > 0 )
		{
			// Read the number after the colon into nPort
			int32_t nPort = protocolPorts[ PROTOCOL_G2 ];
			if ( swscanf_s( strValue.substr( std::min( size_t(  nColon + 1  ), strValue.size() ) ).c_str(), L"%d", &nPort ) == 1 // Make sure 1 number was found
				&& nPort != 0 ) // Make sure the found number isn't 0
			{
				// Save the found port number in m_pHost
				m_pHost.sin_port = htons( u_short( nPort ) ); // Convert Windows little endian to big for the Internet with htons
			}
		}
	}
	else if ( _wcsicmp( strHeader.c_str(), L"Accept" ) == 0 )
	{
		if ( StrIStr( strValue.c_str(), L"application/x-gnutella-packets" ) &&
			m_nProtocol != PROTOCOL_G2 )
			m_nProtocol = PROTOCOL_G1;
		if ( StrIStr( strValue.c_str(), L"application/x-gnutella2" ) ||
			 StrIStr( strValue.c_str(), L"application/x-shareaza" ) )
			m_nProtocol = PROTOCOL_G2;
	}

	// Have ReadHeaders keep going
	return TRUE;
}

// Classes that inherit from CConnection override this virtual method, adding code specific to them
// Returns true
BOOL CConnection::OnHeadersComplete()
{
	// Just return true, it's CShakeNeighbour::OnHeadersComplete() that usually gets called instead of this method
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CConnection header output helpers

// Compose text like "Listen-IP: 1.2.3.4:5" and prints it into the output buffer
// Returns true if we are listening on a port and the header was sent, false otherwise
BOOL CConnection::SendMyAddress()
{
	// Only do something if we are listening on a port
	if ( Network.IsListening() )
	{
		// Compose header text
		std::wstring strHeader;
		
		if ( IsIPv6Host() )
		{
			strHeader = std::format( L"Listen-IP: {}\r\n", 								// Make it like "Listen-IP: [FFFF:FFFF:FFFF:FFFF:FFFF:FFFF:FFFF:FFFF]:6346\r\n"
				HostToString( &Network.m_pHostIPv6 ).c_str()  );
			
			// Print the line into the bottom of the output buffer
			Write( strHeader ); // It will be sent to the remote computer on the next write
		}
		else
		{
			strHeader = std::format( L"Listen-IP: {}:{}\r\n", 								// Make it like "Listen-IP: 67.176.34.172:6346\r\n"
				WideFromAscii( inet_ntoa( Network.GetMyAddressFor( &m_pHost.sin_addr ) ) ).c_str(), 	// Insert the IP address like "67.176.34.172"
				htons( Network.m_pHost.sin_port )  );						// Our port number in big endian

			// Print the line into the bottom of the output buffer
			Write( strHeader ); // It will be sent to the remote computer on the next write
		}
		// Report that we are listening on a port, and the header is sent
		return TRUE;
	}

	// We're not even listening on a port
	return FALSE;
}

void CConnection::SendHTML(UINT nResourceID)
{
	std::wstring strResponse;
	std::wstring strBody = LoadRichHTML( nResourceID, strResponse );

	if ( strResponse.empty() )
		Write( _P("HTTP/1.1 200 OK\r\n") );
	else
		Write( L"HTTP/1.1 " + strResponse );

	if ( nResourceID == IDR_HTML_BUSY )
		Write( _P("Retry-After: 30\r\n") );

	Write( _P("Content-Type: text/html\r\n") );

	std::string strBodyUTF8 = UTF8Encode( strBody );

	std::wstring strLength;
	strLength = std::format( L"Content-Length: {}\r\n\r\n",  strBodyUTF8.length()  );
	Write( strLength );

	LogOutgoing();

	Write( strBodyUTF8.c_str(), strBodyUTF8.length() );
}

//////////////////////////////////////////////////////////////////////
// TCPBandwidthMeter Utility routines

// Calculate the number of bytes available for use
uint32_t CConnection::TCPBandwidthMeter::CalculateLimit( uint64_t tNow, bool bMaxMode ) const
{
	uint64_t tCutoff = tNow - METER_SECOND;			// Time period for bytes
	if ( bMaxMode ) tCutoff += METER_MINIMUM;		// Adjust time period for Max mode
	uint32_t nData = CalculateUsage( tCutoff, true );	// #bytes in the time period

	// nLimit is the speed limit (bytes/second)
	uint32_t nLimit = *pLimit;						// Get the speed limit
	if ( Settings.Live.BandwidthScale < 100 )	// The scale is turned down and we should use it
	{
		// Adjust limit based on the scale percentage
		nLimit = nLimit * Settings.Live.BandwidthScale / 100;
	}

	// nLimit - nData is the number of bytes still available for this time period
	// Set nData to this, or 0 if we're over the limit
	nData >= nLimit ? nData = 0 : nData = nLimit - nData;

	// Is this running in max mode
	if ( bMaxMode )
	{
		// Adjust limit for the time elapsed since last time
		nLimit = (uint32_t)( (uint64_t)nLimit * ( tNow - tLastLimit ) / 1000000000ull );

		// nData = speed limit in bytes per second - bytes we read in the last second
		// nLimit = speed limit in bytes per second * elapsed time
		// return the smaller of the two
		nLimit = std::min( nLimit, nData );
	}
	else
	{
		// Set limit to the number of bytes still available for this time period
		nLimit = nData;
	}
	tLastLimit = tNow;	// The time of this limit calculation
	return nLimit;		// Return the new limit
}

// Count the #bytes used for a given time period ( optimal for time periods more than METER_LENGTH / 2 )
uint32_t CConnection::TCPBandwidthMeter::CalculateUsage( uint64_t tTime ) const
{
	// Exit early if the last slot used is older than the time limit
	if ( tLastSlot <= tTime ) return 0;

	// Loop across the times and histories stored
	uint32_t nData = 0;	// #bytes in the time period
	uint32_t slot = 0;		// Start at the first slot
	
	// Find the first reading in the time limit
	while ( slot <= nPosition && pTimes[ slot ] <= tTime ) slot++;

	// Add history up to the latest reading
	while ( slot <= nPosition ) nData += pHistory[ slot++ ];

	// Did we start with a reading inside the time limit
	if ( pTimes[ 0 ] > tTime )
	{
		// Find the next reading in the time limit
		while ( slot < METER_LENGTH && pTimes[ slot ] <= tTime ) slot++;

		// Add history up to the end of the meter
		while ( slot < METER_LENGTH ) nData += pHistory[ slot++ ];
	}
	
	// return the #bytes in time period
	return nData;
}

// Count the #bytes used for a given time period ( optimal for time periods less than METER_LENGTH / 2 )
uint32_t CConnection::TCPBandwidthMeter::CalculateUsage( uint64_t tTime, bool /*bShortPeriod*/ ) const
{
	// Exit early if the last slot used is older than the time limit
	if ( tLastSlot <= tTime ) return 0;

	// Loop across the times and histories stored
	// Granularity is 1/10th ( METER_MINIMUM ) of a second, so at the most we only
	// need to read 12 ( METER_MINIMUM / METER_SECOND + 2 )records instead of all of them
	uint32_t nData = 0;			// #bytes in the time period
	uint32_t slot = METER_LENGTH;	// Start at the last slot
	while ( slot-- )
	{
		if ( pTimes[ slot ] > tTime )	// Is this within the time period
			nData += pHistory[ slot ];	//   It was, add it to #bytes
		else if ( slot > nPosition )	// It wasn't, did we start with the latest reading
			slot = nPosition + 1;		//   We didn't, jump to our latest reading and continue
		else
			break;						//   We did, no need to check the rest
	}

	// return the #bytes in time period
	return nData;
}

// Add #bytes to history
void CConnection::TCPBandwidthMeter::Add( const uint32_t nBytes, const uint64_t tNow )
{
	if ( tNow - tLastSlot < METER_MINIMUM )
	{
		// Less than the minimum time interval
		// Use the same place in the array as before
		pHistory[ nPosition ] += nBytes;
	}
	else
	{
		// More than the minimum time interval
		// Store the time and total in a new array slot
		nPosition = ( nPosition + 1 ) % METER_LENGTH;	// Move to the next position in the array
		pTimes	[ nPosition ]	= tNow;					// Record the new time
		pHistory[ nPosition ]	= nBytes;				// Store the #bytes next to it
		tLastSlot = tNow;								// We just wrote some history information
	}
	nTotal += nBytes;	// Add the #bytes to the total
	tLast = tNow;		// The time of this add
}
