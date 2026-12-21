#pragma once

class CLibraryFolder;
class CLibraryFile;
class CXMLElement;

namespace tinyxml2 { class XMLElement; }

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
	CXMLElement*	CreateXML(const wchar_t* szRoot, BOOL bSharedOnly, XmlType nType) const;
	POSITION		GetFolderIterator() const;
	CLibraryFolder*	GetNextFolder(POSITION& pos) const;
	INT_PTR			GetFolderCount() const { return m_pFolders.size(); }
	CLibraryFolder*	GetFolder(const std::wstring& strPath) const;
	BOOL			CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive = FALSE) const;
	CLibraryFolder*	GetFolderByName(const wchar_t* pszName) const;
	CLibraryFolder*	AddFolder(const wchar_t* pszPath);
	CLibraryFolder*	AddFolder(const wchar_t* pszPath, BOOL bShared);
	BOOL			RemoveFolder(CLibraryFolder* pFolder);
	CLibraryFolder*	IsFolderShared(const std::wstring& strPath) const;
	CLibraryFolder*	IsSubFolderShared(const std::wstring& strPath) const;
	static bool		IsShareable(const std::wstring& strPath);
	void			Maintain();

// Ghost / file operations
	// Remove file from all folders
	BOOL			OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost = FALSE);
	// Remove all ghost files
	void			ClearGhosts(BOOL bAll = TRUE);
	// Get total amount of ghost files
	uint32_t			GetGhostCount() const;

// Core
protected:
	void			Clear();
	BOOL			ThreadScan(const BOOL bForce = FALSE);
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

	friend class CLibrary;
};

extern CLibraryFolders LibraryFolders;
