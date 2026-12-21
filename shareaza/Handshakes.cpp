#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Handshakes.h"
#include "Connection.h"
#include "Handshake.h"
#include "Network.h"
#include "Security.h"
#include "Datagrams.h"
#include "DiscoveryServices.h"
#include "Transfers.h"
#include "Uploads.h"

CHandshakes Handshakes;

//////////////////////////////////////////////////////////////////////
// CHandshakes construction

CHandshakes::CHandshakes() :
	m_nStableCount( 0 ),
	m_tStableTime( 0 ),
	m_hSocket( INVALID_SOCKET ),
	m_hSocketIPv6( INVALID_SOCKET )
{
}

CHandshakes::~CHandshakes()
{
	// Make sure it set the socket to invalid, and the thread to null
	assert( ! IsValid() );
	assert( m_pList.size() == 0 );
}

//////////////////////////////////////////////////////////////////////
// CHandshakes listen

// Use the socket in the CHandshakes object to listen for remote computers who want to connect to us
// Returns true if we're listening, false if it didn't work
BOOL CHandshakes::Listen()
{
	if ( IsValid() )
		return TRUE;

	// Make sure only one thread can execute the code of this method at a time
	CRazaSingleLock pLock( &m_pSection, TRUE ); // When the method exits, local pLock will be destructed, and the lock released

	m_hSocket = socket( PF_INET, SOCK_STREAM, IPPROTO_TCP );
	if ( ! IsValid() )	// Now, make sure it has been created
	{
		wprintf( L"Failed to create TCP socket. (1st Try)\n" );
		// Second attempt
		m_hSocket = socket( PF_INET, SOCK_STREAM, IPPROTO_TCP );
		if ( ! IsValid() )
		{
			wprintf( L"Failed to create TCP socket. (2nd Try)\n" );
			return FALSE;
		}
	}

	// Disables the Nagle algorithm for send coalescing
	VERIFY( setsockopt( m_hSocket, IPPROTO_TCP, TCP_NODELAY, "\x01", 1) == 0 );

	// Get our computer's Internet IP address and port number from the network object
	SOCKADDR_IN saHost = Network.m_pHost; // This is the address of our computer as visible to remote computers on the Internet

	// If the program connection settings disallow binding, zero the 4 bytes of the IP address
	if ( ! Settings.Connection.InBind )
		saHost.sin_addr.s_addr = INADDR_ANY; // s_addr is the IP address formatted as a single u_long
	else
	{
		// Set the exclusive address option
		VERIFY( setsockopt( m_hSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, "\x01", 1 ) == 0 );
	}

	// First attempt to bind socket
	if ( bind( m_hSocket, (SOCKADDR*)&saHost, sizeof( saHost ) ) != 0 )
	{
		wprintf( L"Can't bind to %s port %i for incoming connections. Incoming connections will not be supported.\n", WideFromAscii( inet_ntoa( saHost.sin_addr  ) ).c_str(), htons( saHost.sin_port ) );

		if ( saHost.sin_addr.s_addr == INADDR_ANY )
			return FALSE;

		// Second attempt to bind socket
		saHost.sin_addr.s_addr = INADDR_ANY;
		if ( bind( m_hSocket, (SOCKADDR*)&saHost, sizeof( saHost ) ) != 0 )
		{
			wprintf( L"Can't bind to %s port %i for incoming connections. Incoming connections will not be supported.\n", WideFromAscii( inet_ntoa( saHost.sin_addr  ) ).c_str(), htons( saHost.sin_port ) );
			return FALSE;
		}
	}

	// Report that we are now listening on our IP address
	wprintf( L"Accepting incoming TCP connections on %s port %i.\n", WideFromAscii( inet_ntoa( saHost.sin_addr  ) ).c_str(), htons( saHost.sin_port ) );

	// Set it up so that when a remote computer connects to us, the m_pWakeup event is fired
	WSAEventSelect(		// Specify an event object to associate with the specified set of FD_XXX network events
		m_hSocket,		// Our listening socket
		GetWakeupEvent(),		// Our event, an event object member variable
		FD_ACCEPT );	// The network event to trigger this is us accepting a remote computer's connection

	// Have the socket wait, listening for remote computer on the Internet to connect to it
	listen(			// Place a socket in a state in which it is listening for an incoming connection
		m_hSocket,	// Our socket
		256 );		// Maximum length of the queue of pending connections, let 256 computers try to call us at once (do)

	Network.AcquireLocalAddress( m_hSocket );

	ListenIPv6();

	// Create a new thread to run the ThreadStart method, passing it a pointer to this C
	return BeginThread( "Handshakes" );
}

