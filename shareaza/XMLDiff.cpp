//! \file       XMLDiff.cpp
//! \brief      Temporary differential harness for the XML parser migration.
//!
//! Dumps the observable behaviour of the current XML implementation for every
//! file in a corpus directory.  The dump is captured before switching the
//! implementation over to tinyxml2 and compared afterwards, so that any change
//! in parsing, normalisation, serialisation or archive format shows up as a
//! textual diff.
//!
//! This file is scaffolding: it is removed once the migration is verified.

#include "StdAfx.h"
#include "Shareaza.h"
#include "XML.h"

#include <tinyxml2.h>


namespace
{

CString EscapeForDiff(const CString& sValue)
{
	CString strResult;

	for ( int nPos = 0 ; nPos < sValue.GetLength() ; nPos++ )
	{
		const TCHAR nChar = sValue.GetAt( nPos );

		switch ( nChar )
		{
		case _T('\\'):	strResult += _T("\\\\");	break;
		case _T('\r'):	strResult += _T("\\r");		break;
		case _T('\n'):	strResult += _T("\\n");		break;
		case _T('\t'):	strResult += _T("\\t");		break;
		default:		strResult += nChar;			break;
		}
	}

	return strResult;
}

CString HexDump(const BYTE* pData, DWORD nLength)
{
	CString strResult;
	TCHAR szHex[4];

	for ( DWORD nPos = 0 ; nPos < nLength ; nPos++ )
	{
		_stprintf_s( szHex, _T("%02x"), (UINT)pData[ nPos ] );
		strResult += szHex;
	}

	return strResult;
}

void DumpTree(const CXMLElement* pElement, CString& strOut)
{
	strOut += _T("[");
	strOut += EscapeForDiff( pElement->GetName() );

	for ( POSITION pos = pElement->GetAttributeIterator() ; pos ; )
	{
		const CXMLAttribute* pAttribute = pElement->GetNextAttribute( pos );
		strOut += _T(" @");
		strOut += EscapeForDiff( pAttribute->GetName() );
		strOut += _T("=");
		strOut += EscapeForDiff( pAttribute->GetValue() );
	}

	strOut += _T("|");
	strOut += EscapeForDiff( pElement->GetValue() );

	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		DumpTree( pElement->GetNextElement( pos ), strOut );
	}

	strOut += _T("]");
}

void AddLine(CString& strOut, LPCTSTR pszTag, const CString& strValue)
{
	strOut += pszTag;
	strOut += _T(' ');
	strOut += EscapeForDiff( strValue );
	strOut += _T("\r\n");
}

void AddFlag(CString& strOut, LPCTSTR pszTag, BOOL bValue)
{
	strOut += pszTag;
	strOut += bValue ? _T(" 1\r\n") : _T(" 0\r\n");
}

// Serialise an element into a memory archive and return the raw bytes.
void SerializeElement(CXMLElement* pElement, CString& strHex, BOOL& bDeserializeEquals)
{
	strHex.Empty();
	bDeserializeEquals = FALSE;

	CMemFile memStore;
	UINT nLength = 0;

	{
		CArchive arStore( &memStore, CArchive::store );
		pElement->Serialize( arStore );
		arStore.Close();
		nLength = (UINT)memStore.GetLength();
	}

	BYTE* pData = memStore.Detach();
	if ( pData == NULL ) return;

	strHex = HexDump( pData, nLength );

	CMemFile memLoad( pData, nLength, 0 );

	{
		CArchive arLoad( &memLoad, CArchive::load );
		CXMLElement oElement;
		oElement.Serialize( arLoad );
		arLoad.Close();

		bDeserializeEquals = oElement.Equals( pElement );
	}

	free( pData );
}

void DumpElement(CXMLElement* pElement, CString& strOut)
{
	AddLine( strOut, _T("PLAIN"), pElement->ToString( FALSE, FALSE, FALSE ) );
	AddLine( strOut, _T("FULL"), pElement->ToString( TRUE, TRUE, TRUE, TRI_TRUE ) );
	AddLine( strOut, _T("WORDS"), pElement->GetRecursiveWords() );

	strOut += _T("TREE ");
	DumpTree( pElement, strOut );
	strOut += _T("\r\n");

	// Round trip through the text form
	if ( CXMLElement* pRoundTrip = CXMLElement::FromString( pElement->ToString( FALSE, FALSE, FALSE ) ) )
	{
		AddFlag( strOut, _T("ROUNDTRIP_EQUALS"), pRoundTrip->Equals( pElement ) );
		delete pRoundTrip;
	}
	else
	{
		AddFlag( strOut, _T("ROUNDTRIP_EQUALS"), FALSE );
	}

	// Clone
	if ( CXMLElement* pClone = pElement->Clone() )
	{
		AddFlag( strOut, _T("CLONE_EQUALS"), pClone->Equals( pElement ) );
		AddLine( strOut, _T("CLONE_PLAIN"), pClone->ToString( FALSE, FALSE, FALSE ) );

		CXMLElement* pMerge = pElement->Clone();
		pMerge->Merge( pElement, TRUE );
		AddFlag( strOut, _T("MERGE_SELF_EQUALS"), pMerge->Equals( pElement ) );
		delete pMerge;

		delete pClone;
	}
	else
	{
		AddFlag( strOut, _T("CLONE_EQUALS"), FALSE );
	}

	// Prefixing
	if ( CXMLElement* pPrefix = pElement->Prefix( _T("p") ) )
	{
		AddLine( strOut, _T("PREFIX_PLAIN"), pPrefix->ToString( FALSE, FALSE, FALSE ) );
		delete pPrefix;
	}

	// Binary archive format
	CString strHex;
	BOOL bDeserializeEquals = FALSE;
	SerializeElement( pElement, strHex, bDeserializeEquals );
	AddLine( strOut, _T("SERIALIZE_HEX"), strHex );
	AddFlag( strOut, _T("DESERIALIZE_EQUALS"), bDeserializeEquals );
}

