#pragma once

#include "Schema.h"


class CSchemaCache
{
public:
	CSchemaCache();
	~CSchemaCache();

	int32_t			Load();
	void		Clear();

	
	const std::unordered_map<std::wstring, CSchemaPtr, StringHashI, StringEqualI>& GetSchemas() const { return m_pURIs; }

	CSchemaPtr Get(const wchar_t* pszURI) const
	{
		if ( ! pszURI || ! *pszURI ) return NULL;
		auto it = m_pURIs.find( pszURI );
		return ( it != m_pURIs.end() ) ? it->second : NULL;
	}

	CSchemaPtr GuessByFilename(const wchar_t* pszFile) const
	{
		if ( ! pszFile || ! *pszFile )
			return NULL;

		const wchar_t* pszExt = PathFindExtension( pszFile );
		if ( ! *pszExt )
			return NULL;

		auto it = m_pTypeFilters.find( pszExt + 1 );
		return ( it != m_pTypeFilters.end() ) ? it->second : NULL;
	}

	CSchemaPtr Guess(const wchar_t* pszName) const
	{
		if ( ! pszName || ! *pszName ) return NULL;

		auto it = m_pNames.find( pszName );
		if ( it != m_pNames.end() ) return it->second;
		// A quick hack for Limewire documents schema
		if ( _wcsicmp( pszName, L"document" ) == 0 )
		{
			auto it2 = m_pNames.find( L"wordprocessing" );
			if ( it2 != m_pNames.end() ) return it2->second;
		}
		return NULL;
	}


	inline bool IsFilter(const std::wstring& sType) const
	{
		return m_pTypeFilters.find( sType ) != m_pTypeFilters.end();
	}

	// Detect schema and normilize resulting XML
	bool Normalize(CSchemaPtr& pSchema, CXMLElement*& pXML) const;

private:
	typedef std::unordered_map<std::wstring, CSchemaPtr, StringHashI, StringEqualI> CSSMap;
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
