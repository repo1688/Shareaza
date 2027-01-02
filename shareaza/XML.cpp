#include "StdAfx.h"

#include "Strings.h"

#include "ValueConv.h"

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

	if ( this == nullptr ) return;

	if ( m_pParent != nullptr )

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

	if ( ! pElement ) return nullptr; // Out of memory

	m_pElements.push_back( pElement );

	return pElement;

}

//////////////////////////////////////////////////////////////////////

// CXMLElement clone

CXMLElement* CXMLElement::Clone(CXMLElement* pParent) const

{

	CXMLElement* pClone = new CXMLElement( pParent, m_sName.c_str() );

	if ( ! pClone ) return nullptr; // Out of memory

	for ( auto pos = m_pAttributes.begin() ; pos != m_pAttributes.end() ; )

	{

		CXMLAttribute* pAttribute = (pos++)->second->Clone( pClone );

		if ( ! pAttribute ) return nullptr; // Out of memory

		std::wstring strNameLC( pAttribute->m_sName );

		for ( auto& ch : strNameLC ) ch = RazaToLower16( ch );

		// Phase 3: CMap::Lookup → std::map::find + it->second

		auto itP = pClone->m_pAttributes.find( strNameLC );

		if ( itP != pClone->m_pAttributes.end() )

			delete itP->second;

		pClone->m_pAttributes[ strNameLC ] = pAttribute;

	}

	for ( auto pos = m_pElements.begin() ; pos != m_pElements.end() ; )

	{

		const CXMLElement* pElement = *pos++;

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

		for ( auto pos = pCloned->GetElements().begin() ; pos != pCloned->GetElements().end() ; )

		{

			CXMLElement* pNode = *pos++;

			pNode->SetName( ( sPrefix + pNode->GetName() ).c_str() );

		}

		// 属性的 SetName 会在属性映射中移动条目（RemoveKey + SetAt），

		// 必须先快照指针再改名，避免迭代中修改映射导致重名项被二次加前缀或被跳过

		std::list< CXMLAttribute* > pAttributes;

		for ( auto pos = pCloned->GetAttributes().begin() ; pos != pCloned->GetAttributes().end() ; )

			pAttributes.push_back( (pos++)->second );

		for ( CXMLAttribute* pNode : pAttributes )

		{

			pNode->SetName( ( sPrefix + pNode->GetName() ).c_str() );

		}

	}

	return pCloned;

}

//////////////////////////////////////////////////////////////////////

// CXMLElement delete

void CXMLElement::DeleteAllElements()

{

	for ( CXMLElement* pElement : m_pElements )

	{

		delete pElement;

	}

	m_pElements.clear();

}

void CXMLElement::DeleteAllAttributes()

{

	for ( auto& [name, pAttribute] : m_pAttributes )

	{

		delete pAttribute;

	}

	m_pAttributes.clear();

}

//////////////////////////////////////////////////////////////////////

// CXMLElement to string

std::wstring CXMLElement::ToString(bool bHeader, bool bNewline, bool bEncoding, TRISTATE bSnadalone) const

{

	std::wstring strXML;

	strXML.reserve( 256 );

	if ( bHeader )

	{

		strXML = L"<?xml version=\"1.0\"";

		if ( bEncoding )

			strXML += L" encoding=\"utf-8\"";

		if ( bSnadalone == TRI_TRUE )

			strXML += L" standalone=\"yes\"";

		else if ( bSnadalone == TRI_FALSE )

			strXML += L" standalone=\"no\"";

		strXML += L"?>";

		if ( bNewline )

			strXML += L"\r\n";

	}

	ToString( strXML, bNewline );

	return strXML;

}

void CXMLElement::ToString(std::wstring& strXML, bool bNewline) const

{

	strXML += L'<';

	strXML += m_sName;

	for ( auto pos = m_pAttributes.begin() ; pos != m_pAttributes.end() ; )

	{

		strXML += L' ';

		const CXMLAttribute* pAttribute = (pos++)->second;

		pAttribute->ToString( strXML );

	}

	auto pos = m_pElements.begin();

	if ( m_pElements.empty() && m_sValue.empty() )

	{

		strXML += L"/>";

		if ( bNewline )

			strXML += L"\r\n";

		return;

	}

	strXML += L'>';

	if ( bNewline && ! m_pElements.empty() )

		strXML += L"\r\n";

	while ( pos != m_pElements.end() )

	{

		const CXMLElement* pElement = *pos++;

		pElement->ToString( strXML, bNewline );

	}

	strXML += Escape( m_sValue );

	strXML += L"</";

	strXML += m_sName;

	strXML += L'>';

	if ( bNewline ) strXML += L"\r\n";

}

//////////////////////////////////////////////////////////////////////

// CXMLElement from string

// 原解析器对裸 '&' 宽容（按字面保留），而 tinyxml2 会尝试解码为实体导致文本损坏。