BOOL CHandshakes::ListenIPv6()
{
	m_hSocketIPv6 = socket( PF_INET6, SOCK_STREAM, IPPROTO_TCP );
	
	if ( m_hSocketIPv6 == INVALID_SOCKET )
		return FALSE;

	SOCKADDR_IN6 saHost = { AF_INET6 };
	saHost.sin6_port = Network.m_pHostIPv6.sin6_port = Network.m_pHost.sin_port;
	
	setsockopt( m_hSocketIPv6, IPPROTO_TCP, TCP_NODELAY, "\x01", 1);

	if ( bind( m_hSocketIPv6, (SOCKADDR*)&saHost, sizeof( saHost ) ) != 0 )
		return FALSE;

	wprintf( L"Accepting incoming TCP connections on %s port %i.\n", IPv6ToString( &saHost.sin6_addr ).c_str(), htons( saHost.sin6_port ) );


		// Set it up so that when a remote computer connects to us, the m_pWakeup event is fired
	WSAEventSelect(		// Specify an event object to associate with the specified set of FD_XXX network events
		m_hSocketIPv6,		// Our listening socket
		GetWakeupEvent(),		// Our event, an event object member variable
		FD_ACCEPT );	// The network event to trigger this is us accepting a remote computer's connection

	// Have the socket wait, listening for remote computer on the Internet to connect to it
	listen(			// Place a socket in a state in which it is listening for an incoming connection
		m_hSocketIPv6,	// Our socket
		256 );		// Maximum length of the queue of pending connections, let 256 computers try to call us at once (do)

	Network.AcquireLocalAddress( m_hSocketIPv6, true );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes disconnect

// Closes the socket and kills the thread
void CHandshakes::Disconnect()
{
	CNetwork::CloseSocket( m_hSocket, false );
	CNetwork::CloseSocket( m_hSocketIPv6, false );

	CloseThread();

	// Make sure only one thread can execute the remaining code of this method at a time
	CRazaSingleLock pLock( &m_pSection, TRUE ); // When the method exits, local pLock will be destructed, and the lock released

	// Zero the statistics about how many connections we've received
	m_nStableCount	= 0; // Reset our count of how many connections we've accepted
	m_tStableTime	= 0;

	// Delete all the handshake objects in the list, and the list itself
	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
		delete m_pList.GetNext( pos );	// Delete each handshake object
	m_pList.clear();				// Remove all the pointers
}

//////////////////////////////////////////////////////////////////////
// CHandshakes push connection

// Takes an IP address and port number, and the Gnutella index (do)
// Connects to the remote computer, and makes a CHandshake object about it in m_pList
// Returns true if the connection is made, false if we couldn't connect
BOOL CHandshakes::PushTo(IN_ADDR* pAddress, uint16_t nPort, uint32_t nIndex)
{
	CRazaSingleLock pLock1( &Transfers.m_pSection );
	if ( pLock1.Lock( 250 ) && Uploads.AllowMoreTo( pAddress ) )
	{
		pLock1.Unlock();

		// Make a new CHandshake object, and open a connection to the computer at pAddress and pPort
		if ( CHandshake* pHandshake = new CHandshake() )
		{
			if ( pHandshake->Push( pAddress, nPort, nIndex ) )
			{
				Add( pHandshake );
				return TRUE;
			}

			delete pHandshake;
		}
	}
	else
		wprintf( L"Refusing push request to %s because it has too many upload connections.\n", WideFromAscii( inet_ntoa( *pAddress  ) ).c_str() );

	return FALSE;
}

BOOL CHandshakes::PushTo(IN6_ADDR* pAddress, uint16_t nPort, uint32_t nIndex)
{
	CRazaSingleLock pLock1( &Transfers.m_pSection );
	if ( pLock1.Lock( 250 ) && Uploads.AllowMoreTo( pAddress ) )
	{
		pLock1.Unlock();

		// Make a new CHandshake object, and open a connection to the computer at pAddress and pPort
		if ( CHandshake* pHandshake = new CHandshake() )
		{
			if ( pHandshake->Push( pAddress, nPort, nIndex ) )
			{
				Add( pHandshake );
				return TRUE;
			}

			delete pHandshake;
		}
	}
	else
		wprintf( L"Refusing push request to %s because it has too many upload connections.\n", IPv6ToString( pAddress ).c_str() );

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes connection test

// Takes an IP address
// Searches the list of handshake objects to see if we are connected to it
// Returns true if its in the list, false if we couldn't find it
BOOL CHandshakes::IsConnectedTo(const IN_ADDR* pAddress) const
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		const CHandshake* pHandshake = m_pList.GetNext( pos );

		// If the IP address in the list handshake object matches the one given this method, we've found it
		if ( pHandshake->m_pHost.sin_addr.S_un.S_addr == pAddress->S_un.S_addr )
			return TRUE;
	}

	// We didn't find it
	return FALSE;
}

