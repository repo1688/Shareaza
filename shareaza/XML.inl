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
	return ( m_nNode == xmlElement ) ? (CXMLElement*)this : NULL;
}

inline CXMLAttribute* CXMLNode::AsAttribute() const
{
	return ( m_nNode == xmlAttribute ) ? (CXMLAttribute*)this : NULL;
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

inline BOOL CXMLNode::IsNamed(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	if ( this == NULL ) return FALSE;
	return _wcsicmp( m_sName.c_str(), pszName ) == 0;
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
	m_pParent = NULL;
	return this;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement element access

inline CXMLElement* CXMLElement::AddElement(CXMLElement* pElement)
{
	if ( pElement->m_pParent ) return NULL;
	m_pElements.push_back( pElement );
	pElement->m_pParent = this;
	return pElement;
}

inline INT_PTR CXMLElement::GetElementCount() const
{
	return (INT_PTR)m_pElements.size();
}

inline CXMLElement* CXMLElement::GetFirstElement() const
{
	if ( this == NULL || m_pElements.empty() ) return NULL;
	return m_pElements.front();
}

inline POSITION CXMLElement::GetElementIterator() const
{
	if ( m_pElements.empty() ) return NULL;
	auto pIt = new CListCompat<CXMLElement*>::const_iterator( m_pElements.begin() );
	return (POSITION)pIt;
}

inline CXMLElement* CXMLElement::GetNextElement(POSITION& pos) const
{
	auto pIt = (CListCompat<CXMLElement*>::const_iterator*)pos;
	if ( *pIt != m_pElements.end() )
	{
		CXMLElement* pElement = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pElements.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return pElement;
	}
	delete pIt;
	pos = NULL;
	return NULL;
}

inline CXMLElement* CXMLElement::GetElementByName(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	for ( auto it = m_pElements.begin() ; it != m_pElements.end() ; ++it )
	{
		if ( _wcsicmp( (*it)->GetName().c_str(), pszName ) == 0 ) return *it;
	}
	return NULL;
}

inline CXMLElement* CXMLElement::GetElementByName(const wchar_t* pszName, BOOL bCreate)
{
	assert( pszName && *pszName );
	for ( auto it = m_pElements.begin() ; it != m_pElements.end() ; ++it )
	{
		if ( _wcsicmp( (*it)->GetName().c_str(), pszName ) == 0 ) return *it;
	}

	return bCreate ? AddElement( pszName ) : NULL;
}

inline void CXMLElement::RemoveElement(CXMLElement* pElement)
{
	auto it = std::find( m_pElements.begin(), m_pElements.end(), pElement );
	if ( it != m_pElements.end() )
		m_pElements.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement attribute access

// Phase 3: CMap -> std::map, POSITION hack uses heap-allocated const_iterator
inline int32_t CXMLElement::GetAttributeCount() const
{
	return (int32_t)m_pAttributes.size();
}

inline POSITION CXMLElement::GetAttributeIterator() const
{
	auto pIt = new decltype(m_pAttributes)::const_iterator( m_pAttributes.begin() );
	return (POSITION)pIt;
}

inline CXMLAttribute* CXMLElement::GetNextAttribute(POSITION& pos) const
{
	auto pIt = (decltype(m_pAttributes)::const_iterator*)pos;
	if ( *pIt != m_pAttributes.end() )
	{
		CXMLAttribute* pAttribute = (*pIt)->second;
		++(*pIt);
		if ( *pIt == m_pAttributes.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return pAttribute;
	}
	delete pIt;
	pos = NULL;
	return NULL;
}

inline CXMLAttribute* CXMLElement::GetAttribute(const wchar_t* pszName) const
{
	assert( pszName && *pszName );
	std::wstring strNameLC( pszName );
	for ( wchar_t& ch : strNameLC ) ch = (wchar_t)towlower( ch );
	auto it = m_pAttributes.find( strNameLC );
	return ( it != m_pAttributes.end() ) ? it->second : NULL;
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

inline void CXMLElement::DeleteAttribute(LPCTSTR pszName)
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
		m_pParent = NULL;
		m_sName = pszName;
		pParent->AddAttribute( this );
	}
	else
		m_sName = pszName;
}
