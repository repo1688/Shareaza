#pragma once

#include <uv.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <unordered_map>

class CThreadImpl;

// Bridges socket readiness from the libuv loop to thread wakeup via uv_poll_t handles.
class CUVWakeup
{
public:
	CUVWakeup();
	~CUVWakeup();

	void Watch(uv_os_sock_t hSocket, CThreadImpl* pThread, int nEvents);
	void Unwatch(uv_os_sock_t hSocket);
	void Clear();

private:
	struct Entry
	{
		uv_os_sock_t			hSocket;
		CThreadImpl*	pThread;
		int				nEvents;
		uv_poll_t*		poll;
	};

	// Owned exclusively by the UVLoop thread
	std::unordered_map< uv_os_sock_t, Entry > m_entries;

	void WatchOnLoop(uv_os_sock_t hSocket, CThreadImpl* pThread, int nEvents);
	void UnwatchOnLoop(uv_os_sock_t hSocket);
	void ClearOnLoop();
	static void WatchThunk(void* pContext);
	static void UnwatchThunk(void* pContext);
	static void ClearThunk(void* pContext);
	static void OnPoll(uv_poll_t* handle, int status, int events);
	static void OnClosed(uv_handle_t* handle);
};

class CUVLoop
{
public:
	CUVLoop();
	~CUVLoop();

	bool Start();
	void Stop();
	bool IsRunning() const;
	bool IsLoopThread() const;

	uv_loop_t* GetLoop();
	void Wakeup();
	void Post(void (*pfn)(void*), void* pContext);
	void RunInLoop(void (*pfn)(void*), void* pContext);

private:
	struct UVTask
	{
		void (*pfn)(void*);
		void* pContext;
	};

	uv_loop_t m_loop;
	uv_async_t m_async;
	uv_thread_t m_thread;
	std::mutex m_oReadyMutex;
	std::condition_variable m_oReadyCond;
	std::atomic<bool> m_bRunning;
	std::atomic<bool> m_bReady;
	std::mutex m_queueSection;
	std::deque< UVTask > m_queue;

	void DrainQueue();
	void ThreadEntry();
	static void OnAsync(uv_async_t* handle);
	static void ThreadThunk(void* arg);
	static void StopLoopThunk(void* pContext);
	static void RunInLoopThunk(void* pContext);
	static void CloseHandleIfOpen(uv_handle_t* handle, void* pContext);
};

extern CUVLoop UVLoop;
extern CUVWakeup UVWakeup;
