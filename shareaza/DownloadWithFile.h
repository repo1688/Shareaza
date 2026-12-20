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
	DWORD			m_tReceived;
private:
	auto_ptr< CFragmentedFile >	m_pFile;// File(s)
	DWORD			m_nFileError;		// Last file/disk error
	CString			m_sFileError;		// More info about error

// Operations
public:
	virtual float		GetProgress() const;
	QWORD				GetVolumeComplete() const;
	QWORD				GetVolumeRemaining() const;
	DWORD				GetTimeRemaining() const;
	CString				GetDisplayName() const;
	BOOL				IsValid() const;
	BOOL				IsFileOpen() const;
	BOOL				IsComplete() const;
	BOOL				IsRemaining() const;
	BOOL				IsPositionEmpty(QWORD nOffset);
	BOOL				ClipUploadRange(QWORD nOffset, QWORD& nLength) const;
	BOOL				GetRandomRange(QWORD& nOffset, QWORD& nLength) const;
	bool				GetAvailableRanges( CString& strRanges ) const;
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
	BOOL				FindByPath(const CString& sPath) const;
	DWORD				GetFileCount() const;
	QWORD				GetOffset(DWORD nIndex) const;
	QWORD				GetLength(DWORD nIndex) const;
	CString				GetPath(DWORD nIndex) const;
	CString				GetName(DWORD nIndex) const;
	QWORD				GetCompleted(DWORD nIndex) const;
	int32_t					SelectFile(CRazaSingleLock* pLock) const;
	DWORD				GetFileError() const;
	const CString&		GetFileErrorString() const;
	void				SetFileError(DWORD nFileError, LPCTSTR szFileError);
	void				ClearFileError();
	// Set download new (and safe) name
	virtual bool		Rename(const CString& strName);
	DWORD				MoveFile(LPCTSTR pszDestination, LPPROGRESS_ROUTINE lpProgressRoutine = NULL, CDownloadTask* pTask = NULL);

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
	void				SerializeFile(CArchive& ar, int32_t nVersion);
	// File was hashed and verified in the Library
	virtual BOOL		OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);

	// Not supported
//	BOOL				AppendMetadata();
//	BOOL				AppendMetadataID3v1(HANDLE hFile, CXMLElement* pXML);

	virtual void	Serialize(CArchive& ar, int32_t nVersion);
};
