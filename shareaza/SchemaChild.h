#pragma once

class CSchema;
class CSchemaChild;
class CSchemaChildMap;
class CXMLElement;

typedef const CSchemaChildMap* CSchemaChildMapPtr;

#include "Schema.h"


class CSchemaChild
{
public:
	CSchemaChild(CSchemaPtr pSchema);
	~CSchemaChild();

	CSchema::Type	m_nType;
	std::wstring			m_sURI;

	inline INT_PTR GetCount() const { return m_pMap.size(); }

	BOOL		Load(const CXMLElement* pXML);
	BOOL		MemberCopy(CXMLElement* pLocal, CXMLElement* pRemote, BOOL bToRemote = FALSE, BOOL bAggressive = FALSE) const;

protected:
	CSchemaPtr					m_pSchema;
	CListCompat< CSchemaChildMapPtr >	m_pMap;

	void		Clear();

private:
	CSchemaChild(const CSchemaChild&);
	CSchemaChild& operator=(const CSchemaChild&);
};


class CSchemaChildMap
{
public:
	CSchemaChildMap();

	BOOL		m_bIdentity;
	std::wstring		m_sLocal;
	std::wstring		m_sRemote;

	BOOL		Load(const CXMLElement* pXML);

private:
	CSchemaChildMap(const CSchemaChildMap&);
	CSchemaChildMap& operator=(const CSchemaChildMap&);
};
