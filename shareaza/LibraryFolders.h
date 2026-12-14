#pragma once

class CLibraryFolder;
class CAlbumFolder;
class CLibraryFile;
class CCollectionFile;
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

	DECLARE_DYNAMIC(CLibraryFolders)

// Attributes
protected:
	CList< CLibraryFolder* > m_pFolders;
	CAlbumFolder*	m_pAlbumRoot;

// Physical Folder Operations
public:
	CXMLElement*	CreateXML(LPCTSTR szRoot, BOOL bSharedOnly, XmlType nType) const;
	POSITION		GetFolderIterator() const;
	CLibraryFolder*	GetNextFolder(POSITION& pos) const;
	INT_PTR			GetFolderCount() const { return m_pFolders.GetCount(); }
	CLibraryFolder*	GetFolder(const CString& strPath) const;
	BOOL			CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive = FALSE) const;
	CLibraryFolder*	GetFolderByName(LPCTSTR pszName) const;
	CLibraryFolder*	AddFolder(LPCTSTR pszPath);
	CLibraryFolder*	AddFolder(LPCTSTR pszPath, BOOL bShared);
	bool			AddSharedFolder(CListCtrl& oList);
	BOOL			RemoveFolder(CLibraryFolder* pFolder);
	CLibraryFolder*	IsFolderShared(const CString& strPath) const;
	CLibraryFolder*	IsSubFolderShared(const CString& strPath) const;
	static bool		IsShareable(const CString& strPath);
	void			Maintain();

// Virtual Album Operations
	CAlbumFolder*	GetAlbumRoot() const;
	BOOL			CheckAlbum(CAlbumFolder* pFolder) const;
	CAlbumFolder*	GetAlbumTarget(LPCTSTR pszSchemaURI, LPCTSTR pszMember, LPCTSTR pszValue) const;
	CAlbumFolder*	GetCollection(const Hashes::Sha1Hash& oSHA1);
	BOOL			MountCollection(const Hashes::Sha1Hash& oSHA1, CCollectionFile* pCollection);
	// Remove file from all albums and folders
	BOOL			OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost = FALSE);
	CAlbumFolder* 	CreateAlbumTree();
	// Remove all ghost files
	void			ClearGhosts(BOOL bAll = TRUE);
	// Get total amount of ghost files
	DWORD			GetGhostCount() const;

// Core
protected:
	void			Clear();
	BOOL			ThreadScan(const BOOL bForce = FALSE);
	void			Serialize(CArchive& ar, int nVersion);

// COM
protected:
	BEGIN_INTERFACE_PART(LibraryFolders, ILibraryFolders)
		DECLARE_DISPATCH()
		STDMETHOD(get_Application)(IApplication FAR* FAR* ppApplication);
		STDMETHOD(get_Library)(ILibrary FAR* FAR* ppLibrary);
		STDMETHOD(get__NewEnum)(IUnknown FAR* FAR* ppEnum);
		STDMETHOD(get_Item)(VARIANT vIndex, ILibraryFolder FAR* FAR* ppFolder);
		STDMETHOD(get_Count)(LONG FAR* pnCount);
	END_INTERFACE_PART(LibraryFolders)

	DECLARE_INTERFACE_MAP()

	friend class CLibrary;
};

extern CLibraryFolders LibraryFolders;
