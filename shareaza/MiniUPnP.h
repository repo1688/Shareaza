#pragma once

#include "UPnP.h"

class CMiniUPnP : public CUPnP
{
public:
	CMiniUPnP();
	virtual ~CMiniUPnP();

	virtual void StartDiscovery();
	virtual void StopAsyncFind();
	virtual void DeletePorts();
	virtual bool IsAsyncFindRunning();

protected:
	uint16_t		m_nExternalTCPPort;
	uint16_t		m_nExternalUDPPort;
	std::string	m_sControlURL;
	std::string	m_sServiceType;
	std::string	m_sExternalAddress;

	void OnRun();
// Thread capability via composition
protected:
	CThreadRunner m_oThread;
	static void ThreadEntry(void* pContext) { ((CMiniUPnP*)pContext)->OnRun(); }
	inline bool BeginThread(const char* szName = NULL, int32_t nPriority = THREAD_PRIORITY_NORMAL) throw()
		{ return m_oThread.BeginThread( szName, nPriority ); }
public:
	inline void CloseThread(uint32_t dwTimeout = ALMOST_INFINITE) throw() { m_oThread.CloseThread( dwTimeout ); }
	inline void Wait() throw() { m_oThread.Wait(); }
	inline bool Wakeup() throw() { return m_oThread.Wakeup(); }
	inline void Doze(uint32_t dwTimeout) throw() { m_oThread.Doze( dwTimeout ); }
	inline HANDLE GetWakeupEvent() const throw() { return m_oThread.GetWakeupEvent(); }
	inline bool IsThreadEnabled(uint32_t dwTimeout = 0) const throw() { return m_oThread.IsThreadEnabled( dwTimeout ); }
	inline bool IsThreadAlive() const throw() { return m_oThread.IsThreadAlive(); }
	inline void Exit() throw() { m_oThread.Exit(); }
	inline bool SetThreadPriority(int32_t nPriority) throw() { return m_oThread.SetThreadPriority( nPriority ); }

};
