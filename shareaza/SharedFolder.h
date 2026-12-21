#pragma once

#include "LibraryFolders.h"

class CLibraryList;
class CXMLElement;

namespace tinyxml2 { class XMLElement; }


class CLibraryFolder : public CComObject
{

public:
	CLibraryFolder(CLibraryFolder* pParent, const wchar_t* pszPath = L"" );
	virtual ~CLibraryFolder();

// Attributes
public:
	uint32_t			m_nUpdateCookie;
	uint32_t			m_nSelectCookie;
	CLibraryFolder*	m_pParent;
	std::wstring			m_sPath;
	const wchar_t*			m_sName;			// Points to name part of m_sPath
	BOOL			m_bExpanded;
	uint32_t			m_nFiles;
	QWORD			m_nVolume;

protected:
	typedef CAtlMapCompat<std::wstring, CLibraryFile*> CFileMap;
	typedef CAtlMapCompat<std::wstring, CLibraryFolder*> CFolderMap;

	uint32_t			m_nScanCookie;
	TRISTATE		m_bShared;
	CFileMap		m_pFiles;
	CFolderMap		m_pFolders;
	HANDLE			m_hMonitor;
	BOOL			m_bForceScan;		// TRUE - next scan forced (root folder only)
	BOOL			m_bOffline;			// TRUE - folder absent (root folder only)
	Hashes::Guid	m_oGUID;

// Operations
public:
	CXMLElement*	CreateXML(CXMLElement* pRoot, BOOL bSharedOnly, XmlType nType) const;
	POSITION		GetFolderIterator() const;
	CLibraryFolder*	GetNextFolder(POSITION& pos) const;
	CLibraryFolder*	GetFolderByName(const wchar_t* pszName) const;
	CLibraryFolder*	GetFolderByPath(const std::wstring& strPath) const;
	BOOL			CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive = FALSE) const;
	uint32_t			GetFolderCount() const;
	// Add new or get existing file
	CLibraryFile*	AddFile(const wchar_t* szName, BOOL& bNew);
	// Remove existing file recursively
	// Returns: TRUE - file found and removed, FALSE - not found
	BOOL			OnFileDelete(CLibraryFile* pRemovingFile);
	POSITION		GetFileIterator() const;
	CLibraryFile*	GetNextFile(POSITION& pos) const;
	CLibraryFile*	GetFile(const wchar_t* pszName) const;
	uint32_t			GetFileCount() const;
	uint32_t			GetFileList(CLibraryList* pList, BOOL bRecursive) const;
	uint32_t			GetSharedCount(BOOL bRecursive) const;
	std::wstring			GetRelativeName() const;

	void			Scan();
	BOOL			IsShared() const;
	// Set to TRUE if shared, to FALSE if not, and leave unchanged if unknown
	void			GetShared(BOOL& bShared) const;
	void			SetShared(TRISTATE bShared);
	BOOL			IsOffline() const;
	BOOL			SetOffline();
	BOOL			SetOnline();
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
	BOOL			ThreadScan(uint32_t nScanCookie = 0);
	// Manage filesystem change notification. Returns TRUE if changes detected.
	BOOL			IsChanged();
	void			OnDelete(TRISTATE bCreateGhost = TRI_UNKNOWN);
	void			OnFileRename(CLibraryFile* pFile);
	void			Maintain(BOOL bAdd);

protected:
	// Disable change notification monitor
	void			CloseMonitor();
	void			Clear();
	bool			operator==(const CLibraryFolder& val) const;
	void			RenewGUID();
};
