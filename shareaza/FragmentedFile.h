#pragma once

#include "DownloadTask.h"
#include "FileFragments.hpp"
#include "ShareazaFile.h"
#include "TransferFile.h"

namespace tinyxml2 { class XMLElement; }

class CShareazaFile;
class CBTInfo;
class CDownload;


class CFragmentedFile
{
	// Phase 1：去掉 CObject 基类 + DECLARE_DYNCREATE（无 CRuntimeClass 依赖）
	// 原：class CFragmentedFile : public CObject + DECLARE_DYNCREATE(CFragmentedFile)

public:
	CFragmentedFile();

#ifdef _DEBUG
	// Phase 1：非 virtual，取代原 CObject::AssertValid()
	void AssertValid() const
	{
		if ( m_oFile.size() != 0 )
		{
			assert( m_oFile.front().m_nOffset == 0 );
			auto j = m_oFile.begin();
			for ( auto i = m_oFile.begin(); i != m_oFile.end(); ++i )
			{
				if ( i != m_oFile.begin() )
					assert( (*j).m_nOffset + (*j).m_nSize == (*i).m_nOffset );
				j = i;
			}
		}
	}
#endif

	// Download priority
	enum { prNotWanted, prLow, prNormal, prHigh };

protected:
	virtual ~CFragmentedFile();

	class CVirtualFilePart : public CShareazaFile
	{
	public:
		CVirtualFilePart();
		CVirtualFilePart(const CVirtualFilePart& p);
		CVirtualFilePart& operator=(const CVirtualFilePart& p);

		void Release();

		inline bool Equals(const wchar_t* pszFile) const
		{
			return ! RazaStrICmp( m_sPath.c_str(), pszFile );
		}

		inline bool Less(const CVirtualFilePart& p) const
		{
			return ( m_nOffset < p.m_nOffset );
		}

		CTransferFile*	m_pFile;	// Opened file handler
		QWORD			m_nOffset;	// File offset (0 - for first/single file)
		BOOL			m_bWrite;	// File opened for write
		int32_t				m_nPriority;// Download priority (NotWanted, Low, Normal or High)
	};

	typedef std::vector< CVirtualFilePart > CVirtualFile;
	static CVirtualFile::const_iterator FindFirstGreater(const CVirtualFile& oFile, QWORD nOffset);
	
	struct Less
	{
		inline bool operator()(const CVirtualFilePart& _Left, const CVirtualFilePart& _Right) const
		{
			return _Left.Less( _Right );
		}
	};

	struct Greater
	{
		inline bool operator()(const CVirtualFilePart& _Left, QWORD _Right) const
		{
			return _Left.m_nOffset > _Right;
		}
	};

	struct Flusher
	{
		inline void operator()(const CVirtualFilePart& p) const
		{
			if ( p.m_pFile )
			{
				RazaFileHandle hFile = p.m_pFile->GetHandle();
				if ( hFile != RazaInvalidFile )
				{
#if defined(_WIN32)
					FlushFileBuffers( hFile );
#else
					::fsync( hFile );
#endif
				}
			}
		}
	};

	struct Releaser
	{
		inline void operator()(CVirtualFilePart& p) const
		{
			if ( p.m_pFile )
			{
				p.m_pFile->Release();
				p.m_pFile = NULL;
			}
		}
	};

	struct Completer
	{
		inline void operator()(const CVirtualFilePart& p) const
		{
			if ( p.m_pFile )
			{
				RazaFileHandle hFile = p.m_pFile->GetHandle( TRUE );
				if ( hFile != RazaInvalidFile )
				{
#if defined(_WIN32)
					LARGE_INTEGER nLength;
					nLength.QuadPart = p.m_nSize;
					SetFilePointerEx( hFile, nLength, NULL, FILE_BEGIN );
					SetEndOfFile( hFile );
#else
					::ftruncate( hFile, static_cast< off_t >( p.m_nSize ) );
#endif
				}
			}
		}
	};

	struct EnsureWriter
	{
		inline bool operator()(const CVirtualFilePart& p) const
		{
			return ! p.m_pFile || p.m_pFile->EnsureWrite();
		}
	};

	mutable std::recursive_mutex	m_pSection;
	CVirtualFile				m_oFile;
	QWORD						m_nUnflushed;
	Fragments::List				m_oFList;
	uint32_t						m_nFileError;
	std::wstring						m_sFileError;
	std::atomic<LONG>			m_dwRef;
	const CDownload*			m_pDownload;	// Reference download object (optional)

	BOOL	VirtualRead(QWORD nOffset, char* pBuffer, QWORD nBuffer, QWORD* pnRead);
	BOOL	VirtualWrite(QWORD nOffset, const char* pBuffer, QWORD nBuffer, QWORD* pnWritten);
	BOOL	VirtualSparse(QWORD nOffset, QWORD nLength);

	// Get completed size of defined range (in bytes)
	QWORD GetCompleted(QWORD nOffset, QWORD nLength) const;

