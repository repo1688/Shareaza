#pragma once

#include "ThreadImpl.h"

class CHandshake;


class CHandshakes :
	public CThreadImpl
{
public:
	CHandshakes();
	virtual ~CHandshakes();

	BOOL Listen();						// Listen on the socket
	BOOL ListenIPv6();					// Listen on the socket
	void Disconnect();					// Stop listening

	BOOL PushTo(IN_ADDR* pAddress, uint16_t nPort, uint32_t nIndex = 0);	// Connect to the given IP
	BOOL PushTo(IN6_ADDR* pAddress, uint16_t nPort, uint32_t nIndex = 0);	// Connect to the given IP
	BOOL IsConnectedTo(const IN_ADDR* pAddress) const;				// Looks for the IP in the handshake objects list
	BOOL IsConnectedTo(const IN6_ADDR* pAddress) const;				// Looks for the IP in the handshake objects list

protected:
	std::atomic<uint32_t> m_nStableCount;				// The number of connections our listening socket has received
	uint64_t m_tStableTime;				// The time at least one has been connected (do)
	SOCKET m_hSocket;					// Our one listening socket
	SOCKET m_hSocketIPv6;				// Our one listening socket
	std::list< CHandshake* > m_pList;		// The list of pointers to CHandshake objects
	mutable std::recursive_timed_mutex m_pSection;			// Use to make sure only one thread accesses the list at a time

	void Add(CHandshake* pHandshake);	// Add a CHandshake object to the list
	void Remove(CHandshake* pHandshake);// Remove a CHandshake object from the list
	void OnRun();						// Accept incoming connections from remote computers
	void RunHandshakes();				// Send and receive data with each remote computer in the list
	BOOL AcceptConnection();			// Accept a connection, making a new CHandshake object in the list for it
	BOOL AcceptConnectionIPv6();			// Accept a connection, making a new CHandshake object in the list for it
	
	void RunStableUpdate();				// Update the discovery services (do)

#if defined(_WIN32)
	// Tell WSAAccept if we want to accept a connection from a computer that just called us
	static int32_t CALLBACK AcceptCheck(IN LPWSABUF lpCallerId, IN LPWSABUF lpCallerData, IN OUT LPQOS lpSQOS, IN OUT LPQOS lpGQOS, IN LPWSABUF lpCalleeId, IN LPWSABUF lpCalleeData, OUT GROUP FAR * g, IN DWORD_PTR dwCallbackData);
	friend class CNetwork;
#endif

public:
	// True if the socket is valid, false if its closed
	inline BOOL IsValid(bool bIPv6 = false) const throw()
	{
		if ( bIPv6 )
			return ( m_hSocketIPv6 != INVALID_SOCKET );
		else
			return ( m_hSocket != INVALID_SOCKET );
	}

	// The time at least one has been connected (seconds)
	inline uint32_t GetStableTime() const
	{
		const uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
		return ( m_tStableTime && tNow > m_tStableTime ) ? ( tNow - m_tStableTime ) : 0;
	}
};

extern CHandshakes Handshakes;
