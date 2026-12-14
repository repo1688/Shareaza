#pragma once

#include "Schema.h"


class CSchemaCache
{
public:
	CSchemaCache();
	~CSchemaCache();

	int			Load();
	void		Clear();

	POSITION GetIterator() const
	{
		return m_pURIs.GetStartPosition();
	}
	
	CSchemaPtr GetNext(POSITION& pos) const
	{
		CSchemaPtr pSchema;
		CString strURI;
		m_pURIs.GetNextAssoc( pos, strURI, pSchema );
		return pSchema;
	}
	
	CSchemaPtr Get(LPCTSTR pszURI) const
	{
		if ( ! pszURI || ! *pszURI ) return NULL;

		CSchemaPtr pSchema;
		return m_pURIs.Lookup( pszURI, pSchema ) ? pSchema : NULL;
	}

	CSchemaPtr GuessByFilename(LPCTSTR pszFile) const
	{
		if ( ! pszFile || ! *pszFile )
			return NULL;

		LPCTSTR pszExt = PathFindExtension( pszFile );
		if ( ! *pszExt )
			return NULL;

		CSchemaPtr pSchema;
		return m_pTypeFilters.Lookup( pszExt + 1, pSchema ) ? pSchema : NULL;
	}

	CSchemaPtr Guess(LPCTSTR pszName) const
	{
		if ( ! pszName || ! *pszName ) return NULL;

		CSchemaPtr pSchema;
		return ( m_pNames.Lookup( pszName, pSchema ) ||
			// A quick hack for Limewire documents schema
			// ToDo: Remove it when the full schema mapping is ready
			( _tcsicmp( pszName, L"document" ) == 0 && m_pNames.Lookup( L"wordprocessing", pSchema ) )
			) ? pSchema : NULL;
	}

	CString GetFilter(LPCTSTR pszURI) const;

	inline bool IsFilter(const CString& sType) const
	{
		CSchemaPtr pSchema;
		return m_pTypeFilters.Lookup( sType, pSchema );
	}

	// Detect schema and normilize resulting XML
	bool Normalize(CSchemaPtr& pSchema, CXMLElement*& pXML) const;

private:
	typedef CAtlMap< CString, CSchemaPtr, CStringElementTraitsI< CString > > CSSMap;
	CSSMap	m_pURIs;
	CSSMap	m_pNames;
	CSSMap	m_pTypeFilters;	// Combined "file type":"schema" map

	CSchemaCache(const CSchemaCache&);
	CSchemaCache& operator=(const CSchemaCache&);
};

extern CSchemaCache	SchemaCache;

// Compare two schema URIs with schema mapping
inline bool CheckURI(const CString& strURI1, LPCTSTR szURI2)
{
	if ( strURI1.CompareNoCase( szURI2 ) == 0 )
		return true;
	CSchemaPtr pSchema1 = SchemaCache.Get( strURI1 );
	if ( pSchema1 && pSchema1->CheckURI( szURI2 ) )
		return true;
	CSchemaPtr pSchema2 = SchemaCache.Get( szURI2 );
	if ( pSchema2 && pSchema2->CheckURI( strURI1 ) )
		return true;
	return false;
}
