#include "StdAfx.h"
#include "Strings.h"
#include "XML.h"

#include <tinyxml2.h>

//////////////////////////////////////////////////////////////////////
// CXMLNode construction

CXMLNode::CXMLNode(CXMLElement* pParent, LPCTSTR pszName)
	: m_nNode	( xmlNode )
	, m_pParent	( pParent )
{
	if ( pszName )
	{
		ASSERT( *pszName );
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

void CXMLNode::Serialize(CArchive& ar)
{
	if ( ar.IsStoring() )
	{
		ar << m_sName;
		ar << m_sValue;
	}
	else
	{
		ar >> m_sName;
		ar >> m_sValue;
	}
}

//////////////////////////////////////////////////////////////////////
// CXMLNode string helper

void CXMLNode::UniformString(CString& str)
{
	// non-alphanumeric characters which will not be ignored
	static LPCTSTR pszOK = _T("'-&/,;#()");

	str.Trim();
	BOOL bSpace = TRUE;

	for ( int nPos = 0 ; nPos < str.GetLength() ; nPos++ )
	{
		int nChar = (int)(unsigned short)str.GetAt( nPos );

		if ( nChar <= 32 )
		{
			if ( bSpace )
			{
				str = str.Left( nPos ) + str.Mid( nPos + 1 );
				nPos--;
			}
			else
			{
				if ( nChar != 32 ) str.SetAt( nPos, 32 );
				bSpace = TRUE;
			}
		}
		else if ( ! _istalnum( TCHAR( nChar ) ) && nChar < 0xC0 && _tcschr( pszOK, TCHAR( nChar ) ) == NULL )
		{
			if ( nPos == 0 || str.GetAt( nPos - 1 ) == ' ' )
				str = str.Left( nPos ) + str.Mid( nPos + 1 );
			else
			{
				LPTSTR pszTemp = _tcsninc( str, nPos );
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

CXMLElement::CXMLElement(CXMLElement* pParent, LPCTSTR pszName) : CXMLNode( pParent, pszName )
{
	m_nNode = xmlElement;
}

CXMLElement::~CXMLElement()
{
	DeleteAllElements();
	DeleteAllAttributes();
}

CXMLElement* CXMLElement::AddElement(LPCTSTR pszName)
{
	CXMLElement* pElement = new CXMLElement( this, pszName );
	if ( ! pElement ) return NULL; // Out of memory
	m_pElements.AddTail( pElement );
	return pElement;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement clone

CXMLElement* CXMLElement::Clone(CXMLElement* pParent) const
{
	CXMLElement* pClone = new CXMLElement( pParent, m_sName );
	if ( ! pClone ) return NULL; // Out of memory

	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		CXMLAttribute* pAttribute = GetNextAttribute( pos )->Clone( pClone );
		if ( ! pAttribute ) return NULL; // Out of memory
		
		CString strNameLC( pAttribute->m_sName );
		strNameLC.MakeLower();

		// Delete the old attribute if one exists
		CXMLAttribute* pExisting;
		if ( pClone->m_pAttributes.Lookup( strNameLC, pExisting ) )
			delete pExisting;

		pClone->m_pAttributes.SetAt( strNameLC, pAttribute );
	}

	for ( POSITION pos = GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = GetNextElement( pos );
		pClone->m_pElements.AddTail( pElement->Clone( pClone ) );
	}

	ASSERT( pClone->m_sName.GetLength() );
	pClone->m_sValue = m_sValue;

	return pClone;
}

CXMLElement* CXMLElement::Prefix(const CString& sPrefix, CXMLElement* pParent) const
{
	CXMLElement* pCloned = Clone( pParent );
	if ( pCloned )
	{
		pCloned->SetName( sPrefix + pCloned->GetName() );

		for ( POSITION pos = pCloned->GetElementIterator() ; pos ; )
		{
			CXMLElement* pNode = pCloned->GetNextElement( pos );
			pNode->SetName( sPrefix + pNode->GetName() );
		}

		// 属性的 SetName 会在属性映射中移动条目（RemoveKey + SetAt），
		// 必须先快照指针再改名，避免迭代中修改映射导致重名项被二次加前缀或被跳过
		CList< CXMLAttribute* > pAttributes;
		for ( POSITION pos = pCloned->GetAttributeIterator() ; pos ; )
			pAttributes.AddTail( pCloned->GetNextAttribute( pos ) );

		for ( POSITION pos = pAttributes.GetHeadPosition() ; pos ; )
		{
			CXMLAttribute* pNode = pAttributes.GetNext( pos );
			pNode->SetName( sPrefix + pNode->GetName() );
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
	m_pElements.RemoveAll();
}

void CXMLElement::DeleteAllAttributes()
{
	for ( POSITION pos = m_pAttributes.GetStartPosition() ; pos ; )
	{
		CXMLAttribute* pAttribute;
		CString strName;

		m_pAttributes.GetNextAssoc( pos, strName, pAttribute );
		delete pAttribute;
	}
	m_pAttributes.RemoveAll();
}

//////////////////////////////////////////////////////////////////////
// CXMLElement to string

CString CXMLElement::ToString(BOOL bHeader, BOOL bNewline, BOOL bEncoding, TRISTATE bSnadalone) const
{
	CString strXML;
	strXML.Preallocate( 256 );

	if ( bHeader )
	{
		strXML = _T("<?xml version=\"1.0\"");
		
		if ( bEncoding )
			strXML.Append( _PT(" encoding=\"utf-8\"") );

		if ( bSnadalone == TRI_TRUE )
			strXML.Append( _PT(" standalone=\"yes\"") );
		else if ( bSnadalone == TRI_FALSE )
			strXML.Append( _PT(" standalone=\"no\"") );
		
		strXML.Append( _PT("?>") );
		
		if ( bNewline )
			strXML.Append( _PT("\r\n") );
	}

	ToString( strXML, bNewline );

	return strXML;
}

void CXMLElement::ToString(CString& strXML, BOOL bNewline) const
{
	strXML.AppendChar( _T('<') );
	strXML.Append( m_sName );

	POSITION pos = GetAttributeIterator();
	for ( ; pos ; )
	{
		strXML.AppendChar( _T(' ') );
		const CXMLAttribute* pAttribute = GetNextAttribute( pos );
		pAttribute->ToString( strXML );
	}

	pos = GetElementIterator();

	if ( pos == NULL && m_sValue.IsEmpty() )
	{
		strXML.Append( _PT("/>") );
		if ( bNewline )
			strXML.Append( _PT("\r\n") );
		return;
	}

	strXML.AppendChar( _T('>') );
	if ( bNewline && pos )
		strXML.Append( _PT("\r\n") );

	while ( pos )
	{
		const CXMLElement* pElement = GetNextElement( pos );
		pElement->ToString( strXML, bNewline );
	}

	strXML += Escape( m_sValue );

	strXML.Append( _PT("</") );
	strXML.Append( m_sName );
	strXML.AppendChar( _T('>') );
	if ( bNewline ) strXML.Append( _PT("\r\n") );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement from string

// 原解析器对裸 '&' 宽容（按字面保留），而 tinyxml2 会尝试解码为实体导致文本损坏。
// 在 CDATA 之外预处理：不构成合法实体引用的 '&' 转义为 '&amp;'；
// 大小写变体的已知实体名（&AMP; 等）归一为小写（原 Unescape 用 _tcsnicmp 匹配）。
// 注意：&#xNN; 十六进制引用视为合法（原解析器会截断，此处为已接受的改进）。
static CStringA SanitizeAmpersands(const char* pszIn, size_t nLength)
{
	static LPCSTR pszKnown[] = { "amp;", "lt;", "gt;", "quot;", "apos;", "nbsp;" };

	CStringA sOut;

	for ( size_t i = 0 ; i < nLength ; )
	{
		if ( ! strncmp( pszIn + i, "<![CDATA[", 9 ) )
		{
			const char* pszEnd = strstr( pszIn + i, "]]>" );
			const size_t nStop = pszEnd ? (size_t)(pszEnd + 3 - pszIn) : nLength;
			sOut.Append( pszIn + i, (int)(nStop - i) );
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
			while ( j < nLength && (bHex ? isxdigit( (unsigned char)pszIn[j] ) : isdigit( (unsigned char)pszIn[j] )) )
				++j;
			if ( j > nDigits0 && j < nLength && pszIn[j] == ';' )
			{
				sOut.Append( pszIn + i, (int)(j + 1 - i) );
				i = j + 1;
				continue;
			}
		}
		else
		{
			for ( int k = 0 ; k < 6 ; k++ )
			{
				const size_t nName = strlen( pszKnown[k] );
				if ( nLength - (i + 1) >= nName && ! _strnicmp( pszIn + i + 1, pszKnown[k], nName ) )
				{
					sOut += '&';
					sOut.Append( pszKnown[k], (int)nName );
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
static CString FoldXMLText(const CString& strIn)
{
	CString strOut;
	const int nLength = strIn.GetLength();
	int nPos = 0;

	while ( nPos < nLength )
	{
		const TCHAR nChar = strIn.GetAt( nPos );

		if ( IsSpaceW( nChar ) && nChar != 0xa0 )
		{
			if ( ! strOut.IsEmpty() ) strOut += _T(' ');
			while ( nPos < nLength && IsSpaceW( strIn.GetAt( nPos ) ) && strIn.GetAt( nPos ) != 0xa0 )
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
		const CString sName ( CA2W( pAttr->Name(), CP_UTF8 ) );
		const CString sValue( FoldXMLText( CString( CA2W( pAttr->Value(), CP_UTF8 ) ) ) );

		pDst->DeleteAttribute( sName );
		pDst->AddAttribute( sName, sValue );
	}

	for ( const tinyxml2::XMLNode* pChild = pSrc->FirstChild(); pChild ; pChild = pChild->NextSibling() )
	{
		if ( const tinyxml2::XMLText* pText = pChild->ToText() )
		{
			// 普通文本与 CDATA 均按原规则折叠后拼接
			const CString sSegment( FoldXMLText( CString( CA2W( pText->Value() ? pText->Value() : "", CP_UTF8 ) ) ) );

			CString sValue = pDst->GetValue();
			if ( ! sValue.IsEmpty() && sValue.Right( 1 ) != _T(' ') )
				sValue += _T(' ');
			sValue += sSegment;
			pDst->SetValue( sValue );
		}
		else if ( const tinyxml2::XMLElement* pSub = pChild->ToElement() )
		{
			CXMLElement* pElement = pDst->AddElement( CString( CA2W( pSub->Name(), CP_UTF8 ) ) );
			if ( pElement )
				BuildElementTree( pSub, pElement );
		}
	}
}

CXMLElement* CXMLElement::FromString(LPCTSTR pszXML, BOOL bHeader, CString* pEncoding)
{
	CXMLElement* pElement = NULL;

	try
	{
		const CStringA sRaw( CW2A( pszXML, CP_UTF8 ) );
		const CStringA sUTF8( SanitizeAmpersands( sRaw.GetString(), (size_t)sRaw.GetLength() ) );

		tinyxml2::XMLDocument oDocument;

		if ( oDocument.Parse( sUTF8.GetString(), sUTF8.GetLength() ) != tinyxml2::XML_SUCCESS )
			return NULL;

		// 声明必须是文档首个节点，与原解析器一致
		const tinyxml2::XMLNode* pFirst = oDocument.FirstChild();
		const tinyxml2::XMLDeclaration* pDeclaration = pFirst ? pFirst->ToDeclaration() : NULL;

		if ( bHeader && pDeclaration == NULL )
			return NULL;

		if ( pEncoding && pDeclaration && pDeclaration->Value() )
		{
			const CString sDeclaration( CA2W( pDeclaration->Value(), CP_UTF8 ) );
			int nEncoding = sDeclaration.Find( _T("encoding=\"") );
			if ( nEncoding >= 0 )
			{
				nEncoding += 10;
				const int nEnd = sDeclaration.Find( _T('\"'), nEncoding );
				if ( nEnd > nEncoding )
					pEncoding->Append( sDeclaration.Mid( nEncoding, nEnd - nEncoding ) );
			}
		}

		const tinyxml2::XMLElement* pRoot = oDocument.RootElement();
		if ( pRoot == NULL )
			return NULL;

		pElement = new CXMLElement();
		pElement->SetName( CA2W( pRoot->Name(), CP_UTF8 ) );
		BuildElementTree( pRoot, pElement );
	}
	catch ( CException* pException )
	{
		pException->Delete();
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

CXMLElement* CXMLElement::FromBytes(BYTE* pByte, DWORD nByte, BOOL bHeader)
{
	CString strXML;

	if ( nByte >= 2 && ( ( pByte[0] == 0xFE && pByte[1] == 0xFF ) || ( pByte[0] == 0xFF && pByte[1] == 0xFE ) ) )
	{
		nByte = nByte / 2 - 1;

		if ( pByte[0] == 0xFE && pByte[1] == 0xFF )
		{
			pByte += 2;

			for ( DWORD nSwap = 0 ; nSwap < nByte ; nSwap ++ )
			{
				register CHAR nTemp = pByte[ ( nSwap << 1 ) + 0 ];
				pByte[ ( nSwap << 1 ) + 0 ] = pByte[ ( nSwap << 1 ) + 1 ];
				pByte[ ( nSwap << 1 ) + 1 ] = nTemp;
			}
		}
		else
		{
			pByte += 2;
		}

		CopyMemory( strXML.GetBuffer( nByte ), pByte, nByte * sizeof(TCHAR) );
		strXML.ReleaseBuffer( nByte );
	}
	else
	{
		if ( nByte >= 3 && pByte[0] == 0xEF && pByte[1] == 0xBB && pByte[2] == 0xBF )
		{
			pByte += 3; nByte -= 3;
		}

		strXML = UTF8Decode( (LPCSTR)pByte, nByte );
	}

	return FromString( strXML, bHeader );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement from file

CXMLElement* CXMLElement::FromFile(LPCTSTR pszPath, BOOL bHeader)
{
	HANDLE hFile = CreateFile(	pszPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

	if ( hFile == INVALID_HANDLE_VALUE ) return NULL;

	CXMLElement* pXML = FromFile( hFile, bHeader );

	CloseHandle( hFile );

	return pXML;
}

CXMLElement* CXMLElement::FromFile(HANDLE hFile, BOOL bHeader)
{
	DWORD nByte = GetFileSize( hFile, NULL );
	if ( nByte > 4096*1024 ) return FALSE;

	auto_array< BYTE > pByte( new BYTE[ nByte ] );

	if ( ! ReadFile( hFile, pByte.get(), nByte, &nByte, NULL ) ) return FALSE;

	return FromBytes( pByte.get(), nByte, bHeader );
}

//////////////////////////////////////////////////////////////////////
// CXMLElement equality

BOOL CXMLElement::Equals(const CXMLElement* pXML) const
{
	if ( this == NULL || pXML == NULL ) return FALSE;
	if ( pXML == this ) return TRUE;

	if ( m_sName.CompareNoCase( pXML->m_sName ) != 0 ) return FALSE;
	if ( m_sValue != pXML->m_sValue ) return FALSE;

	if ( GetAttributeCount() != pXML->GetAttributeCount() ) return FALSE;
	if ( GetElementCount() != pXML->GetElementCount() ) return FALSE;

	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute1 = GetNextAttribute( pos );
		const CXMLAttribute* pAttribute2 = pXML->GetAttribute( pAttribute1->m_sName );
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

	TRACE( "Merging   XML: %s\n", (LPCSTR)CT2A( ToString( FALSE, FALSE ) ) );
	TRACE( "      and XML: %s\n", (LPCSTR)CT2A( pInput->ToString( FALSE, FALSE ) ) );

	if ( m_sName.CompareNoCase( pInput->m_sName ) != 0 )
	{
		TRACE( "Failed to merge XML due different schemes \"%s\" and \"%s\".\n", (LPCSTR)CT2A( m_sName ), (LPCSTR)CT2A( pInput->m_sName ) );
		return FALSE;
	}

	BOOL bChanged = FALSE;

	for ( POSITION pos = pInput->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement	= pInput->GetNextElement( pos );
		CXMLElement* pTarget	= GetElementByName( pElement->m_sName );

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
		CXMLAttribute* pTarget		= GetAttribute( pAttribute->m_sName );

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
		TRACE( "resulting XML: %s\n", (LPCSTR)CT2A( ToString( FALSE, FALSE ) ) );
	}
	else
	{
		TRACE( "resulting XML not changed.\n" );
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CXMLElement recursive word accumulation

CString CXMLElement::GetRecursiveWords() const
{
	CString strWords;

	AddRecursiveWords( strWords );
	strWords.TrimLeft();
	strWords.TrimRight();

	return strWords;
}

void CXMLElement::AddRecursiveWords(CString& strWords) const
{
	for ( POSITION pos = GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute = GetNextAttribute( pos );
		CString strText = pAttribute->GetName();

		if ( strText.Find( ':' ) >= 0 ) continue;
		if ( strText.CompareNoCase( _T("SHA1") ) == 0 ) continue;	// NOTE: Shareaza Specific

		if ( strWords.GetLength() ) strWords += ' ';
		strWords += pAttribute->GetValue();
	}

	for ( POSITION pos = GetElementIterator() ; pos ; )
	{
		GetNextElement( pos )->AddRecursiveWords( strWords );
	}

	if ( m_sValue.GetLength() )
	{
		if ( strWords.GetLength() ) strWords += ' ';
		strWords += m_sValue;
	}
}

//////////////////////////////////////////////////////////////////////
// CXMLElement serialize

void CXMLElement::Serialize(CArchive& ar)
{
	CXMLNode::Serialize( ar );

	if ( ar.IsStoring() )
	{
		ar.WriteCount( GetAttributeCount() );

		for ( POSITION pos = GetAttributeIterator() ; pos ; )
		{
			GetNextAttribute( pos )->Serialize( ar );
		}

		ar.WriteCount( GetElementCount() );

		for ( POSITION pos = GetElementIterator() ; pos ; )
		{
			GetNextElement( pos )->Serialize( ar );
		}
	}
	else
	{
		for ( int nCount = (int)ar.ReadCount() ; nCount > 0 ; nCount-- )
		{
			CXMLAttribute* pAttribute = new CXMLAttribute( this );
			pAttribute->Serialize( ar );

			// Skip attribute if name is missing
			if ( pAttribute->m_sName.IsEmpty() )
			{
				delete pAttribute;
				continue;
			}

			CString strNameLC( pAttribute->m_sName );
			strNameLC.MakeLower();

			// Delete the old attribute if one exists
			CXMLAttribute* pExisting;
			if ( m_pAttributes.Lookup( strNameLC, pExisting ) )
				delete pExisting;

			m_pAttributes.SetAt( strNameLC, pAttribute );
		}

		for ( int nCount = (int)ar.ReadCount() ; nCount > 0 ; nCount-- )
		{
			CXMLElement* pElement = new CXMLElement( this );
			pElement->Serialize( ar );
			m_pElements.AddTail( pElement );
		}
	}
}


//////////////////////////////////////////////////////////////////////
// CXMLAttribute construction

LPCTSTR CXMLAttribute::xmlnsSchema		= _T("http://www.w3.org/2001/XMLSchema");
LPCTSTR CXMLAttribute::xmlnsInstance	= _T("http://www.w3.org/2001/XMLSchema-instance");
LPCTSTR CXMLAttribute::schemaName		= _T("xsi:noNamespaceSchemaLocation");

CXMLAttribute::CXMLAttribute(CXMLElement* pParent, LPCTSTR pszName) : CXMLNode( pParent, pszName )
{
	m_nNode = xmlAttribute;
}

CXMLAttribute::~CXMLAttribute()
{
}

CXMLAttribute* CXMLElement::AddAttribute(LPCTSTR pszName, LPCTSTR pszValue)
{
	ASSERT( pszName && *pszName );

	CXMLAttribute* pAttribute = GetAttribute( pszName );

	if ( ! pAttribute )
	{
		pAttribute = new CXMLAttribute( this, pszName );
		if ( ! pAttribute )
			return NULL;

		CString strNameLC( pszName );
		strNameLC.MakeLower();

		// Delete the old attribute if one exists
		CXMLAttribute* pExisting;
		if ( m_pAttributes.Lookup( strNameLC, pExisting ) )
			delete pExisting;

		m_pAttributes.SetAt( strNameLC, pAttribute );
	}

	if ( pszValue ) pAttribute->SetValue( pszValue );

	return pAttribute;
}

CXMLAttribute* CXMLElement::AddAttribute(LPCTSTR pszName, __int64 nValue)
{
	CString strValue;
	strValue.Format( _T("%I64d"), nValue );
	return AddAttribute( pszName, strValue );
}

CXMLAttribute* CXMLElement::AddAttribute(CXMLAttribute* pAttribute)
{
	if ( pAttribute->m_pParent ) return NULL;

	CString strNameLC( pAttribute->m_sName );
	strNameLC.MakeLower();

	// Delete the old attribute if one exists
	CXMLAttribute* pExisting;
	if ( m_pAttributes.Lookup( strNameLC, pExisting ) )
		delete pExisting;

	m_pAttributes.SetAt( strNameLC, pAttribute );

	pAttribute->m_pParent = this;
	return pAttribute;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute clone

CXMLAttribute* CXMLAttribute::Clone(CXMLElement* pParent) const
{
	CXMLAttribute* pClone = new CXMLAttribute( pParent, m_sName );
	if ( ! pClone ) return NULL; // Out of memory
	ASSERT( pClone->m_sName.GetLength() );
	pClone->m_sValue = m_sValue;
	return pClone;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute to string

void CXMLAttribute::ToString(CString& strXML) const
{
	strXML += m_sName + _T("=\"") + Escape( m_sValue ) + _T('\"');
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute equality

BOOL CXMLAttribute::Equals(const CXMLAttribute* pXML) const
{
	if ( this == NULL || pXML == NULL ) return FALSE;
	if ( pXML == this ) return TRUE;

	if ( m_sName.CompareNoCase( pXML->m_sName ) != 0 ) return FALSE;
	if ( m_sValue != pXML->m_sValue ) return FALSE;

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CXMLAttribute serialize

void CXMLAttribute::Serialize(CArchive& ar)
{
	CXMLNode::Serialize( ar );
}
