inline int32_t CXMLNode::GetType() const
{
	return m_nNode;
}

inline CXMLNode* CXMLNode::AsNode() const
{
	return (CXMLNode*)this;
}

inline CXMLElement* CXMLNode::AsElement() const
{
	return ( m_nNode == xmlElement ) ? (CXMLElement*)this : nullptr;
}

inline CXMLAttribute* CXMLNode::AsAttribute() const
{
	return ( m_nNode == xmlAttribute ) ? (CXMLAttribute*)this : nullptr;
}

//////////////////////////////////////////////////////////////////////
// CXMLNode parent access and delete

inline CXMLElement* CXMLNode::GetParent() const
{
	return m_pParent;
}

//////////////////////////////////////////////////////////////////////
// CXMLNode name access

inline std::wstring CXMLNode::GetName() const
{
	assert( ! m_sName.empty() );
	return m_sName;
}

inline void CXMLNode::SetName(const wchar_t* pszName)
{
	assert( pszName && *pszName );
	m_sName = pszName;
}

inline bool CXMLNode::IsNamed(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	if ( this == nullptr ) return false;
	return RazaStrICmp( m_sName.c_str(), pszName ) == 0;
}

//////////////////////////////////////////////////////////////////////
// CXMLNode value access

inline std::wstring CXMLNode::GetValue() const
{
	return m_sValue;
}

inline void CXMLNode::SetValue(const std::wstring& strValue)
{
	assert( ! m_sName.empty() );
	m_sValue = strValue;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement detach

inline CXMLElement* CXMLElement::Detach()
{
	if ( m_pParent ) m_pParent->RemoveElement( this );
	m_pParent = nullptr;
	return this;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement element access

inline CXMLElement* CXMLElement::AddElement(CXMLElement* pElement)
{
	if ( pElement->m_pParent ) return nullptr;
	m_pElements.push_back( pElement );
	pElement->m_pParent = this;
	return pElement;
}

inline intptr_t CXMLElement::GetElementCount() const
{
	return (intptr_t)m_pElements.size();
}

inline CXMLElement* CXMLElement::GetFirstElement() const
{
	if ( this == nullptr || m_pElements.empty() ) return nullptr;
	return m_pElements.front();
}

inline CXMLElement* CXMLElement::GetElementByName(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	for ( auto it = m_pElements.begin() ; it != m_pElements.end() ; ++it )
	{
		if ( RazaStrICmp( (*it)->GetName().c_str(), pszName ) == 0 ) return *it;
	}
	return nullptr;
}

inline CXMLElement* CXMLElement::GetElementByName(const wchar_t* pszName, bool bCreate)
{
	assert( pszName && *pszName );
	for ( auto it = m_pElements.begin() ; it != m_pElements.end() ; ++it )
	{
		if ( RazaStrICmp( (*it)->GetName().c_str(), pszName ) == 0 ) return *it;
	}

	return bCreate ? AddElement( pszName ) : nullptr;
}

inline void CXMLElement::RemoveElement(CXMLElement* pElement)
{
	auto it = std::find( m_pElements.begin(), m_pElements.end(), pElement );
	if ( it != m_pElements.end() )
		m_pElements.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement attribute access

inline int32_t CXMLElement::GetAttributeCount() const
{
	return (int32_t)m_pAttributes.size();
}

inline CXMLAttribute* CXMLElement::GetAttribute(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	std::wstring strNameLC( pszName );
	for ( wchar_t& ch : strNameLC ) ch = (wchar_t)towlower( ch );
	auto it = m_pAttributes.find( strNameLC );
	return ( it != m_pAttributes.end() ) ? it->second : nullptr;
}

inline std::wstring CXMLElement::GetAttributeValue(const wchar_t* pszName, const wchar_t* pszDefault) const
{
	assert( pszName && *pszName );
	if ( const CXMLAttribute* pAttribute = GetAttribute( pszName ) )
		return pAttribute->m_sValue;
	else if ( pszDefault )
		return pszDefault;
	else
		return std::wstring();
}

inline void CXMLElement::RemoveAttribute(CXMLAttribute* pAttribute)
{
	std::wstring strNameLC( pAttribute->m_sName );
	for ( wchar_t& ch : strNameLC ) ch = (wchar_t)towlower( ch );
	m_pAttributes.erase( strNameLC );
}

inline void CXMLElement::DeleteAttribute(const wchar_t* pszName)
{
	assert( pszName && *pszName );
	CXMLAttribute* pAttribute = GetAttribute( pszName );
	if ( pAttribute ) pAttribute->Delete();
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute name access

inline void CXMLAttribute::SetName(const wchar_t* pszName)
{
	assert( pszName && *pszName );
	if ( CXMLElement* pParent = m_pParent )
	{
		pParent->RemoveAttribute( this );
		m_pParent = nullptr;
		m_sName = pszName;
		pParent->AddAttribute( this );
	}
	else
		m_sName = pszName;
}