// 在 CDATA 之外预处理：不构成合法实体引用的 '&' 转义为 '&amp;'；

// 大小写变体的已知实体名（&AMP; 等）归一为小写（原 Unescape 用 _wcsnicmp 匹配）。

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

				if ( nLength - (i + 1) >= nName && ! RazaStrNICmp( pszIn + i + 1, pszKnown[k], nName ) )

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

		const std::wstring sName ( UTF8Decode(pAttr->Name()) );

		const std::wstring sValue( FoldXMLText( std::wstring( UTF8Decode(pAttr->Value()) ) ) );

		pDst->DeleteAttribute( sName.c_str() );

		pDst->AddAttribute( sName.c_str(), sValue.c_str() );

	}

	for ( const tinyxml2::XMLNode* pChild = pSrc->FirstChild(); pChild ; pChild = pChild->NextSibling() )

	{

		if ( const tinyxml2::XMLText* pText = pChild->ToText() )

		{

			// 普通文本与 CDATA 均按原规则折叠后拼接

			const std::wstring sSegment( FoldXMLText( std::wstring( UTF8Decode(pText->Value() ? pText->Value() : "") ) ) );

			std::wstring sValue = pDst->GetValue();

			if ( ! sValue.empty() && sValue.back() != L' ' )

				sValue += L' ';

			sValue += sSegment;

			pDst->SetValue( sValue );

		}

		else if ( const tinyxml2::XMLElement* pSub = pChild->ToElement() )

		{

			CXMLElement* pElement = pDst->AddElement( std::wstring( UTF8Decode(pSub->Name()) ).c_str() );

			if ( pElement )

				BuildElementTree( pSub, pElement );

		}

	}

}

CXMLElement* CXMLElement::FromString(const wchar_t* pszXML, bool bHeader, std::wstring* pEncoding)

{

	CXMLElement* pElement = nullptr;

	try

	{

		const std::string sRaw( UTF8Encode(pszXML) );

		const std::string sUTF8( SanitizeAmpersands( sRaw.c_str(), (size_t)sRaw.length() ) );

		tinyxml2::XMLDocument oDocument;

		if ( oDocument.Parse( sUTF8.c_str(), sUTF8.length() ) != tinyxml2::XML_SUCCESS )

			return nullptr;

		// 声明必须是文档首个节点，与原解析器一致

		const tinyxml2::XMLNode* pFirst = oDocument.FirstChild();

		const tinyxml2::XMLDeclaration* pDeclaration = pFirst ? pFirst->ToDeclaration() : nullptr;

		if ( bHeader && pDeclaration == nullptr )

			return nullptr;

		if ( pEncoding && pDeclaration && pDeclaration->Value() )

		{

			const std::wstring sDeclaration( UTF8Decode(pDeclaration->Value()) );

			int32_t nEncoding = sDeclaration.find(  L"encoding=\""  );

			if ( nEncoding >= 0 )

			{

				nEncoding += 10;

				const int32_t nEnd = sDeclaration.find(  L'\"', nEncoding  );

				if ( nEnd > nEncoding )

					*pEncoding += sDeclaration.substr( std::min( size_t(  nEncoding ), sDeclaration.size() ),  nEnd - nEncoding  );

			}

		}

		const tinyxml2::XMLElement* pRoot = oDocument.RootElement();

		if ( pRoot == nullptr )

			return nullptr;

		pElement = new CXMLElement();

		pElement->SetName( UTF8Decode(pRoot->Name()).c_str() );

		BuildElementTree( pRoot, pElement );

		return pElement;	// Ownership transferred to the caller

	}

	catch ( const CRazaException& )

	{

		delete pElement;

		return nullptr;

	}

	catch ( ... )

	{

		delete pElement;

		return nullptr;

	}

}

//////////////////////////////////////////////////////////////////////

// CXMLElement from bytes

CXMLElement* CXMLElement::FromBytes(uint8_t* pByte, uint32_t nByte, bool bHeader)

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

				char nTemp = pByte[ ( nSwap << 1 ) + 0 ];

				pByte[ ( nSwap << 1 ) + 0 ] = pByte[ ( nSwap << 1 ) + 1 ];

				pByte[ ( nSwap << 1 ) + 1 ] = nTemp;

			}

		}

		else

		{

			pByte += 2;

		}

		std::memcpy( ( strXML.resize( std::max( size_t( nByte ), strXML.size() ) ), &strXML[0] ), pByte, nByte * sizeof(wchar_t) );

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

CXMLElement* CXMLElement::FromFile(const wchar_t* pszPath, bool bHeader)

