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
	CXMLNode(CXMLElement* pParent = nullptr, const wchar_t* pszName = nullptr);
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
	bool			IsNamed(const wchar_t* pszName) const;
	std::wstring			GetValue() const;
	void			SetValue(const std::wstring& strValue);

	friend class	CXMLElement;
	friend class	CQuerySearch;
};


class CXMLElement : public CXMLNode
{
public:
	CXMLElement(CXMLElement* pParent = nullptr, const wchar_t* pszName = nullptr);
	virtual ~CXMLElement();

protected:
	std::list< CXMLElement* > m_pElements;
	std::map< std::wstring, CXMLAttribute* > m_pAttributes;

	void			AddRecursiveWords(std::wstring& strWords) const;
	void			ToString(std::wstring& strXML, bool bNewline) const;

public:
	const std::list< CXMLElement* >& GetElements() const { return m_pElements; }
	const std::map< std::wstring, CXMLAttribute* >& GetAttributes() const { return m_pAttributes; }

	CXMLElement*	Clone(CXMLElement* pParent = nullptr) const;
	// Clone element and then rename all elements and attributes by using specified prefix
	CXMLElement*	Prefix(const std::wstring& sPrefix, CXMLElement* pParent = nullptr) const;
	CXMLElement*	Detach();
	CXMLElement*	AddElement(const wchar_t* pszName);
	CXMLElement*	AddElement(CXMLElement* pElement);
	intptr_t			GetElementCount() const;
	CXMLElement*	GetFirstElement() const;
	CXMLElement*	GetElementByName(const wchar_t* pszName) const;
	CXMLElement*	GetElementByName(const wchar_t* pszName, bool bCreate);
	void			RemoveElement(CXMLElement* pElement);
	void			DeleteAllElements();
	CXMLAttribute*	AddAttribute(const wchar_t* pszName, const wchar_t* pszValue = nullptr);
	CXMLAttribute*	AddAttribute(const wchar_t* pszName, int64_t nValue);
	CXMLAttribute*	AddAttribute(CXMLAttribute* pAttribute);
	int32_t				GetAttributeCount() const;
	CXMLAttribute*	GetAttribute(const wchar_t* pszName) const;
	std::wstring			GetAttributeValue(const wchar_t* pszName, const wchar_t* pszDefault = nullptr) const;
	void			RemoveAttribute(CXMLAttribute* pAttribute);
	void			DeleteAttribute(const wchar_t* pszName);
	void			DeleteAllAttributes();
	std::wstring			ToString(bool bHeader = false, bool bNewline = false, bool bEncoding = false, TRISTATE bSnadalone = TRI_UNKNOWN) const;
	bool			Equals(const CXMLElement* pXML) const;
	// Add missing elements and attributes from pInput, preserve or overwrite existing
	bool			Merge(const CXMLElement* pInput, bool bOverwrite = false);

	static CXMLElement*	FromString(const wchar_t* pszXML, bool bHeader = false, std::wstring* pEncoding = nullptr);
	static CXMLElement* FromBytes(uint8_t* pByte, uint32_t nByte, bool bHeader = false);
	static CXMLElement* FromFile(const wchar_t* pszPath, bool bHeader = false);
	static CXMLElement* FromFile(uv_file hFile, bool bHeader = false);
};


class CXMLAttribute : public CXMLNode
{
public:
	CXMLAttribute(CXMLElement* pParent, const wchar_t* pszName = nullptr);
	virtual ~CXMLAttribute();

	static const wchar_t*	xmlnsSchema;
	static const wchar_t*	xmlnsInstance;
	static const wchar_t*	schemaName;

	CXMLAttribute*	Clone(CXMLElement* pParent = nullptr) const;
	void			ToString(std::wstring& strXML) const;
	bool			Equals(const CXMLAttribute* pXML) const;
	virtual void	SetName(const wchar_t* pszValue);
};

#include "XML.inl"