BOOL DumpFile(const CString& strPath, const CString& strName, CString& strOut)
{
	strOut += _T("===== FILE ");
	strOut += EscapeForDiff( strName );
	strOut += _T("\r\n");

	CXMLElement* pElement = CXMLElement::FromFile( strPath, FALSE );

	if ( pElement == NULL )
	{
		AddFlag( strOut, _T("PARSE"), FALSE );

		// A header-only parse must fail the same way
		if ( CXMLElement* pHeader = CXMLElement::FromFile( strPath, TRUE ) )
		{
			AddFlag( strOut, _T("PARSE_HEADER"), TRUE );
			delete pHeader;
		}
		else
		{
			AddFlag( strOut, _T("PARSE_HEADER"), FALSE );
		}

		return FALSE;
	}

	AddFlag( strOut, _T("PARSE"), TRUE );

	if ( CXMLElement* pHeader = CXMLElement::FromFile( strPath, TRUE ) )
	{
		AddFlag( strOut, _T("PARSE_HEADER"), TRUE );
		AddFlag( strOut, _T("HEADER_EQUALS"), pHeader->Equals( pElement ) );
		delete pHeader;
	}
	else
	{
		AddFlag( strOut, _T("PARSE_HEADER"), FALSE );
	}

	DumpElement( pElement, strOut );

	delete pElement;
	return TRUE;
}

// Exercise the UTF-16 (both endiannesses) and UTF-8 BOM branches of FromBytes.
void DumpByteEncodings(CString& strOut)
{
	static LPCTSTR pszSample = _T("<?xml version=\"1.0\" encoding=\"UTF-8\"?><Root a=\"1\">Text &amp; more</Root>");

	const CString strSample( pszSample );
	const int nChars = strSample.GetLength();

	// UTF-16LE with BOM
	{
		const DWORD nBytes = (DWORD)( nChars * 2 + 2 );
		auto_array< BYTE > pBytes( new BYTE[ nBytes ] );
		pBytes[0] = 0xFF; pBytes[1] = 0xFE;
		memcpy( pBytes.get() + 2, (LPCWSTR)strSample, nChars * 2 );

		CXMLElement* pElement = CXMLElement::FromBytes( pBytes.get(), nBytes, FALSE );
		strOut += _T("===== BYTES utf16le-bom\r\n");
		if ( pElement ) { DumpElement( pElement, strOut ); delete pElement; }
		else AddFlag( strOut, _T("PARSE"), FALSE );
	}

	// UTF-16BE with BOM
	{
		const DWORD nBytes = (DWORD)( nChars * 2 + 2 );
		auto_array< BYTE > pBytes( new BYTE[ nBytes ] );
		pBytes[0] = 0xFE; pBytes[1] = 0xFF;

		LPCWSTR pszWide = strSample;
		for ( int nPos = 0 ; nPos < nChars ; nPos++ )
		{
			pBytes[ 2 + nPos * 2 + 0 ] = (BYTE)( pszWide[ nPos ] >> 8 );
			pBytes[ 2 + nPos * 2 + 1 ] = (BYTE)( pszWide[ nPos ] & 0xFF );
		}

		CXMLElement* pElement = CXMLElement::FromBytes( pBytes.get(), nBytes, FALSE );
		strOut += _T("===== BYTES utf16be-bom\r\n");
		if ( pElement ) { DumpElement( pElement, strOut ); delete pElement; }
		else AddFlag( strOut, _T("PARSE"), FALSE );
	}

	// UTF-8 with BOM
	{
		const CStringA strUTF8( CW2A( strSample, CP_UTF8 ) );
		const DWORD nBytes = (DWORD)strUTF8.GetLength() + 3;
		auto_array< BYTE > pBytes( new BYTE[ nBytes ] );
		pBytes[0] = 0xEF; pBytes[1] = 0xBB; pBytes[2] = 0xBF;
		memcpy( pBytes.get() + 3, strUTF8.GetString(), strUTF8.GetLength() );

		CXMLElement* pElement = CXMLElement::FromBytes( pBytes.get(), nBytes, FALSE );
		strOut += _T("===== BYTES utf8-bom\r\n");
		if ( pElement ) { DumpElement( pElement, strOut ); delete pElement; }
		else AddFlag( strOut, _T("PARSE"), FALSE );
	}
}

