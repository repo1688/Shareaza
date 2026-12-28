#pragma once

namespace tinyxml2 { class XMLDocument; }

// Native tinyxml2 document load/save helpers (replace duplicated lambda wrappers)
tinyxml2::XMLDocument* LoadXMLDocument(const std::wstring& sPath);
bool SaveXMLDocument(tinyxml2::XMLDocument& oDoc, const std::wstring& sPath);

class CXMLNode;
class CXMLElement;
class CXMLAttribute;


class CXMLNode
{
public:
	CXMLNode(CXMLElement* pParent = NULL, const wchar_t* pszName = NULL);
	virtual ~CXMLNode();

protected:
	int32_t				m_nNode;
	CXMLElement*	m_pParent;
	std::wstring			m_sName;
	std::wstring			m_sValue;

	enum { xmlNode, xmlElement, xmlAttribute };


public:
	int32_t				GetType() const;
	CXMLNode*		AsNode() const;
	CXMLElement*	AsElement() const;
	CXMLAttribute*	AsAttribute() const;
	CXMLElement*	GetParent() const;
	void			Delete();
	std::wstring			GetName() const;
	virtual void	SetName(const wchar_t* pszValue);
	BOOL			IsNamed(const wchar_t* pszName) const;
	std::wstring			GetValue() const;
	void			SetValue(const std::wstring& strValue);

	friend class	CXMLElement;
	friend class	CQuerySearch;
};


class CXMLElement : public CXMLNode
{
public:
	CXMLElement(CXMLElement* pParent = NULL, const wchar_t* pszName = NULL);
	virtual ~CXMLElement();

protected:
	CListCompat< CXMLElement* > m_pElements;
	// Phase 3: CMap<CString,...> → std::map<CString, CXMLAttribute*>（CString 有 operator<）
	std::map< std::wstring, CXMLAttribute* > m_pAttributes;

	void			AddRecursiveWords(std::wstring& strWords) const;
	void			ToString(std::wstring& strXML, BOOL bNewline) const;

public:
	CXMLElement*	Clone(CXMLElement* pParent = NULL) const;
	// Clone element and then rename all elements and attributes by using specified prefix
	CXMLElement*	Prefix(const std::wstring& sPrefix, CXMLElement* pParent = NULL) const;
	CXMLElement*	Detach();
	CXMLElement*	AddElement(const wchar_t* pszName);
	CXMLElement*	AddElement(CXMLElement* pElement);
	INT_PTR			GetElementCount() const;
	CXMLElement*	GetFirstElement() const;
	POSITION		GetElementIterator() const;
	CXMLElement*	GetNextElement(POSITION& pos) const;
	CXMLElement*	GetElementByName(const wchar_t* pszName) const;
	CXMLElement*	GetElementByName(const wchar_t* pszName, BOOL bCreate);
	void			RemoveElement(CXMLElement* pElement);
	void			DeleteAllElements();
	CXMLAttribute*	AddAttribute(const wchar_t* pszName, const wchar_t* pszValue = NULL);
	CXMLAttribute*	AddAttribute(const wchar_t* pszName, int64_t nValue);
	CXMLAttribute*	AddAttribute(CXMLAttribute* pAttribute);
	int32_t				GetAttributeCount() const;
	POSITION		GetAttributeIterator() const;
	CXMLAttribute*	GetNextAttribute(POSITION& pos) const;
	CXMLAttribute*	GetAttribute(const wchar_t* pszName) const;
	std::wstring			GetAttributeValue(const wchar_t* pszName, const wchar_t* pszDefault = NULL) const;
	void			RemoveAttribute(CXMLAttribute* pAttribute);
	void			DeleteAttribute(const wchar_t* pszName);
	void			DeleteAllAttributes();
	std::wstring			ToString(BOOL bHeader = FALSE, BOOL bNewline = FALSE, BOOL bEncoding = FALSE, TRISTATE bSnadalone = TRI_UNKNOWN) const;
	BOOL			Equals(const CXMLElement* pXML) const;
	// Add missing elements and attributes from pInput, preserve or overwrite existing
	BOOL			Merge(const CXMLElement* pInput, BOOL bOverwrite = FALSE);

	static CXMLElement*	FromString(const wchar_t* pszXML, BOOL bHeader = FALSE, std::wstring* pEncoding = NULL);
	static CXMLElement* FromBytes(uint8_t* pByte, uint32_t nByte, BOOL bHeader = FALSE);
	static CXMLElement* FromFile(const wchar_t* pszPath, BOOL bHeader = FALSE);
	static CXMLElement* FromFile(HANDLE hFile, BOOL bHeader = FALSE);
};


class CXMLAttribute : public CXMLNode
{
public:
	CXMLAttribute(CXMLElement* pParent, const wchar_t* pszName = NULL);
	virtual ~CXMLAttribute();

	static const wchar_t*	xmlnsSchema;
	static const wchar_t*	xmlnsInstance;
	static const wchar_t*	schemaName;

	CXMLAttribute*	Clone(CXMLElement* pParent = NULL) const;
	void			ToString(std::wstring& strXML) const;
	BOOL			Equals(const CXMLAttribute* pXML) const;
	virtual void	SetName(const wchar_t* pszValue);
};

#include "XML.inl"
