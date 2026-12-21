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

class CLibraryBuilder :
	public CLibraryBuilderInternals
,	public CThreadImpl
{
public:
	CLibraryBuilder();

	bool		Add(const CLibraryFile* pFile);		// Add file to list
	void		Remove(const wchar_t* szPath);				// Remove file from list
	void		Remove(const CLibraryFile* pFile);	// Remove file from list
	void		RequestPriority(const wchar_t* pszPath);	// Place file to the begin of list
	void		StopThread();
	void		BoostPriority(bool bPriority);
	bool		GetBoostPriority() const;

	std::wstring		GetCurrent() const;					// Hashing filename
	size_t		GetRemaining() const;				// Hashing queue size
	uint32_t		GetProgress() const;				// Hashing file progress (0..100%)

	int32_t			SubmitMetadata(uint32_t nIndex, const wchar_t* pszSchemaURI, CXMLElement* pXML);
	bool		SubmitCorrupted(uint32_t nIndex);

	bool		RefreshMetadata(const std::wstring& sPath);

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
		bool operator==(const CFileInfo& oFileInfo) const
		{
			return ( nIndex == oFileInfo.nIndex );
		}
		uint32_t		nIndex;							// Library file index
		QWORD		nNextAccessTime;				// Next access time
	};
	typedef CListCompat< CFileInfo > CFileInfoList;

	mutable CRazaMutex				m_pSection;			// Guarding
	CFileInfoList				m_pFiles;			// File list
	bool						m_bPriority;
	std::wstring						m_sPath;			// Hashing filename
	uint32_t						m_nProgress;		// Hashing file progress (0..100%)
	LARGE_INTEGER				m_nLastCall;		// (ticks)
	LARGE_INTEGER				m_nFreq;			// (Hz)
	QWORD						m_nReaded;			// (bytes)
	int64_t						m_nElapsed;			// (mks)
	CRazaEvent						m_oSkip;			// Request to skip hashing file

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
};

extern CLibraryBuilder LibraryBuilder;