// Prove that the tinyxml2 static library is really compiled and linked in.
void DumpTinyXml2(CString& strOut)
{
	tinyxml2::XMLDocument oDocument;
	const bool bParsed = oDocument.Parse( "<Root a=\"1\"><Child>Text</Child></Root>" ) == tinyxml2::XML_SUCCESS;

	strOut += _T("===== TINYXML2\r\n");
	AddFlag( strOut, _T("PARSE"), bParsed ? TRUE : FALSE );

	if ( const tinyxml2::XMLElement* pRoot = oDocument.RootElement() )
	{
		const char* pszName = pRoot->Name();
		const char* pszValue = pRoot->Attribute( "a" );
		AddLine( strOut, _T("NAME"), CString( CA2W( pszName ? pszName : "", CP_UTF8 ) ) );
		AddLine( strOut, _T("ATTR"), CString( CA2W( pszValue ? pszValue : "", CP_UTF8 ) ) );
	}
}

} // namespace


bool RunXmlDiff(LPCTSTR pszCorpusDir, LPCTSTR pszOutFile)
{
	CString strOut;

	DumpTinyXml2( strOut );
	DumpByteEncodings( strOut );

	// Collect the corpus so the output order does not depend on the directory order.
	CStringArray pNames;
	CString strPattern( pszCorpusDir );
	if ( ! strPattern.IsEmpty() && strPattern[ strPattern.GetLength() - 1 ] != _T('\\') )
		strPattern += _T('\\');
	strPattern += _T("*.xml");

	{
		CFileFind oFinder;
		BOOL bFound = oFinder.FindFile( strPattern );

		while ( bFound )
		{
			bFound = oFinder.FindNextFile();

			if ( ! oFinder.IsDots() && ! oFinder.IsDirectory() )
				pNames.Add( oFinder.GetFileName() );
		}
	}

	CStringArray pSorted;

	for ( INT_PTR nIndex = 0 ; nIndex < pNames.GetSize() ; nIndex++ )
	{
		const CString strName = pNames[ nIndex ];
		INT_PTR nInsert = 0;

		while ( nInsert < pSorted.GetSize() && pSorted[ nInsert ].CompareNoCase( strName ) <= 0 )
			nInsert++;

		pSorted.InsertAt( nInsert, strName );
	}

	CString strPrefix( pszCorpusDir );
	if ( ! strPrefix.IsEmpty() && strPrefix[ strPrefix.GetLength() - 1 ] != _T('\\') )
		strPrefix += _T('\\');

	for ( INT_PTR nIndex = 0 ; nIndex < pSorted.GetSize() ; nIndex++ )
	{
		DumpFile( strPrefix + pSorted[ nIndex ], pSorted[ nIndex ], strOut );
	}

	// Batch-style: element created by hand, attributes and children added programmatically.
	{
		CXMLElement oRoot( NULL, _T("Root") );
		oRoot.AddAttribute( _T("Mixed"), _T("  spaced   value  ") );
		oRoot.AddAttribute( _T("Count"), (__int64)42 );

		CXMLElement* pChild = oRoot.AddElement( _T("Child") );
		pChild->SetValue( _T("line1\r\nline2\ttabbed") );
		pChild->AddAttribute( _T("A"), _T("1") );
		pChild->AddAttribute( _T("a"), _T("2") );		// duplicate name, different case

		oRoot.AddElement( _T("Empty") );
		oRoot.AddElement( _T("Escaped") )->SetValue( _T("a<b>c&d\"e'f") );

		strOut += _T("===== SYNTHETIC programmatic\r\n");
		DumpElement( &oRoot, strOut );

		// Attribute lookup must stay case insensitive, with the later value winning
		AddLine( strOut, _T("LOOKUP_A"), oRoot.GetElementByName( _T("child") )->GetAttributeValue( _T("a") ) );
		AddLine( strOut, _T("LOOKUP_MISSING"), oRoot.GetAttributeValue( _T("Nope"), _T("default") ) );
		AddFlag( strOut, _T("NAMED_CASE"), oRoot.GetElementByName( _T("EMPTY") ) != NULL );
	}

	CFile oFile;
	if ( ! oFile.Open( pszOutFile, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive ) )
		return false;

	const CStringA strUTF8( CW2A( strOut, CP_UTF8 ) );
	oFile.Write( strUTF8.GetString(), (UINT)strUTF8.GetLength() );
	oFile.Close();

	return true;
}
