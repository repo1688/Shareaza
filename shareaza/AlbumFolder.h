#pragma once

#include "Schema.h"

class CLibraryFile;
class CLibraryList;
class CXMLElement;


class CAlbumFolder
{
public:
	CAlbumFolder(CAlbumFolder* pParent = NULL, LPCTSTR pszSchemaURI = NULL, LPCTSTR pszName = NULL, BOOL bAutoDelete = FALSE);
	virtual ~CAlbumFolder();

	CString					m_sSchemaURI;
	CSchemaPtr				m_pSchema;
	CXMLElement*			m_pXML;
	CString					m_sName;
	BOOL					m_bExpanded;
	BOOL					m_bAutoDelete;
	CString					m_sBestView;
	DWORD					m_nUpdateCookie;
	DWORD					m_nSelectCookie;
	DWORD					m_nListCookie;
	Hashes::Guid			m_oGUID;

// Operations
public:
	void			AddFolder(CAlbumFolder* pFolder);
	CAlbumFolder*	AddFolder(LPCTSTR pszSchemaURI = NULL, LPCTSTR pszName = NULL, BOOL bAutoDelete = FALSE);
	POSITION		GetFolderIterator() const;
	CAlbumFolder*	GetNextFolder(POSITION& pos) const;
	CAlbumFolder*	GetParent() const;
	CAlbumFolder*	GetFolder(LPCTSTR pszName) const;
	CAlbumFolder*	GetFolderByURI(LPCTSTR pszURI) const;
	DWORD			GetFolderCount() const;
	BOOL			CheckFolder(CAlbumFolder* pFolder, BOOL bRecursive = FALSE) const;
	CAlbumFolder*	GetTarget(CSchemaMemberPtr pMember, LPCTSTR pszValue) const;
	CAlbumFolder*	FindFolder(const Hashes::Guid& oGUID);

	void			AddFile(CLibraryFile* pFile);
	POSITION		GetFileIterator() const;
	CLibraryFile*	GetNextFile(POSITION& pos) const;
	DWORD			GetFileCount(BOOL bRecursive = FALSE) const;
	QWORD			GetFileVolume(BOOL bRecursive = FALSE) const;
	DWORD			GetSharedCount(BOOL bRecursive = FALSE) const;
	void			RemoveFile(CLibraryFile* pFile);
	const CAlbumFolder*	FindFile(const CLibraryFile* pFile) const;
	int				GetFileList(CLibraryList* pList, BOOL bRecursive) const;

	void			Delete(BOOL bIfEmpty = FALSE);
	BOOL			SetMetadata(CXMLElement* pXML);
	BOOL			MetaFromFile(CLibraryFile* pFile);
	BOOL			MetaToFiles(BOOL bAggressive = FALSE);
	BOOL			OrganiseFile(CLibraryFile* pFile);
	CString			GetBestView() const;
	void			Serialize(CArchive& ar, int nVersion);
	bool			operator==(const CAlbumFolder& val) const;
	void			RenewGUID();
	bool			OnFolderDelete(CAlbumFolder* pFolder);
	void			OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost = FALSE);
	void			Clear();

protected:
	CAlbumFolder*			m_pParent;
	CListCompat< CAlbumFolder* >	m_pFolders;
	CListCompat< CLibraryFile* >	m_pFiles;

	CXMLElement*	CopyMetadata(CXMLElement* pMetadata) const;

private:
	CAlbumFolder(const CAlbumFolder&);
	CAlbumFolder& operator=(const CAlbumFolder&);
};
