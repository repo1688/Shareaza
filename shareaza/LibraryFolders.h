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
	std::list< CLibraryFolder* > m_pFolders;

// Physical Folder Operations
public:
	CXMLElement*	CreateXML(const wchar_t* szRoot, bool bSharedOnly, XmlType nType) const;
	const std::list< CLibraryFolder* >& GetList() const { return m_pFolders; }
	intptr_t			GetFolderCount() const { return m_pFolders.size(); }
	CLibraryFolder*	GetFolder(const std::wstring& strPath) const;
	bool			CheckFolder(CLibraryFolder* pFolder, bool bRecursive = false) const;
	CLibraryFolder*	GetFolderByName(const wchar_t* pszName) const;
	CLibraryFolder*	AddFolder(const wchar_t* pszPath);
	CLibraryFolder*	AddFolder(const wchar_t* pszPath, bool bShared);
	CLibraryFolder*	IsFolderShared(const std::wstring& strPath) const;
	CLibraryFolder*	IsSubFolderShared(const std::wstring& strPath) const;
	void			Maintain();

// Ghost / file operations
	// Remove file from all folders
	bool			OnFileDelete(CLibraryFile* pFile, bool bDeleteGhost = false);
	// Remove all ghost files
	void			ClearGhosts(bool bAll = true);
	// Get total amount of ghost files

// Core
protected:
	void			Clear();
	bool			ThreadScan(const bool bForce = false);
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

	friend class CLibrary;
};

extern CLibraryFolders LibraryFolders;
