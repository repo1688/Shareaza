#pragma once

#include "Schema.h"


class CSchemaCache
{
public:
	CSchemaCache();
	~CSchemaCache();

	int32_t			Load();
	void		Clear();

	POSITION GetIterator() const
	{
		return m_pURIs.GetStartPosition();
	}
	
	CSchemaPtr GetNext(POSITION& pos) const
	{
		CSchemaPtr pSchema;
		std::wstring strURI;
		m_pURIs.GetNextAssoc( pos, strURI, pSchema );
		return pSchema;
	}
	
	CSchemaPtr Get(const wchar_t* pszURI) const
	{
		if ( ! pszURI || ! *pszURI ) return NULL;

		CSchemaPtr pSchema;
		return m_pURIs.Lookup( pszURI, pSchema ) ? pSchema : NULL;
	}

	CSchemaPtr GuessByFilename(const wchar_t* pszFile) const
	{
		if ( ! pszFile || ! *pszFile )
			return NULL;

		const wchar_t* pszExt = PathFindExtension( pszFile );
		if ( ! *pszExt )
			return NULL;

		CSchemaPtr pSchema;
		return m_pTypeFilters.Lookup( pszExt + 1, pSchema ) ? pSchema : NULL;
	}

	CSchemaPtr Guess(const wchar_t* pszName) const
	{
		if ( ! pszName || ! *pszName ) return NULL;

		CSchemaPtr pSchema;
		return ( m_pNames.Lookup( pszName, pSchema ) ||
			// A quick hack for Limewire documents schema
			// ToDo: Remove it when the full schema mapping is ready
			( _tcsicmp( pszName, L"document" ) == 0 && m_pNames.Lookup( L"wordprocessing", pSchema ) )
			) ? pSchema : NULL;
	}

	std::wstring GetFilter(const wchar_t* pszURI) const;

	inline bool IsFilter(const std::wstring& sType) const
	{
		CSchemaPtr pSchema;
		return m_pTypeFilters.Lookup( sType, pSchema );
	}

	// Detect schema and normilize resulting XML
	bool Normalize(CSchemaPtr& pSchema, CXMLElement*& pXML) const;

private:
	typedef CAtlMapCompat<std::wstring, CSchemaPtr> CSSMap;
	CSSMap	m_pURIs;
	CSSMap	m_pNames;
	CSSMap	m_pTypeFilters;	// Combined "file type":"schema" map

	CSchemaCache(const CSchemaCache&);
	CSchemaCache& operator=(const CSchemaCache&);
};

extern CSchemaCache	SchemaCache;

// Compare two schema URIs with schema mapping
inline bool CheckURI(const std::wstring& strURI1, const wchar_t* szURI2)
{
	if ( _wcsicmp( strURI1.c_str(), szURI2 ) == 0 )
		return true;
	CSchemaPtr pSchema1 = SchemaCache.Get( strURI1.c_str() );
	if ( pSchema1 && pSchema1->CheckURI( szURI2 ) )
		return true;
	CSchemaPtr pSchema2 = SchemaCache.Get( szURI2 );
	if ( pSchema2 && pSchema2->CheckURI( strURI1.c_str() ) )
		return true;
	return false;
}