BOOL CHandshakes::IsConnectedTo(const IN6_ADDR* pAddress) const
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		const CHandshake* pHandshake = m_pList.GetNext( pos );

		// If the IP address in the list handshake object matches the one given this method, we've found it
		if ( IN6_ADDR_EQUAL( &pHandshake->m_pHostIPv6.sin6_addr, pAddress ) )
			return TRUE;
	}

	// We didn't find it
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes list modification

void CHandshakes::Add(CHandshake* pHandshake)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	assert( std::find( m_pList.begin(), m_pList.end(), pHandshake ) == m_pList.end() );
	m_pList.push_back( pHandshake );
}

// Takes a pointer to a handshake object in the list
// Removes the pointer from the list and deletes the object
void CHandshakes::Remove(CHandshake* pHandshake)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	auto it = std::find( m_pList.begin(), m_pList.end(), pHandshake );
	assert( it != m_pList.end() );
	if ( it != m_pList.end() )
		m_pList.erase( it );

	delete pHandshake;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes thread run

// The thread runs this method
// Accept incoming connections from remote computers and figure out what they want
void CHandshakes::OnRun()
{
	// Loop while the socket is valid
	while ( IsThreadEnabled() && IsValid() )
	{
		// Wait for a computer to call us, which fires the wakeup event
		Doze( 1000 );

		// Accept the connection from the remote computer, making a new CHandshake object for it in the list
		while ( AcceptConnection() || AcceptConnectionIPv6() );

		// Send and receive data with each remote computer in the list
		RunHandshakes();

		// If we've listened for and accepted at least one connection, update the discovery services
		RunStableUpdate();
	}
}

//////////////////////////////////////////////////////////////////////
// CHandshakes run the handshake