	// Open file from disk
	BOOL	Open(const wchar_t* pszFile, QWORD nOffset = 0, QWORD nLength = SIZE_UNKNOWN, BOOL bWrite = FALSE, const wchar_t* pszName = NULL, int32_t nPriority = prNormal );

public:
	void	SetDownload(const CDownload* pDownload);
	// Open file from disk or create file inside incomplete folder from library by hash
	BOOL	Open(const CShareazaFile* pSHFile, BOOL bWrite);
	// Open file from disk or create file inside incomplete folder file(s) from .torrent
	BOOL	Open(const CBTInfo& oInfo, BOOL bWrite);
	ULONG	AddRef();
	ULONG	Release();
	// Close all subfiles
	void	Close();
	// Close all subfiles, clear its list but save all other data
	void	Clear();
	// Flush unsaved data to disk
	BOOL	Flush();
	// Set new file size
	BOOL	SetSize(QWORD nSize);
	BOOL	MakeComplete();
	// Phase 2：独立成员函数，非 CObject::Serialize override
	// 主入口是 SaveLoad，Serialize 只是薄壳代理（向后兼容调用方）
	void	ToXML(tinyxml2::XMLElement* pNode);
	bool	FromXML(const tinyxml2::XMLElement* pNode);
	BOOL	EnsureWrite();
	// Delete all subfiles
	void	Delete();
	// Move file to destination. Returns 0 on success or file error number.
	uint32_t	Move(uint32_t nIndex, const wchar_t* pszDestination, LPPROGRESS_ROUTINE lpProgressRoutine = NULL, CDownloadTask* pTask = NULL);
	BOOL	Write(QWORD nOffset, LPCVOID pData, QWORD nLength, QWORD* pnWritten = NULL);
	BOOL	Read(QWORD nOffset, LPVOID pData, QWORD nLength, QWORD* pnRead = NULL);
	QWORD	InvalidateRange(QWORD nOffset, QWORD nLength);
	// Check if specified file handled
	BOOL	FindByPath(const std::wstring& sPath) const;

	// Get amount of files
	inline uint32_t GetCount() const
	{
		return (uint32_t)m_oFile.size();
	}

	// Get subfile
	inline const CShareazaFile* GetAt(uint32_t nIndex) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return nIndex < m_oFile.size() ? 
			static_cast< const CShareazaFile* >( &m_oFile[ nIndex ] ) : NULL;
	}

	// Are all of subfiles open?
	BOOL IsOpen() const;
	
	// Get subfile offset
	QWORD GetOffset(uint32_t nIndex) const;
	
	// Get subfile length
	QWORD GetLength(uint32_t nIndex) const;

	// Get subfile path
	std::wstring GetPath(uint32_t nIndex) const;
	
	// Set subfile path
	void SetPath(uint32_t nIndex, const wchar_t* szPath);

	// Select subfile (with user interaction)
	int32_t SelectFile(std::unique_lock< std::recursive_timed_mutex >* pLock = NULL) const;

	// Get subfile original name
	std::wstring GetName(uint32_t nIndex) const;

	// Set subfile original name
	void SetName(uint32_t nIndex, const wchar_t* szName);

	// Get subfile priority
	int32_t GetPriority(uint32_t nIndex) const;

	// Set subfile priority
	void SetPriority(uint32_t nIndex, int32_t nPriority);

	// Get last file/disk error
	inline uint32_t GetFileError() const
	{
		return m_nFileError;
	}

	inline const std::wstring& GetFileErrorString() const
	{
		return m_sFileError;
	}

	// Is file has size?
	inline BOOL IsValid() const
	{
		return m_oFList.limit() > 0 && m_oFList.limit() < SIZE_UNKNOWN;
	}
	
	// Returns file download progress ( < 0 - unknown or 0..100% )
	float GetProgress(uint32_t nIndex) const;

	// Get total size of whole file (in bytes)
	inline QWORD GetTotal() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList.limit();
	}

	inline QWORD GetRemaining() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return ( ( m_oFList.limit() == 0 ) ||
			( m_oFList.limit() == SIZE_UNKNOWN && m_oFList.length_sum() ) ) ?
			SIZE_UNKNOWN : m_oFList.length_sum();
	}

	// Get list of all fragments which must be downloaded
	Fragments::List GetFullFragmentList() const;

	// Get list of empty fragments
	inline Fragments::List GetEmptyFragmentList() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList;
	}

	// Get list of empty fragments we really want to download
	Fragments::List GetWantedFragmentList() const;

	inline BOOL IsPositionRemaining(QWORD nOffset) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList.has_position( nOffset );
	}

	inline BOOL DoesRangeOverlap(QWORD nOffset, QWORD nLength) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList.overlaps( Fragments::Fragment( nOffset, nOffset + nLength ) );
	}

	inline QWORD GetRangeOverlap(QWORD nOffset, QWORD nLength) const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList.overlapping_sum( Fragments::Fragment( nOffset, nOffset + nLength ) );
	}

	// Get completed size of whole file (in bytes)
	inline QWORD GetCompleted() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return m_oFList.missing();
	}

	// Get completed size of subfile (in bytes)
	QWORD GetCompleted(uint32_t nIndex) const;
	
	// Is download complete?
	inline bool IsComplete() const
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		return IsValid() && GetWantedFragmentList().empty();
	}

//	inline QWORD GetEmptyFragmentCount() const
//	{
//		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
//
//	}
	
//	inline BOOL IsFlushNeeded() const
//	{
//		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
//
//	}
};

