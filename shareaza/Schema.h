#pragma once

class CSchema;
class CSchemaChild;
class CXMLElement;

typedef const CSchema* CSchemaPtr;
typedef const CSchemaChild* CSchemaChildPtr;

#include "SchemaMember.h"

// 结果列配置的读写辅助（由原“列选择”对话框剥离出的无界面逻辑）。
class CSchemaColumns
{
public:
	static BOOL		LoadColumns(CSchemaPtr pSchema, CSchemaMemberList* pColumns);
	static BOOL		SaveColumns(CSchemaPtr pSchema, CSchemaMemberList* pColumns);
	static BOOL		ToggleColumnHelper(CSchemaPtr pSchema, CSchemaMemberList* pSource, CSchemaMemberList* pTarget, UINT nToggleID, BOOL bSave = FALSE);
};

class CSchema  
{
public:
	CSchema();
	~CSchema();
	
	enum Type { stAny = -1, stFile, stFolder };
	enum Availability { saDefault, saAdvanced, saSystem, saMax };
	
	Type		m_nType;
	std::wstring		m_sTitle;
	std::wstring		m_sPlural;
	std::wstring		m_sSingular;
	Availability m_nAvailability;
	BOOL		m_bPrivate;
	std::wstring		m_sDonkeyType;

	CListCompat< CSchemaMember* >	m_pMembers;
	CListCompat< std::wstring >		m_pExtends;
	CListCompat< CSchemaChildPtr >m_pContains;
	std::wstring		m_sDefaultColumns;
	std::wstring		m_sLibraryView;
	std::wstring		m_sHeaderTitle;
	std::wstring		m_sHeaderSubtitle;
	std::wstring		m_sTileLine1;
	std::wstring		m_sTileLine2;


	POSITION		GetFilterIterator() const;
	void			GetNextFilter(POSITION& pos, std::wstring& sType, BOOL& bResult) const;
	BOOL			FilterType(const wchar_t* pszFile) const;
	std::wstring			GetFilterSet() const;

	POSITION		GetMemberIterator() const;
	CSchemaMemberPtr GetNextMember(POSITION& pos) const;
	CSchemaMemberPtr GetMember(const wchar_t* pszName) const;
	INT_PTR			GetMemberCount() const;
	const CXMLElement* GetType(const CXMLElement* pRoot, const wchar_t* pszName) const;
	std::wstring			GetFirstMemberName() const;
	void			Clear();
	BOOL			Load(const wchar_t* pszName);
	CSchemaChildPtr	GetContained(const wchar_t* pszURI) const;
	std::wstring			GetContainedURI(Type nType) const;
	CXMLElement*	Instantiate(BOOL bNamespace = FALSE) const;
	BOOL			Validate(CXMLElement* pXML, BOOL bFix) const;
	std::wstring			GetIndexedWords(const CXMLElement* pXML) const;
	std::wstring			GetVisibleWords(const CXMLElement* pXML) const;
	void			ResolveTokens(std::wstring& str, CXMLElement* pXML) const;

protected:
	std::wstring			m_sURI;
	typedef CAtlMapCompat<std::wstring, BOOL> CSBMap;
	CSBMap			m_pTypeFilters;

	BOOL			LoadSchema(const wchar_t* pszFile);
	BOOL			LoadPrimary(const CXMLElement* pRoot, const CXMLElement* pType);
	BOOL			LoadDescriptor(const wchar_t* pszFile);
	void			LoadDescriptorTitles(const CXMLElement* pElement);
	void			LoadDescriptorMembers(const CXMLElement* pElement);
	void			LoadDescriptorTypeFilter(const CXMLElement* pElement);
	void			LoadDescriptorExtends(const CXMLElement* pElement);
	void			LoadDescriptorContains(const CXMLElement* pElement);
	void			LoadDescriptorHeaderContent(const CXMLElement* pElement);
	void			LoadDescriptorViewContent(const CXMLElement* pElement);

	CSchemaMember*	GetWritableMember(const wchar_t* pszName) const;

// Inlines
public:
	inline std::wstring GetURI() const
	{
		return m_sURI;
	}

	inline bool Equals(CSchemaPtr pSchema) const
	{
		return ( pSchema && ( ( this == pSchema ) || CheckURI( pSchema->m_sURI.c_str() ) ) );
	}

	inline bool CheckURI(const wchar_t* pszURI) const
	{
		if ( ! pszURI ) return false;
		if ( _wcsicmp( m_sURI.c_str(), pszURI ) == 0 ) return true;
		for ( auto it = m_pExtends.begin() ; it != m_pExtends.end() ; ++it )
		{
			if ( _wcsicmp( it->c_str(), pszURI ) == 0 ) return true;
		}
		return false;
	}

// Common Schemas
public:
	static const wchar_t*	uriApplication;
	static const wchar_t*	uriAudio;
	static const wchar_t*	uriArchive;
	static const wchar_t*	uriBook;
	static const wchar_t*	uriImage;
	static const wchar_t*	uriVideo;
	static const wchar_t*	uriROM;
	static const wchar_t*	uriDocument;
	static const wchar_t*	uriSpreadsheet;
	static const wchar_t*	uriPresentation;
	static const wchar_t*	uriCollection;
	static const wchar_t*	uriLibrary;
	static const wchar_t*	uriFolder;
	static const wchar_t*	uriCollectionsFolder;
	static const wchar_t*	uriFavouritesFolder;
	static const wchar_t*	uriSearchFolder;
	static const wchar_t*	uriAllFiles;
	static const wchar_t*	uriApplicationRoot;
	static const wchar_t*	uriApplicationAll;
	static const wchar_t*	uriBookRoot;
	static const wchar_t*	uriBookAll;
	static const wchar_t*	uriImageRoot;
	static const wchar_t*	uriImageAll;
	static const wchar_t*	uriImageAlbum;
	static const wchar_t*	uriMusicRoot;
	static const wchar_t*	uriMusicAll;
	static const wchar_t*	uriMusicAlbumCollection;
	static const wchar_t*	uriMusicArtistCollection;
	static const wchar_t*	uriMusicGenreCollection;
	static const wchar_t*	uriMusicAlbum;
	static const wchar_t*	uriMusicArtist;
	static const wchar_t*	uriMusicGenre;
	static const wchar_t*	uriVideoRoot;
	static const wchar_t*	uriVideoAll;
	static const wchar_t*	uriVideoSeriesCollection;
	static const wchar_t*	uriVideoSeries;
	static const wchar_t*	uriVideoFilmCollection;
	static const wchar_t*	uriVideoFilm;
	static const wchar_t*	uriVideoMusicCollection;
	static const wchar_t*	uriDocumentRoot;
	static const wchar_t*	uriDocumentAll;
	static const wchar_t*	uriGhostFolder;
	static const wchar_t*	uriComments;
	static const wchar_t*	uriBitTorrent;

private:
	CSchema(const CSchema&);
	CSchema& operator=(const CSchema&);
};

#define NO_VALUE		(L"(~ns~)")
#define MULTI_VALUE		(L"(~mt~)")
