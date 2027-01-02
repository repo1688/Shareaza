#pragma once

#include <uv.h>
#include <atomic>
#include <unordered_map>

class CTransfer;
class CTransfers;


// libuv-driven transfer manager (replaces the former CThreadImpl Doze loop)
class CTransfers
{
public:
	CTransfers();
	virtual ~CTransfers();

	mutable std::recursive_timed_mutex	m_pSection;

	bool		IsConnectedTo(const in_addr* pAddress) const;
	bool		IsConnectedTo(const in6_addr* pAddress) const;
	bool		StartThread();
	void		StopThread();
	void		Add(CTransfer* pTransfer);
	void		Remove(CTransfer* pTransfer);

	intptr_t		GetActiveCount() const;

private:
	std::list< CTransfer* >	m_pList;

	// libuv-driven transfer event loop state (owned by UVLoop thread)
	std::atomic<bool>			m_bActive;
	uv_timer_t				m_uvTimer;
	bool					m_bTimerInitialized;
	std::shared_ptr< std::promise< void > > m_pTimerClosed;
	std::future< void > m_oTimerClosedFuture;
	std::unordered_map< CTransfer*, uv_poll_t* >	m_pPolls;
	uint64_t				m_nGen;
	uint64_t				m_nLoopGen;

	void		StartPoll(CTransfer* pTransfer, uv_os_sock_t hSocket, uint64_t nGen);
	void		StopPoll(CTransfer* pTransfer, uint64_t nGen);
public:
	void		WakeupWriter(CTransfer* pTransfer);
private:

	void		OnTick();
	void		OnCheckExit();

	static void OnUVTimer(uv_timer_t* handle);
	static void OnUVTimerClosed(uv_handle_t* handle);
	static void OnUVPoll(uv_poll_t* handle, int status, int events);
	static void OnUVPollClosed(uv_handle_t* handle);
	static void StartUVTimerThunk(void* pContext);
	static void StopUVTimerThunk(void* pContext);
	static void StartPollThunk(void* pContext);
	static void StopPollThunk(void* pContext);
	static void WakeupWriterThunk(void* pContext);
};

extern CTransfers Transfers;
