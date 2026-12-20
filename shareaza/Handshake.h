#pragma once

#include "Connection.h"

class CEDPacket;

// CHandshake adds methods to figure out what network the other computer is on, and authenticate GIV and PUSH requests
class CHandshake : public CConnection // Inherit from CConnection to get a socket and methods to send data through it
{

public:

	// Make a new CHanshake object
	CHandshake();                                   // Make a new object with null and default values
	CHandshake(SOCKET hSocket, SOCKADDR_IN* pHost); // Make a new one with this socket and IP address
	CHandshake(SOCKET hSocket, SOCKADDR_IN6* pHost); // Make a new one with this socket and IPv6 address
	CHandshake(CHandshake* pCopy);                  // Make a new object that is a copy of this given one

	// Delete this CHandshake object
	virtual ~CHandshake(); // The CConnection destructor handles putting things away

public:

	// Member variables for push operations and the Gnutella index (do)
	BOOL  m_bPushing; // True if we connected to the remote computer as part of a push
	uint32_t m_nIndex;   // (do)

public:

	// Push open a connection to the remote computer with the given IP address
	virtual BOOL Push(IN_ADDR* pAddress, uint16_t nPort, uint32_t nIndex);
	virtual BOOL Push(IN6_ADDR* pAddress, uint16_t nPort, uint32_t nIndex);

protected:

	// Send a push request, and look at the very start of the handshake
	virtual BOOL OnRun();                // Make sure the connection hasn't been going on for too long
	virtual BOOL OnConnected();          // Send GIV to the other computer
	virtual void OnDropped(); 			 // Record our push didn't work
	virtual BOOL OnRead();               // Figure out the remote computer's network from the first 7 bytes it tells us

protected:

	// Receive push requests
	BOOL OnAcceptGive();       // The remote computer said GIV, see if we were expecting it
	BOOL OnAcceptPush();       // The remote computer said PUSH, see if we were expecting it
};
