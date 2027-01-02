#pragma once

#include "ThreadImpl.h"

class CHandshake;


class CHandshakes :
	public CThreadImpl
{
public:
	CHandshakes();
	virtual ~CHandshakes();

	bool Listen();						// Listen on the socket
	bool ListenIPv6();					// Listen on the socket
	void Disconnect();					// Stop listening

	bool PushTo(in_addr* pAddress, uint16_t nPort, uint32_t nIndex = 0);	// Connect to the given IP
	bool PushTo(in6_addr* pAddress, uint16_t nPort, uint32_t nIndex = 0);	// Connect to the given IP
	bool IsConnectedTo(const in_addr* pAddress) const;				// Looks for the IP in the handshake objects list
	bool IsConnectedTo(const in6_addr* pAddress) const;				// Looks for the IP in the handshake objects list

protected:
	std::atomic<uint32_t> m_nStableCount;				// The number of connections our listening socket has received
	uint64_t m_tStableTime;				// The time at least one has been connected (do)
	uv_os_sock_t m_hSocket;					// Our one listening socket
	uv_os_sock_t m_hSocketIPv6;				// Our one listening socket
	std::list< CHandshake* > m_pList;		// The list of pointers to CHandshake objects
	mutable std::recursive_timed_mutex m_pSection;			// Use to make sure only one thread accesses the list at a time

	void Add(CHandshake* pHandshake);	// Add a CHandshake object to the list
	void Remove(CHandshake* pHandshake);// Remove a CHandshake object from the list
	void OnRun();						// Accept incoming connections from remote computers
	void RunHandshakes();				// Send and receive data with each remote computer in the list
	bool AcceptConnection();			// Accept a connection, making a new CHandshake object in the list for it
	bool AcceptConnectionIPv6();			// Accept a connection, making a new CHandshake object in the list for it
	
	void RunStableUpdate();				// Update the discovery services (do)



public:
	// True if the socket is valid, false if its closed
	inline bool IsValid(bool bIPv6 = false) const throw()
	{
		if ( bIPv6 )
			return ( m_hSocketIPv6 != static_cast< uv_os_sock_t >( -1 ) );
		else
			return ( m_hSocket != static_cast< uv_os_sock_t >( -1 ) );
	}

	// The time at least one has been connected (seconds)
	inline uint32_t GetStableTime() const
	{
		const uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );
		return ( m_tStableTime && tNow > m_tStableTime ) ? ( tNow - m_tStableTime ) : 0;
	}
};

extern CHandshakes Handshakes;
