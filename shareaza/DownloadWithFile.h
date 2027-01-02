#pragma once

#include "DownloadWithTransfers.h"
#include "FragmentedFile.h"


class CDownloadWithFile : public CDownloadWithTransfers
{
// Construction
protected:
	CDownloadWithFile();
	virtual ~CDownloadWithFile();

// Attributes
public:
	TRISTATE		m_bVerify;			// Verify status (TRI_TRUE - verified, TRI_FALSE - failed, TRI_UNKNOWN - not yet)
	uint64_t			m_tReceived;
private:
	CFragmentedFile*	m_pFile;// File(s)
	uint32_t			m_nFileError;		// Last file/disk error
	std::wstring			m_sFileError;		// More info about error

// Operations
public:
	virtual float		GetProgress() const;
	uint64_t				GetVolumeComplete() const;
	uint64_t				GetVolumeRemaining() const;
	uint32_t				GetTimeRemaining() const;
	std::wstring				GetDisplayName() const;
	bool				IsValid() const;
	bool				IsFileOpen() const;
	bool				IsComplete() const;
	bool				IsRemaining() const;
	bool				IsPositionEmpty(uint64_t nOffset);
	bool				ClipUploadRange(uint64_t nOffset, uint64_t& nLength) const;
	bool				GetRandomRange(uint64_t& nOffset, uint64_t& nLength) const;
	bool				GetAvailableRanges( std::wstring& strRanges ) const;
	virtual bool		SubmitData(uint64_t nOffset, uint8_t* pData, uint64_t nLength);
	bool				SetSize(uint64_t nSize);
	bool				MakeComplete();
	uint64_t				InvalidateFileRange(uint64_t nOffset, uint64_t nLength);
	// Get list of all fragments which must be downloaded
	Fragments::List		GetFullFragmentList() const;
	// Get list of empty fragments
	Fragments::List		GetEmptyFragmentList() const;
	CFragmentedFile*	GetFile();
	bool				FindByPath(const std::wstring& sPath) const;
	uint32_t				GetFileCount() const;
	uint64_t				GetOffset(uint32_t nIndex) const;
	uint64_t				GetLength(uint32_t nIndex) const;
	std::wstring				GetPath(uint32_t nIndex) const;
	std::wstring				GetName(uint32_t nIndex) const;
	uint64_t				GetCompleted(uint32_t nIndex) const;
	int32_t					SelectFile(std::unique_lock< std::recursive_timed_mutex >* pLock) const;
	uint32_t				GetFileError() const;
	const std::wstring&		GetFileErrorString() const;
	void				SetFileError(uint32_t nFileError, const wchar_t* szFileError);
	void				ClearFileError();
	// Set download new (and safe) name
	virtual bool		Rename(const std::wstring& strName);
	uint32_t				MoveFile(const wchar_t* pszDestination, RazaProgressRoutine lpProgressRoutine = nullptr, CDownloadTask* pTask = nullptr);

protected:
	// Open files of this download
	bool				Open(const CShareazaFile* pFile);
	bool				Open(const CBTInfo& pBTInfo);
	// Close files of this download
	void				CloseFile();
	// Close files of this download, clear its list but save all other data
	// Replace files by specified ones, old one will be dropped
	void				AttachFile(CFragmentedFile* pFile);
	// Delete files of this download
	void				DeleteFile();
	// Flush unsaved data to disk
	bool				FlushFile();
	bool				ReadFile(uint64_t nOffset, void * pData, uint64_t nLength, uint64_t* pnRead = nullptr);
	bool				WriteFile(uint64_t nOffset, const void * pData, uint64_t nLength, uint64_t* pnWritten = nullptr);
	// File was hashed and verified in the Library
	virtual bool		OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);

	// Not supported
//	BOOL				AppendMetadata();
//	BOOL				AppendMetadataID3v1(HANDLE hFile, CXMLElement* pXML);

public:
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
};
