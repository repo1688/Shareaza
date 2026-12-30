#pragma once

#include "ThreadImpl.h"
#include "LibraryBuilderInternals.h"

class CLibraryFile;
class CXMLElement;

class CFileHash
{
public:
	CFileHash(QWORD nFileSize);

	void Add(const void* pBuffer, uint32_t nBlock);
	void Finish();
	void CopyTo(CLibraryFile* pFile) const;

protected:
	CTigerTree	m_pTiger;
	CED2K		m_pED2K;
	CSHA		m_pSHA1;
	CMD5		m_pMD5;
};

class CLibraryBuilder : public CLibraryBuilderInternals
{
public:
	CLibraryBuilder();
	~CLibraryBuilder();

	bool		Add(const CLibraryFile* pFile);		// Add file to list
	void		Remove(const wchar_t* szPath);				// Remove file from list
	void		Remove(const CLibraryFile* pFile);	// Remove file from list
	void		RequestPriority(const wchar_t* pszPath);	// Place file to the begin of list
	void		StopThread();
	void		BoostPriority(bool bPriority);

	std::wstring		GetCurrent() const;					// Hashing filename
	size_t		GetRemaining() const;				// Hashing queue size
	uint32_t		GetProgress() const;				// Hashing file progress (0..100%)

	int32_t			SubmitMetadata(uint32_t nIndex, const wchar_t* pszSchemaURI, CXMLElement* pXML);
	bool		SubmitCorrupted(uint32_t nIndex);


private:
	class CFileInfo
	{
	public:
		CFileInfo(uint32_t index = 0ul) :
			nIndex			( index )
		,	nNextAccessTime	( 0ull )
		{
		}
		CFileInfo(const CFileInfo& oFileInfo) :
			nIndex			( oFileInfo.nIndex )
		,	nNextAccessTime	( oFileInfo.nNextAccessTime )
		{
		}
		bool Equals(const CFileInfo& oFileInfo) const
		{
			return ( nIndex == oFileInfo.nIndex );
		}
		uint32_t		nIndex;							// Library file index
		QWORD		nNextAccessTime;				// Next access time
	};
	typedef std::list< CFileInfo > CFileInfoList;

	inline CFileInfoList::iterator FindFileInfo(uint32_t nIndex)
	{
		for ( CFileInfoList::iterator i = m_pFiles.begin(); i != m_pFiles.end(); ++i )
			if ( i->nIndex == nIndex ) return i;
		return m_pFiles.end();
	}

	mutable std::recursive_timed_mutex				m_pSection;			// Guarding
	CFileInfoList				m_pFiles;			// File list
	bool						m_bPriority;
	std::wstring						m_sPath;			// Hashing filename
	uint32_t						m_nProgress;		// Hashing file progress (0..100%)
	uint64_t					m_nLastCall;		// uv_hrtime() nanoseconds
	QWORD						m_nReaded;			// (bytes)
	int64_t						m_nElapsed;			// (mks)
	HANDLE							m_oSkip;			// Request to skip hashing file

	void		Remove(uint32_t nIndex);				// Remove file from list
	void		Skip(uint32_t nIndex);					// Move file to the end of list
	// Get next file from list doing all possible tests
	// Returns 0 if no file available, sets m_sPath to current file and m_bThread to false if no files left.
	uint32_t		GetNextFileToHash();
	void		OnRun();
	bool		HashFile(const wchar_t* szPath, HANDLE hFile);
	bool		DetectVirtualFile(const wchar_t* szPath, HANDLE hFile, QWORD& nOffset, QWORD& nLength);
	bool		DetectVirtualLAME(HANDLE hFile, QWORD& nOffset, QWORD& nLength);
	bool		DetectVirtualAPEHeader(HANDLE hFile, QWORD& nOffset, QWORD& nLength);
	bool		DetectVirtualAPEFooter(HANDLE hFile, QWORD& nOffset, QWORD& nLength);
	bool		DetectVirtualLyrics(HANDLE hFile, QWORD& nOffset, QWORD& nLength);

	inline bool	IsSkipped() { return WaitForSingleObject( m_oSkip, 0 ) != WAIT_TIMEOUT; }

	inline int32_t	GetVbrHeaderOffset(int32_t nId, int32_t nMode)
	{
		int32_t nOffset = 0;
		if ( nId ) // MPEG1
		{
			if ( nMode != 3 )
				nOffset = 32 + 4;
			else
				nOffset = 17 + 4;
		}
		else // MPEG2
		{
			if ( nMode != 3 )
				nOffset = 17 + 4;
			else
				nOffset = 9 + 4;
		}
		return nOffset;
	}
// Thread capability via composition
protected:
	CThreadRunner m_oThread;
	static void ThreadEntry(void* pContext) { ((CLibraryBuilder*)pContext)->OnRun(); }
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

extern CLibraryBuilder LibraryBuilder;