{

	uv_file hFile;
	{ uv_fs_t oFs119 = {}; hFile = uv_fs_open( nullptr, &oFs119, RazaUtf16ToUtf8( pszPath ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs119 ); }

	if ( hFile == -1 ) return nullptr;

	CXMLElement* pXML = FromFile( hFile, bHeader );

	{ uv_fs_t oFs120 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs120, hFile, nullptr ); uv_fs_req_cleanup( &oFs120 ); } }

	return pXML;

}

CXMLElement* CXMLElement::FromFile(uv_file hFile, bool bHeader)

{

	int64_t nSize;
	{ uv_fs_t oFs121 = {}; const int nRes121 = uv_fs_fstat( nullptr, &oFs121, hFile, nullptr ); nSize = nRes121 < 0 ? -1 : static_cast< int64_t >( oFs121.statbuf.st_size ); uv_fs_req_cleanup( &oFs121 ); }

	if ( nSize < 0 || nSize > 4096*1024 ) return nullptr;

	uint32_t nByte = static_cast< uint32_t >( nSize );

	std::vector< uint8_t > pByte( nByte );

	int64_t nRead;
	{ uv_fs_t oFs122 = {}; uv_buf_t oBuf122 = uv_buf_init( reinterpret_cast< char* >( pByte.data() ), static_cast< unsigned int >( nByte ) ); nRead = ( (hFile) < 0 || (nByte) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs122, hFile, &oBuf122, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs122 ); }

	if ( nRead < 0 ) return nullptr;

	return FromBytes( pByte.data(), static_cast< uint32_t >( nRead ), bHeader );

}

//////////////////////////////////////////////////////////////////////

// CXMLElement equality

bool CXMLElement::Equals(const CXMLElement* pXML) const

{

	if ( this == nullptr || pXML == nullptr ) return false;

	if ( pXML == this ) return true;

	if ( RazaStrICmp( m_sName.c_str(), pXML->m_sName.c_str() ) != 0 ) return false;

	if ( m_sValue != pXML->m_sValue ) return false;

	if ( GetAttributeCount() != pXML->GetAttributeCount() ) return false;

	if ( GetElementCount() != pXML->GetElementCount() ) return false;

	for ( auto pos = m_pAttributes.begin() ; pos != m_pAttributes.end() ; )

	{

		const CXMLAttribute* pAttribute1 = (pos++)->second;

		const CXMLAttribute* pAttribute2 = pXML->GetAttribute( pAttribute1->m_sName.c_str() );

		if ( pAttribute2 == nullptr ) return false;

		if ( ! pAttribute1->Equals( pAttribute2 ) ) return false;

	}

	auto pos1 = m_pElements.begin();

	auto pos2 = pXML->GetElements().begin();

	for ( ; pos1 != m_pElements.end() && pos2 != pXML->m_pElements.end() ; )

	{

		const CXMLElement* pElement1 = *pos1++;

		const CXMLElement* pElement2 = *pos2++;

		if ( pElement1 == nullptr || pElement2 == nullptr ) return false;

		if ( ! pElement1->Equals( pElement2 ) ) return false;

	}

	return true;

}

//////////////////////////////////////////////////////////////////////

// CXMLElement Metadata merge

bool CXMLElement::Merge(const CXMLElement* pInput, bool bOverwrite)

{

	if ( ! this || ! pInput ) return false;

	if ( this == pInput ) return true;

	#ifndef NDEBUG
	fprintf( stderr, "Merging   XML: %s\n", AnsiEncode(ToString( false, false ).c_str()).c_str() );
	#else
	;
	#endif

	#ifndef NDEBUG
	fprintf( stderr, "      and XML: %s\n", AnsiEncode(pInput->ToString( false, false ).c_str()).c_str() );
	#else
	;
	#endif

	if ( RazaStrICmp( m_sName.c_str(), pInput->m_sName.c_str() ) != 0 )

	{

		#ifndef NDEBUG
		fprintf( stderr, "Failed to merge XML due different schemes \"%s\" and \"%s\".\n", AnsiEncode(m_sName.c_str()).c_str(), AnsiEncode(pInput->m_sName.c_str()).c_str() );
		#else
		;
		#endif

		return false;

	}

	bool bChanged = false;

	for ( auto pos = pInput->GetElements().begin() ; pos != pInput->GetElements().end() ; )

	{

		const CXMLElement* pElement	= *pos++;

		CXMLElement* pTarget	= GetElementByName( pElement->m_sName.c_str() );

		if ( pTarget == nullptr )

		{

			AddElement( pElement->Clone() );

			bChanged = true;

		}

		else if ( pTarget->Merge( pElement, bOverwrite ) )

		{

			bChanged = true;

		}

	}

	for ( auto pos = pInput->GetAttributes().begin() ; pos != pInput->GetAttributes().end() ; )

	{

		const CXMLAttribute* pAttribute	= (pos++)->second;

		CXMLAttribute* pTarget		= GetAttribute( pAttribute->m_sName.c_str() );

		if ( pTarget == nullptr )

		{

			AddAttribute( pAttribute->Clone() );

			bChanged = true;

		}

		else if ( bOverwrite && ! pTarget->Equals( pAttribute ) )

		{

			pTarget->SetValue( pAttribute->GetValue() );

			bChanged = true;

		}

	}

	if ( bChanged )

	{

		#ifndef NDEBUG
		fprintf( stderr, "resulting XML: %s\n", AnsiEncode(ToString( false, false ).c_str()).c_str() );
		#else
		;
		#endif

	}

	else

	{

		#ifndef NDEBUG
		fprintf( stderr, "resulting XML not changed.\n" );
		#else
		;
		#endif

	}

	return bChanged;

}

