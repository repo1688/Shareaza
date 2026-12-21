#include "StdAfx.h"
#include "Strings.h"
#include "XML.h"

#include <tinyxml2.h>

//////////////////////////////////////////////////////////////////////
// CXMLNode construction

CXMLNode::CXMLNode(CXMLElement* pParent, const wchar_t* pszName)
	: m_nNode	( xmlNode )
	, m_pParent	( pParent )
{
	if ( pszName )
	{
		assert( *pszName );
		m_sName = pszName;
	}
}

CXMLNode::~CXMLNode()
{
}

void CXMLNode::Delete()
{
	if ( this == NULL ) return;

	if ( m_pParent != NULL )
	{
		if ( m_nNode == xmlElement )
			m_pParent->RemoveElement( (CXMLElement*)this );
		else if ( m_nNode == xmlAttribute )
			m_pParent->RemoveAttribute( (CXMLAttribute*)this );
	}

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CXMLNode serialize


//////////////////////////////////////////////////////////////////////
// CXMLNode string helper

void CXMLNode::UniformString(std::wstring& str)
{
	// non-alphanumeric characters which will not be ignored
	static const wchar_t* pszOK = L"'-&/,;#()";

	str.erase( 0, str.find_first_not_of( L" \t\r\n" ) ), str.erase( str.find_last_not_of( L" \t\r\n" ) + 1 );
	BOOL bSpace = TRUE;

	for ( int32_t nPos = 0 ; nPos < str.length() ; nPos++ )
	{
		int32_t nChar = (int32_t)(uint16_t)str[  nPos  ];

		if ( nChar <= 32 )
		{
			if ( bSpace )
			{
				str = str.substr( 0,  nPos  ) + str.substr( (std::min)( size_t(  nPos + 1  ), str.size() ) );
				nPos--;
			}
			else
			{
				if ( nChar != 32 ) str[  nPos ] =  32 ;
				bSpace = TRUE;
			}
		}
		else if ( ! _istalnum( wchar_t( nChar ) ) && nChar < 0xC0 && _tcschr( pszOK, wchar_t( nChar ) ) == NULL )
		{
			if ( nPos == 0 || str[  nPos - 1  ] == ' ' )
				str = str.substr( 0,  nPos  ) + str.substr( (std::min)( size_t(  nPos + 1  ), str.size() ) );
			else
			{
				wchar_t* pszTemp = &str[ nPos ];
				pszTemp[ 0 ] = ' ';
				bSpace = TRUE;
			}
		}
		else
		{
			bSpace = FALSE;
		}
	}
}


//////////////////////////////////////////////////////////////////////
// CXMLElement construction

CXMLElement::CXMLElement(CXMLElement* pParent, const wchar_t* pszName) : CXMLNode( pParent, pszName )
{
	m_nNode = xmlElement;
}

CXMLElement::~CXMLElement()
{
	DeleteAllElements();
	DeleteAllAttributes();
}

CXMLElement* CXMLElement::AddElement(const wchar_t* pszName)
{
	CXMLElement* pElement = new CXMLElement( this, pszName );
	if ( ! pElement ) return NULL; // Out of memory
	m_pElements.push_back( pElement );
	return pElement;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement clone

CXMLElement* CXMLElement::Clone(CXMLElement* pParent) const
{
	CXMLElement* pClone = new CXMLElement( pParent, m_sName.c_str() );
	if ( ! pClone ) return NULL; // Out of memory

	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		CXMLAttribute* pAttribute = GetNextAttribute( pos )->Clone( pClone );
		if ( ! pAttribute ) return NULL; // Out of memory
		
		std::wstring strNameLC( pAttribute->m_sName );
		for ( auto& ch : strNameLC ) ch = towlower( ch );

		// Phase 3: CMap::Lookup → std::map::find + it->second
		auto itP = pClone->m_pAttributes.find( strNameLC );
		if ( itP != pClone->m_pAttributes.end() )
			delete itP->second;

		pClone->m_pAttributes[ strNameLC ] = pAttribute;
	}

	for ( POSITION pos = GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = GetNextElement( pos );
		pClone->m_pElements.push_back( pElement->Clone( pClone ) );
	}

	assert( pClone->m_sName.length() );
	pClone->m_sValue = m_sValue;

	return pClone;
}

CXMLElement* CXMLElement::Prefix(const std::wstring& sPrefix, CXMLElement* pParent) const
{
	CXMLElement* pCloned = Clone( pParent );
	if ( pCloned )
	{
		pCloned->SetName( ( sPrefix + pCloned->GetName() ).c_str() );

		for ( POSITION pos = pCloned->GetElementIterator() ; pos ; )
		{
			CXMLElement* pNode = pCloned->GetNextElement( pos );
			pNode->SetName( ( sPrefix + pNode->GetName() ).c_str() );
		}

		// 属性的 SetName 会在属性映射中移动条目（RemoveKey + SetAt），
		// 必须先快照指针再改名，避免迭代中修改映射导致重名项被二次加前缀或被跳过
		CListCompat< CXMLAttribute* > pAttributes;
		for ( POSITION pos = pCloned->GetAttributeIterator() ; pos ; )
			pAttributes.push_back( pCloned->GetNextAttribute( pos ) );

		for ( POSITION pos = pAttributes.GetHeadPosition() ; pos ; )
		{
			CXMLAttribute* pNode = pAttributes.GetNext( pos );
			pNode->SetName( ( sPrefix + pNode->GetName() ).c_str() );
		}
	}
	return pCloned;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement delete

void CXMLElement::DeleteAllElements()
{
	for ( POSITION pos = m_pElements.GetHeadPosition() ; pos ; )
	{
		delete m_pElements.GetNext( pos );
	}
	m_pElements.clear();
}

void CXMLElement::DeleteAllAttributes()
{
	// Phase 3: CMap POSITION 遍历 → range-for
	for ( auto& [name, pAttribute] : m_pAttributes )
	{
		delete pAttribute;
	}
	m_pAttributes.clear();
}

//////////////////////////////////////////////////////////////////////
// CXMLElement to string

std::wstring CXMLElement::ToString(BOOL bHeader, BOOL bNewline, BOOL bEncoding, TRISTATE bSnadalone) const
{
	std::wstring strXML;
	strXML.reserve( 256 );

	if ( bHeader )
	{
		strXML = L"<?xml version=\"1.0\"";
		
		if ( bEncoding )
			strXML += _PT(" encoding=\"utf-8\"");

		if ( bSnadalone == TRI_TRUE )
			strXML += _PT(" standalone=\"yes\"");
		else if ( bSnadalone == TRI_FALSE )
			strXML += _PT(" standalone=\"no\"");
		
		strXML += _PT("?>");
		
		if ( bNewline )
			strXML += _PT("\r\n");
	}

	ToString( strXML, bNewline );

	return strXML;
}

void CXMLElement::ToString(std::wstring& strXML, BOOL bNewline) const
{
	strXML += L'<';
	strXML += m_sName;

	POSITION pos = GetAttributeIterator();
	for ( ; pos ; )
	{
		strXML += L' ';
		const CXMLAttribute* pAttribute = GetNextAttribute( pos );
		pAttribute->ToString( strXML );
	}

	pos = GetElementIterator();

	if ( pos == NULL && m_sValue.empty() )
	{
		strXML += _PT("/>");
		if ( bNewline )
			strXML += _PT("\r\n");
		return;
	}

	strXML += L'>';
	if ( bNewline && pos )
		strXML += _PT("\r\n");

	while ( pos )
	{
		const CXMLElement* pElement = GetNextElement( pos );
		pElement->ToString( strXML, bNewline );
	}

	strXML += Escape( m_sValue );

	strXML += _PT("</");
	strXML += m_sName;
	strXML += L'>';
	if ( bNewline ) strXML += _PT("\r\n");
}

//////////////////////////////////////////////////////////////////////
// CXMLElement from string

// 原解析器对裸 '&' 宽容（按字面保留），而 tinyxml2 会尝试解码为实体导致文本损坏。
// 在 CDATA 之外预处理：不构成合法实体引用的 '&' 转义为 '&amp;'；
// 大小写变体的已知实体名（&AMP; 等）归一为小写（原 Unescape 用 _tcsnicmp 匹配）。
// 注意：&#xNN; 十六进制引用视为合法（原解析器会截断，此处为已接受的改进）。
static std::string SanitizeAmpersands(const char* pszIn, size_t nLength)
{
	static const char* pszKnown[] = { "amp;", "lt;", "gt;", "quot;", "apos;", "nbsp;" };

	std::string sOut;

	for ( size_t i = 0 ; i < nLength ; )
	{
		if ( ! strncmp( pszIn + i, "<![CDATA[", 9 ) )
		{
			const char* pszEnd = strstr( pszIn + i, "]]>" );
			const size_t nStop = pszEnd ? (size_t)(pszEnd + 3 - pszIn) : nLength;
			sOut.append( pszIn + i, (size_t)(nStop - i) );
			i = nStop;
			continue;
		}

		if ( pszIn[i] != '&' )
		{
			sOut += pszIn[i++];
			continue;
		}

		// 判断是否构成合法引用
		size_t j = i + 1;
		if ( j < nLength && pszIn[j] == '#' )
		{
			++j;
			const bool bHex = ( j < nLength && (pszIn[j] == 'x' || pszIn[j] == 'X') );
			if ( bHex ) ++j;
			const size_t nDigits0 = j;
			while ( j < nLength && (bHex ? isxdigit( (uint8_t)pszIn[j] ) : isdigit( (uint8_t)pszIn[j] )) )
				++j;
			if ( j > nDigits0 && j < nLength && pszIn[j] == ';' )
			{
				sOut.append( pszIn + i, (size_t)(j + 1 - i) );
				i = j + 1;
				continue;
			}
		}
		else
		{
			for ( int32_t k = 0 ; k < 6 ; k++ )
			{
				const size_t nName = strlen( pszKnown[k] );
				if ( nLength - (i + 1) >= nName && ! _strnicmp( pszIn + i + 1, pszKnown[k], nName ) )
				{
					sOut += '&';
					sOut.append( pszKnown[k], (size_t)nName );
					i = i + 1 + nName;
					goto next;
				}
			}
		}

		// 非法引用：按字面转义，与原解析器保留 '&' 的行为一致
		sOut += "&amp;";
		++i;
next:
		;
	}

	return sOut;
}

// 复刻原 Unescape() 对已解码文本的空白折叠规则：
// - 前导空白串丢弃；
// - 内部空白串折叠为单个 ' '（U+00A0 不算空白，原样保留）；
// - 末尾空白串在输出非空时留下单个 ' '。
static std::wstring FoldXMLText(const std::wstring& strIn)
{
	std::wstring strOut;
	const int32_t nLength = strIn.length();
	int32_t nPos = 0;

	while ( nPos < nLength )
	{
		const wchar_t nChar = strIn[  nPos  ];

		if ( IsSpaceW( nChar ) && nChar != 0xa0 )
		{
			if ( ! strOut.empty() ) strOut += L' ';
			while ( nPos < nLength && IsSpaceW( strIn[  nPos  ] ) && strIn[  nPos  ] != 0xa0 )
				nPos++;
			if ( nPos >= nLength ) break;
		}
		else
		{
			strOut += nChar;
			nPos++;
		}
	}

	return strOut;
}

// 将 tinyxml2 树构建为 CXMLElement DOM。
// 属性按文档序处理，重名时删除旧项再插入（保留最后一次出现的大小写与值），与原解析器一致。
static void BuildElementTree(const tinyxml2::XMLElement* pSrc, CXMLElement* pDst)
{
	for ( const tinyxml2::XMLAttribute* pAttr = pSrc->FirstAttribute(); pAttr ; pAttr = pAttr->Next() )
	{
		const std::wstring sName ( CA2W( pAttr->Name(), CP_UTF8 ) );
		const std::wstring sValue( FoldXMLText( std::wstring( CA2W( pAttr->Value(), CP_UTF8 ) ) ) );

		pDst->DeleteAttribute( sName.c_str() );
		pDst->AddAttribute( sName.c_str(), sValue.c_str() );
	}

	for ( const tinyxml2::XMLNode* pChild = pSrc->FirstChild(); pChild ; pChild = pChild->NextSibling() )
	{
		if ( const tinyxml2::XMLText* pText = pChild->ToText() )
		{
			// 普通文本与 CDATA 均按原规则折叠后拼接
			const std::wstring sSegment( FoldXMLText( std::wstring( CA2W( pText->Value() ? pText->Value() : "", CP_UTF8 ) ) ) );

			std::wstring sValue = pDst->GetValue();
			if ( ! sValue.empty() && sValue.back() != L' ' )
				sValue += L' ';
			sValue += sSegment;
			pDst->SetValue( sValue );
		}
		else if ( const tinyxml2::XMLElement* pSub = pChild->ToElement() )
		{
			CXMLElement* pElement = pDst->AddElement( std::wstring( CA2W( pSub->Name(), CP_UTF8 ) ).c_str() );
			if ( pElement )
				BuildElementTree( pSub, pElement );
		}
	}
}

CXMLElement* CXMLElement::FromString(const wchar_t* pszXML, BOOL bHeader, std::wstring* pEncoding)
{
	CXMLElement* pElement = NULL;

	try
	{
		const std::string sRaw( CW2A( pszXML, CP_UTF8 ) );
		const std::string sUTF8( SanitizeAmpersands( sRaw.c_str(), (size_t)sRaw.length() ) );

		tinyxml2::XMLDocument oDocument;

		if ( oDocument.Parse( sUTF8.c_str(), sUTF8.length() ) != tinyxml2::XML_SUCCESS )
			return NULL;

		// 声明必须是文档首个节点，与原解析器一致
		const tinyxml2::XMLNode* pFirst = oDocument.FirstChild();
		const tinyxml2::XMLDeclaration* pDeclaration = pFirst ? pFirst->ToDeclaration() : NULL;

		if ( bHeader && pDeclaration == NULL )
			return NULL;

		if ( pEncoding && pDeclaration && pDeclaration->Value() )
		{
			const std::wstring sDeclaration( CA2W( pDeclaration->Value(), CP_UTF8 ) );
			int32_t nEncoding = sDeclaration.find(  L"encoding=\""  );
			if ( nEncoding >= 0 )
			{
				nEncoding += 10;
				const int32_t nEnd = sDeclaration.find(  L'\"', nEncoding  );
				if ( nEnd > nEncoding )
					*pEncoding += sDeclaration.substr( (std::min)( size_t(  nEncoding ), sDeclaration.size() ),  nEnd - nEncoding  );
			}
		}

		const tinyxml2::XMLElement* pRoot = oDocument.RootElement();
		if ( pRoot == NULL )
			return NULL;

		pElement = new CXMLElement();
		pElement->SetName( CA2W( pRoot->Name(), CP_UTF8 ) );
		BuildElementTree( pRoot, pElement );
	}
	catch ( const CRazaException& )
	{
		delete pElement;
		pElement = NULL;
	}
	catch ( ... )
	{
		delete pElement;
		pElement = NULL;
	}

	return pElement;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement from bytes

CXMLElement* CXMLElement::FromBytes(uint8_t* pByte, uint32_t nByte, BOOL bHeader)
{
	std::wstring strXML;

	if ( nByte >= 2 && ( ( pByte[0] == 0xFE && pByte[1] == 0xFF ) || ( pByte[0] == 0xFF && pByte[1] == 0xFE ) ) )
	{
		nByte = nByte / 2 - 1;

		if ( pByte[0] == 0xFE && pByte[1] == 0xFF )
		{
			pByte += 2;

			for ( uint32_t nSwap = 0 ; nSwap < nByte ; nSwap ++ )
			{
				CHAR nTemp = pByte[ ( nSwap << 1 ) + 0 ];
				pByte[ ( nSwap << 1 ) + 0 ] = pByte[ ( nSwap << 1 ) + 1 ];
				pByte[ ( nSwap << 1 ) + 1 ] = nTemp;
			}
		}
		else
		{
			pByte += 2;
		}

		CopyMemory( ( strXML.resize( (std::max)( size_t( nByte ), strXML.size() ) ), &strXML[0] ), pByte, nByte * sizeof(wchar_t) );
		strXML.resize( nByte );
	}
	else
	{
		if ( nByte >= 3 && pByte[0] == 0xEF && pByte[1] == 0xBB && pByte[2] == 0xBF )
		{
			pByte += 3; nByte -= 3;
		}

		strXML = UTF8Decode( (const char*)pByte, nByte );
	}

	return FromString( strXML.c_str(), bHeader );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement from file

CXMLElement* CXMLElement::FromFile(const wchar_t* pszPath, BOOL bHeader)
{
	HANDLE hFile = CreateFile(	pszPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

	if ( hFile == INVALID_HANDLE_VALUE ) return NULL;

	CXMLElement* pXML = FromFile( hFile, bHeader );

	CloseHandle( hFile );

	return pXML;
}

CXMLElement* CXMLElement::FromFile(HANDLE hFile, BOOL bHeader)
{
	uint32_t nByte = GetFileSize( hFile, NULL );
	if ( nByte > 4096*1024 ) return FALSE;

	auto_array< uint8_t > pByte( new uint8_t[ nByte ] );

	if ( ! ReadFile( hFile, pByte.get(), nByte, (LPDWORD)&nByte, NULL ) ) return FALSE;

	return FromBytes( pByte.get(), nByte, bHeader );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement equality

BOOL CXMLElement::Equals(const CXMLElement* pXML) const
{
	if ( this == NULL || pXML == NULL ) return FALSE;
	if ( pXML == this ) return TRUE;

	if ( _wcsicmp( m_sName.c_str(), pXML->m_sName.c_str() ) != 0 ) return FALSE;
	if ( m_sValue != pXML->m_sValue ) return FALSE;

	if ( GetAttributeCount() != pXML->GetAttributeCount() ) return FALSE;
	if ( GetElementCount() != pXML->GetElementCount() ) return FALSE;

	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute1 = GetNextAttribute( pos );
		const CXMLAttribute* pAttribute2 = pXML->GetAttribute( pAttribute1->m_sName.c_str() );
		if ( pAttribute2 == NULL ) return FALSE;
		if ( ! pAttribute1->Equals( pAttribute2 ) ) return FALSE;
	}

	POSITION pos1 = GetElementIterator();
	POSITION pos2 = pXML->GetElementIterator();

	for ( ; pos1 && pos2 ; )
	{
		const CXMLElement* pElement1 = GetNextElement( pos1 );
		const CXMLElement* pElement2 = pXML->GetNextElement( pos2 );
		if ( pElement1 == NULL || pElement2 == NULL ) return FALSE;
		if ( ! pElement1->Equals( pElement2 ) ) return FALSE;
	}

	if ( pos1 != NULL || pos2 != NULL ) return FALSE;

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement Metadata merge

BOOL CXMLElement::Merge(const CXMLElement* pInput, BOOL bOverwrite)
{
	if ( ! this || ! pInput ) return FALSE;
	if ( this == pInput ) return TRUE;

	TRACE( "Merging   XML: %s\n", (const char*)CT2A( ToString( FALSE, FALSE ).c_str() ) );
	TRACE( "      and XML: %s\n", (const char*)CT2A( pInput->ToString( FALSE, FALSE ).c_str() ) );

	if ( _wcsicmp( m_sName.c_str(), pInput->m_sName.c_str() ) != 0 )
	{
		TRACE( "Failed to merge XML due different schemes \"%s\" and \"%s\".\n", (const char*)CT2A( m_sName.c_str() ), (const char*)CT2A( pInput->m_sName.c_str() ) );
		return FALSE;
	}

	BOOL bChanged = FALSE;

	for ( POSITION pos = pInput->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement	= pInput->GetNextElement( pos );
		CXMLElement* pTarget	= GetElementByName( pElement->m_sName.c_str() );

		if ( pTarget == NULL )
		{
			AddElement( pElement->Clone() );
			bChanged = TRUE;
		}
		else if ( pTarget->Merge( pElement, bOverwrite ) )
		{
			bChanged = TRUE;
		}
	}

	for ( POSITION pos = pInput->GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute	= pInput->GetNextAttribute( pos );
		CXMLAttribute* pTarget		= GetAttribute( pAttribute->m_sName.c_str() );

		if ( pTarget == NULL )
		{
			AddAttribute( pAttribute->Clone() );
			bChanged = TRUE;
		}
		else if ( bOverwrite && ! pTarget->Equals( pAttribute ) )
		{
			pTarget->SetValue( pAttribute->GetValue() );
			bChanged = TRUE;
		}
	}

	if ( bChanged )
	{
		TRACE( "resulting XML: %s\n", (const char*)CT2A( ToString( FALSE, FALSE ).c_str() ) );
	}
	else
	{
		TRACE( "resulting XML not changed.\n" );
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement recursive word accumulation

std::wstring CXMLElement::GetRecursiveWords() const
{
	std::wstring strWords;

	AddRecursiveWords( strWords );
	strWords.erase( 0, strWords.find_first_not_of( L" \t\r\n" ) );
	strWords.erase( strWords.find_last_not_of( L" \t\r\n" ) + 1 );

	return strWords;
}

void CXMLElement::AddRecursiveWords(std::wstring& strWords) const
{
	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute = GetNextAttribute( pos );
		std::wstring strText = pAttribute->GetName();

		if ( strText.find(  ':'  ) != std::wstring::npos ) continue;
		if ( _wcsicmp( strText.c_str(), L"SHA1" ) == 0 ) continue;	// NOTE: Shareaza Specific

		if ( strWords.length() ) strWords += ' ';
		strWords += pAttribute->GetValue();
	}

	for ( POSITION pos = GetElementIterator() ; pos ; )
	{
		GetNextElement( pos )->AddRecursiveWords( strWords );
	}

	if ( m_sValue.length() )
	{
		if ( strWords.length() ) strWords += ' ';
		strWords += m_sValue;
	}
}

//////////////////////////////////////////////////////////////////////
// CXMLElement serialize



//////////////////////////////////////////////////////////////////////
// CXMLAttribute construction

const wchar_t* CXMLAttribute::xmlnsSchema		= L"http://www.w3.org/2001/XMLSchema";
const wchar_t* CXMLAttribute::xmlnsInstance	= L"http://www.w3.org/2001/XMLSchema-instance";
const wchar_t* CXMLAttribute::schemaName		= L"xsi:noNamespaceSchemaLocation";

CXMLAttribute::CXMLAttribute(CXMLElement* pParent, const wchar_t* pszName) : CXMLNode( pParent, pszName )
{
	m_nNode = xmlAttribute;
}

CXMLAttribute::~CXMLAttribute()
{
}

CXMLAttribute* CXMLElement::AddAttribute(const wchar_t* pszName, const wchar_t* pszValue)
{
	assert( pszName && *pszName );

	CXMLAttribute* pAttribute = GetAttribute( pszName );

	if ( ! pAttribute )
	{
		pAttribute = new CXMLAttribute( this, pszName );
		if ( ! pAttribute )
			return NULL;

		std::wstring strNameLC( pszName );
		for ( auto& ch : strNameLC ) ch = towlower( ch );

		// Phase 3: CMap::Lookup → std::map::find
		auto itP = m_pAttributes.find( strNameLC );
		if ( itP != m_pAttributes.end() )
			delete itP->second;

		m_pAttributes[ strNameLC ] = pAttribute;
	}

	if ( pszValue ) pAttribute->SetValue( pszValue );

	return pAttribute;
}

CXMLAttribute* CXMLElement::AddAttribute(const wchar_t* pszName, int64_t nValue)
{
	std::wstring strValue;
	strValue = std::format( L"{}",  nValue  );
	return AddAttribute( pszName, strValue.c_str() );
}

CXMLAttribute* CXMLElement::AddAttribute(CXMLAttribute* pAttribute)
{
	if ( pAttribute->m_pParent ) return NULL;

	std::wstring strNameLC( pAttribute->m_sName );
	for ( auto& ch : strNameLC ) ch = towlower( ch );

	// Phase 3: CMap::Lookup → std::map::find
	auto itP = m_pAttributes.find( strNameLC );
	if ( itP != m_pAttributes.end() )
		delete itP->second;

	m_pAttributes[ strNameLC ] = pAttribute;

	pAttribute->m_pParent = this;
	return pAttribute;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute clone

CXMLAttribute* CXMLAttribute::Clone(CXMLElement* pParent) const
{
	CXMLAttribute* pClone = new CXMLAttribute( pParent, m_sName.c_str() );
	if ( ! pClone ) return NULL; // Out of memory
	assert( pClone->m_sName.length() );
	pClone->m_sValue = m_sValue;
	return pClone;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute to string

void CXMLAttribute::ToString(std::wstring& strXML) const
{
	strXML += m_sName + L"=\"" + Escape( m_sValue ) + L'\"';
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute equality

BOOL CXMLAttribute::Equals(const CXMLAttribute* pXML) const
{
	if ( this == NULL || pXML == NULL ) return FALSE;
	if ( pXML == this ) return TRUE;

	if ( _wcsicmp( m_sName.c_str(), pXML->m_sName.c_str() ) != 0 ) return FALSE;
	if ( m_sValue != pXML->m_sValue ) return FALSE;

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute serialize

