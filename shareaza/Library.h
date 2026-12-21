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

class CLibrary :
	public CComObject,
	public CThreadImpl
{
// Construction
public:
	CLibrary();
	virtual ~CLibrary();


// Attributes
public:
	mutable CMutexEx	m_pSection;

protected:
	volatile LONG	m_nUpdateCookie;		// Library cookie (ms)
	volatile LONG	m_nScanCookie;			// Used by CLibraryFolder::ThreadScan()
	volatile uint32_t	m_nScanCount;			// Library scan counter
	volatile uint32_t	m_nScanTime;			// Last library scan time (ms)
	volatile LONG	m_nForcedUpdate;		// Forced update request
	volatile LONG	m_nSaveCookie;			// Library last save cookie (ms)
	volatile uint32_t	m_nSaveTime;			// Library last save time (ms)
	int32_t				m_nFileSwitch;			// Library next save slot number

// Sync Operations
public:
	inline uint32_t GetCookie() const
	{
		return m_nUpdateCookie;
	}

	inline uint32_t GetScanCookie()
	{
		return (uint32_t)InterlockedIncrement( &m_nScanCookie );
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
		InterlockedExchange( &m_nUpdateCookie, (LONG)GetTickCount() );

		if ( bForce )
			InterlockedExchange( &m_nForcedUpdate, TRUE );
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
};

extern CLibrary Library;

#include "LibraryList.h"
#include "LibraryMaps.h"
