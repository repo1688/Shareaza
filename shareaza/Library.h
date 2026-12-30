#pragma once

#include "ComObject.h"
#include "ThreadImpl.h"
#include "SharedFile.h"

class CQueryHit;
class CQuerySearch;
class CLibraryFolder;

namespace tinyxml2 { class XMLElement; }

// History:
// 31 - Removed collection support (album folder collection hash, library file collection index)
// 30 - Removed CLibraryFile m_bCachedPreview
// 27 - Changed CLibraryFile metadata saving order (ryo-oh-ki)
// 28 - Added CLibraryMaps m_pIndexMap, m_pNameMap and m_pPathMap counts (ryo-oh-ki)
// 29 - Added CLibraryDictionary serialize (ryo-oh-ki)

class CLibrary : public CComObject
{
// Construction
public:
	CLibrary();
	virtual ~CLibrary();


// Attributes
public:
	mutable std::recursive_timed_mutex	m_pSection;

protected:
	std::atomic<LONG>	m_nUpdateCookie;		// Library cookie (ms)
	std::atomic<LONG>	m_nScanCookie;			// Used by CLibraryFolder::ThreadScan()
	volatile uint32_t	m_nScanCount;			// Library scan counter
	volatile uint32_t	m_nScanTime;			// Last library scan time (ms)
	std::atomic<LONG>	m_nForcedUpdate;		// Forced update request
	volatile LONG	m_nSaveCookie;			// Library last save cookie (ms)
	volatile uint32_t	m_nSaveTime;			// Library last save time (ms)
	int32_t				m_nFileSwitch;			// Library next save slot number

// Sync Operations
public:
	inline uint32_t GetCookie() const
	{
		return m_nUpdateCookie.load( std::memory_order_relaxed );
	}

	inline uint32_t GetScanCookie()
	{
		return (uint32_t)( m_nScanCookie.fetch_add( 1, std::memory_order_relaxed ) + 1 );
	}

	inline uint32_t GetScanCount() const
	{
		return m_nScanCount;
	}

	// Mark library as modified:
	// bForce = false - Library has internal changes so it must be saved;
	// bForce = true - Library has also disk changes so it must be rescanned.
	inline void Update(bool bForce = false)
	{
		m_nUpdateCookie.store( (LONG)( uv_hrtime() / 1000000ull ), std::memory_order_relaxed );

		if ( bForce )
			m_nForcedUpdate.store( TRUE, std::memory_order_relaxed );
	}

// File and Folder Operations
public:
	CLibraryFile*	LookupFile(uint32_t nIndex, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	void			AddFile(CLibraryFile* pFile);
	void			RemoveFile(CLibraryFile* pFile);

// General Operations
public:
	// Update library files alternate sources
	bool			OnQueryHits(const CQueryHit* pHits);
	CFileList*		Search(const CQuerySearch* pSearch, int32_t nMaximum = 0, bool bLocal = false, bool bAvailableOnly = false);
	void			Clear();
	BOOL			Load();
	BOOL			Save();
	void			StopThread();
	static BOOL		IsBadFile(const wchar_t* szFilenameOnly, const wchar_t* szPathOnly = NULL, uint32_t dwFileAttributes = 0);

protected:
	void			OnRun();
	void			ToXML(tinyxml2::XMLElement* pRoot);
	bool			FromXML(const tinyxml2::XMLElement* pRoot);
	BOOL			ThreadScan();
// Thread capability via composition
protected:
	CThreadRunner m_oThread;
	static void ThreadEntry(void* pContext) { ((CLibrary*)pContext)->OnRun(); }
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

extern CLibrary Library;

#include "LibraryMaps.h"