// Send and receive data with each remote computer in the list
void CHandshakes::RunHandshakes()
{
	// Make sure only one thread can execute the code of this method at a time
	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 250 ) )
		return;

	// Loop through each CHandshake object in the m_pList list of pointers to them
	for ( POSITION posNext = m_pList.GetHeadPosition() ; posNext ; )
	{
		CHandshake* pHandshake = m_pList.GetNext( posNext );

		// Send and receive data write with the remote computer, deleting the handshake object if we loose the connection
		if ( ! pHandshake->DoRun() )
		{
			// Delete the handshake object and remove it from the list
			Remove( pHandshake );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CHandshakes accept a connection

// We're listening on m_hSocket, a remote computer calls us, this method accepts the connection, making a new CHandshake object in the list for it
// Returns true or false if we accepted the connection
BOOL CHandshakes::AcceptConnection()
{
	SOCKADDR_IN pHost = { AF_INET };
	SOCKET hSocket = CNetwork::AcceptSocket( m_hSocket, &pHost, AcceptCheck );
	if ( hSocket == INVALID_SOCKET )
		return FALSE;
	
	// Disables the Nagle algorithm for send coalescing
	setsockopt( hSocket, IPPROTO_TCP, TCP_NODELAY, "\x01", 1 );

	// Allows the socket to be bound to an address that is already in use
	setsockopt( m_hSocket, SOL_SOCKET, SO_REUSEADDR, "\x01", 1 );

	Network.AcquireLocalAddress( hSocket, false, &pHost.sin_addr );

	// We've listened for and accepted one more stable connection
	InterlockedIncrement( (PLONG)&m_nStableCount ); // Use an interlocked function to do this in a thread-safe way

	// Setup the socket so when there is data to read or write, or it closes, the m_pWakeup event happens
	WSAEventSelect(							// Associate the m_pWakeup event with the FD_READ, FD_WRITE, and FD_CLOSE events
		hSocket,							// The local socket we just made when accepting a new connection
		GetWakeupEvent(),					// The handshakes object's wakeup event
		FD_READ | FD_WRITE | FD_CLOSE );	// Make the event happen when the socket is ready to read, write, or has closed

	if ( CHandshake* pHandshake = new CHandshake( hSocket, &pHost ) )
	{
		Add( pHandshake );
		return TRUE;
	}

	return FALSE;
}


BOOL CHandshakes::AcceptConnectionIPv6()
{
	SOCKADDR_IN6 pHost = { AF_INET6 };
	SOCKET hSocket = CNetwork::AcceptSocket( m_hSocketIPv6, &pHost, AcceptCheck );
	if ( hSocket == INVALID_SOCKET )
		return FALSE;

	// Disables the Nagle algorithm for send coalescing
	setsockopt( hSocket, IPPROTO_TCP, TCP_NODELAY, "\x01", 1 );

	
	// We've listened for and accepted one more stable connection
	InterlockedIncrement( (PLONG)&m_nStableCount ); // Use an interlocked function to do this in a thread-safe way

	// Setup the socket so when there is data to read or write, or it closes, the m_pWakeup event happens
	WSAEventSelect(							// Associate the m_pWakeup event with the FD_READ, FD_WRITE, and FD_CLOSE events
		hSocket,							// The local socket we just made when accepting a new connection
		GetWakeupEvent(),					// The handshakes object's wakeup event
		FD_READ | FD_WRITE | FD_CLOSE );	// Make the event happen when the socket is ready to read, write, or has closed
	
	if ( CHandshake* pHandshake = new CHandshake( hSocket, &pHost ) )
	{
		Add( pHandshake );

		SOCKADDR_IN6 pAddress;
		int32_t nSockLen = sizeof( pAddress );

		if ( getsockname( hSocket, (SOCKADDR*)&pAddress, &nSockLen ) != 0 )
			return TRUE;

		Network.AcquireLocalAddress( hSocket, false, NULL, &pHost.sin6_addr );

		return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes inbound connection security check callback

// This is the WSAAccept condition function, that's why it has so many weird parameters
// Makes sure we know the remote IP address, and it's not on the security watch list
// Returns CF_ACCEPT or CF_REJECT to tell WSAAccept what to do
int32_t CALLBACK CHandshakes::AcceptCheck(IN LPWSABUF lpCallerId,
	IN LPWSABUF /*lpCallerData*/, IN OUT LPQOS /*lpSQOS*/, IN OUT LPQOS /*lpGQOS*/,
	IN LPWSABUF /*lpCalleeId*/, IN LPWSABUF /*lpCalleeData*/, OUT GROUP FAR * /*g*/,
	IN DWORD_PTR /*dwCallbackData*/)
{
	// If the address of the remote computer is unknown or too short, reject the connection
	if ( lpCallerId == NULL )                    return CF_REJECT; // WSAAccept didn't get the remote computer's IP and port
	if ( lpCallerId->len < sizeof(SOCKADDR_IN) ) return CF_REJECT; // The IP and port aren't long enough

	// Copy out the IP address and port number of the remote computer
	const SOCKADDR_IN* pHost = (const SOCKADDR_IN*)lpCallerId->buf;
	
	// If the remote computer's IP address is on the list of blocked IPs
	if ( Security.IsDenied( &pHost->sin_addr ) )
	{
		wprintf( L"Security manager denied connection from %s.\n", WideFromAscii( inet_ntoa( pHost->sin_addr  ) ).c_str() );
		return CF_REJECT;
	}

	return CF_ACCEPT;
}

//////////////////////////////////////////////////////////////////////
// CHandshakes update stable state

// If we've accepted at least one connection, update the discovery services (do)
void CHandshakes::RunStableUpdate()
{
	// If we've listened for and accepted at least one stable connection
	if ( m_nStableCount > 0 )
	{
		// If there isn't a record of when we first connected yet, set it to the current time.
		const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
		if ( m_tStableTime == 0 || tNow < m_tStableTime ) m_tStableTime = tNow;

		// Update the discovery services (do)
		DiscoveryServices.Update();
	}
}
