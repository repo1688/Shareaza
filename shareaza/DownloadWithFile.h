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
	uint32_t			m_tReceived;
private:
	auto_ptr< CFragmentedFile >	m_pFile;// File(s)
	uint32_t			m_nFileError;		// Last file/disk error
	std::wstring			m_sFileError;		// More info about error

// Operations
public:
	virtual float		GetProgress() const;
	QWORD				GetVolumeComplete() const;
	QWORD				GetVolumeRemaining() const;
	uint32_t				GetTimeRemaining() const;
	std::wstring				GetDisplayName() const;
	BOOL				IsValid() const;
	BOOL				IsFileOpen() const;
	BOOL				IsComplete() const;
	BOOL				IsRemaining() const;
	BOOL				IsPositionEmpty(QWORD nOffset);
	BOOL				ClipUploadRange(QWORD nOffset, QWORD& nLength) const;
	BOOL				GetRandomRange(QWORD& nOffset, QWORD& nLength) const;
	bool				GetAvailableRanges( std::wstring& strRanges ) const;
	virtual BOOL		SubmitData(QWORD nOffset, LPBYTE pData, QWORD nLength);
	QWORD				EraseRange(QWORD nOffset, QWORD nLength);
	BOOL				SetSize(QWORD nSize);
	BOOL				MakeComplete();
	QWORD				InvalidateFileRange(QWORD nOffset, QWORD nLength);
	// Get list of all fragments which must be downloaded
	Fragments::List		GetFullFragmentList() const;
	// Get list of empty fragments
	Fragments::List		GetEmptyFragmentList() const;
	CFragmentedFile*	GetFile();
	BOOL				FindByPath(const std::wstring& sPath) const;
	uint32_t				GetFileCount() const;
	QWORD				GetOffset(uint32_t nIndex) const;
	QWORD				GetLength(uint32_t nIndex) const;
	std::wstring				GetPath(uint32_t nIndex) const;
	std::wstring				GetName(uint32_t nIndex) const;
	QWORD				GetCompleted(uint32_t nIndex) const;
	int32_t					SelectFile(CRazaSingleLock* pLock) const;
	uint32_t				GetFileError() const;
	const std::wstring&		GetFileErrorString() const;
	void				SetFileError(uint32_t nFileError, const wchar_t* szFileError);
	void				ClearFileError();
	// Set download new (and safe) name
	virtual bool		Rename(const std::wstring& strName);
	uint32_t				MoveFile(const wchar_t* pszDestination, LPPROGRESS_ROUTINE lpProgressRoutine = NULL, CDownloadTask* pTask = NULL);

protected:
	// Open files of this download
	BOOL				Open(const CShareazaFile* pFile);
	BOOL				Open(const CBTInfo& pBTInfo);
	// Close files of this download
	void				CloseFile();
	// Close files of this download, clear its list but save all other data
	void				ClearFile();
	// Replace files by specified ones, old one will be dropped
	void				AttachFile(CFragmentedFile* pFile);
	// Delete files of this download
	void				DeleteFile();
	// Flush unsaved data to disk
	BOOL				FlushFile();
	BOOL				ReadFile(QWORD nOffset, LPVOID pData, QWORD nLength, QWORD* pnRead = NULL);
	BOOL				WriteFile(QWORD nOffset, LPCVOID pData, QWORD nLength, QWORD* pnWritten = NULL);
	// File was hashed and verified in the Library
	virtual BOOL		OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);

	// Not supported
//	BOOL				AppendMetadata();
//	BOOL				AppendMetadataID3v1(HANDLE hFile, CXMLElement* pXML);

public:
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
};