//////////////////////////////////////////////////////////////////////

// CXMLElement recursive word accumulation

void CXMLElement::AddRecursiveWords(std::wstring& strWords) const

{

	for ( auto pos = m_pAttributes.begin() ; pos != m_pAttributes.end() ; )

	{

		const CXMLAttribute* pAttribute = (pos++)->second;

		std::wstring strText = pAttribute->GetName();

		if ( strText.find(  ':'  ) != std::wstring::npos ) continue;

		if ( RazaStrICmp( strText.c_str(), L"SHA1" ) == 0 ) continue;	// NOTE: Shareaza Specific

		if ( strWords.length() ) strWords += ' ';

		strWords += pAttribute->GetValue();

	}

	for ( auto pos = m_pElements.begin() ; pos != m_pElements.end() ; )

	{

		(*pos++)->AddRecursiveWords( strWords );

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

			return nullptr;

		std::wstring strNameLC( pszName );

		for ( auto& ch : strNameLC ) ch = RazaToLower16( ch );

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

	strValue = std::to_wstring( nValue );

	return AddAttribute( pszName, strValue.c_str() );

}

CXMLAttribute* CXMLElement::AddAttribute(CXMLAttribute* pAttribute)

{

	if ( pAttribute->m_pParent ) return nullptr;

	std::wstring strNameLC( pAttribute->m_sName );

	for ( auto& ch : strNameLC ) ch = RazaToLower16( ch );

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

	if ( ! pClone ) return nullptr; // Out of memory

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

bool CXMLAttribute::Equals(const CXMLAttribute* pXML) const

{

	if ( this == nullptr || pXML == nullptr ) return false;

	if ( pXML == this ) return true;

	if ( RazaStrICmp( m_sName.c_str(), pXML->m_sName.c_str() ) != 0 ) return false;

	if ( m_sValue != pXML->m_sValue ) return false;

	return true;

}

//////////////////////////////////////////////////////////////////////

// CXMLAttribute serialize

//////////////////////////////////////////////////////////////////////

// Native tinyxml2 document load/save helpers

tinyxml2::XMLDocument* LoadXMLDocument(const std::wstring& sPath)

{

	tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument();

	if ( pXmlDoc->LoadFile( Conv::Utf8( sPath ).c_str() ) != tinyxml2::XML_SUCCESS ||

		pXmlDoc->RootElement() == nullptr )

	{

		delete pXmlDoc;

		return nullptr;

	}

	return pXmlDoc;	// Caller owns and must delete pXmlDoc

}

bool SaveXMLDocument(tinyxml2::XMLDocument& oDoc, const std::wstring& sPath)

{

	tinyxml2::XMLPrinter oPrinter( nullptr, false, 0 );

	oDoc.Print( &oPrinter );

	size_t nXmlSize = oPrinter.CStrSize();

	if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 )

		nXmlSize--;

	uv_file hFile;
	{ uv_fs_t oFs123 = {}; hFile = uv_fs_open( nullptr, &oFs123, RazaUtf16ToUtf8( sPath.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs123 ); }

	if ( hFile == -1 )

		return false;

	int64_t nWritten = 0;
	if ( nXmlSize )
	{
		uv_fs_t oFsM14 = {};
		uv_buf_t oBufM14 = uv_buf_init( const_cast< char* >( oPrinter.CStr() ), static_cast< unsigned int >( nXmlSize ) );
		nWritten = ( hFile < 0 ) ? -1 : uv_fs_write( nullptr, &oFsM14, hFile, &oBufM14, 1, -1, nullptr );
		uv_fs_req_cleanup( &oFsM14 );
	}
	if ( nWritten >= 0 ) { uv_fs_t oFsM15 = {}; if ( hFile >= 0 ) uv_fs_fsync( nullptr, &oFsM15, hFile, nullptr ); uv_fs_req_cleanup( &oFsM15 ); }

	{ uv_fs_t oFs124 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs124, hFile, nullptr ); uv_fs_req_cleanup( &oFs124 ); } }

	const bool bOk = ( nWritten == static_cast< int64_t >( nXmlSize ) );

	return bOk;

}

