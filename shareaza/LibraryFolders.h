#pragma once

class CLibraryFolder;
class CLibraryFile;
class CXMLElement;

enum XmlType
{
	xmlDefault,		// Default
	xmlDC			// DC++ file listing
};


class CLibraryFolders : public CComObject
{
// Construction
public:
	CLibraryFolders();
	virtual ~CLibraryFolders();


// Attributes
protected:
	CListCompat< CLibraryFolder* > m_pFolders;

// Physical Folder Operations
public:
	CXMLElement*	CreateXML(LPCTSTR szRoot, BOOL bSharedOnly, XmlType nType) const;
	POSITION		GetFolderIterator() const;
	CLibraryFolder*	GetNextFolder(POSITION& pos) const;
	INT_PTR			GetFolderCount() const { return m_pFolders.size(); }
	CLibraryFolder*	GetFolder(const CString& strPath) const;
	BOOL			CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive = FALSE) const;
	CLibraryFolder*	GetFolderByName(LPCTSTR pszName) const;
	CLibraryFolder*	AddFolder(LPCTSTR pszPath);
	CLibraryFolder*	AddFolder(LPCTSTR pszPath, BOOL bShared);
	BOOL			RemoveFolder(CLibraryFolder* pFolder);
	CLibraryFolder*	IsFolderShared(const CString& strPath) const;
	CLibraryFolder*	IsSubFolderShared(const CString& strPath) const;
	static bool		IsShareable(const CString& strPath);
	void			Maintain();

// Ghost / file operations
	// Remove file from all folders
	BOOL			OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost = FALSE);
	// Remove all ghost files
	void			ClearGhosts(BOOL bAll = TRUE);
	// Get total amount of ghost files
	DWORD			GetGhostCount() const;

// Core
protected:
	void			Clear();
	BOOL			ThreadScan(const BOOL bForce = FALSE);
	void			Serialize(CArchive& ar, int32_t nVersion);

	friend class CLibrary;
};

extern CLibraryFolders LibraryFolders;
