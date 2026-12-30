#pragma once

#include <uv.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <unordered_map>

// Bridges socket readiness from the libuv loop to thread wakeup events via uv_poll_t handles.
class CUVWakeup
{
public:
	CUVWakeup();
	~CUVWakeup();

	void Watch(SOCKET hSocket, RazaEvent hWakeup, int nEvents);
	void Unwatch(SOCKET hSocket);
	void Clear();

private:
	struct Entry
	{
		SOCKET		hSocket;
		RazaEvent	hWakeup;
		int			nEvents;
		uv_poll_t*	poll;
	};

	// Owned exclusively by the UVLoop thread
	std::unordered_map< SOCKET, Entry > m_entries;

	void WatchOnLoop(SOCKET hSocket, RazaEvent hWakeup, int nEvents);
	void UnwatchOnLoop(SOCKET hSocket);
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
	RazaEvent m_hReady;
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
