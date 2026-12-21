#include "StdAfx.h"
#include "Shareaza.h"
#include "Registry.h"
#include "ValueConv.h"

#include <tinyxml2.h>

//////////////////////////////////////////////////////////////////////
// reg.xml backed registry store (all settings are stored in AppData\reg.xml)

namespace
{
	class CRegistryStore
	{
	public:
		CRegistryStore() : m_bLoaded( false ), m_bDirty( false ), m_nBatch( 0 ) {}

		bool EnsureLoaded()
		{
			if ( m_bLoaded )
				return m_pRoot != NULL;

			m_bLoaded = true;

			std::wstring strFile = GetRegistryFilePath();
			if ( m_oDoc.LoadFile( Conv::Utf8( strFile ).c_str() ) == tinyxml2::XML_SUCCESS )
			{
				m_pRoot = m_oDoc.FirstChildElement( "registry" );
			}

			if ( m_pRoot == NULL )
			{
				m_oDoc.Clear();
				m_oDoc.InsertEndChild( m_oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
				m_pRoot = m_oDoc.NewElement( "registry" );
				m_pRoot->SetAttribute( "root", "HKEY_CURRENT_USER\\Software\\Shareaza" );
				m_oDoc.InsertEndChild( m_pRoot );
			}

			return true;
		}

		struct KeyRef
		{
			tinyxml2::XMLElement* pKey;
			bool bFound;
		};

		static std::wstring GetRegistryFilePath()
		{
			return GetShareazaAppDataPath() + L"\\reg.xml";
		}

		static std::wstring BuildKeyPath(const wchar_t* pszSection, const wchar_t* pszSubKey)
		{
			std::wstring strPath;
			if ( pszSubKey && *pszSubKey )
			{
				if ( _tcsnicmp( pszSubKey, L"HKEY_", 5 ) == 0 )
					strPath = pszSubKey;
				else
					strPath = std::wstring( L"HKEY_CURRENT_USER\\" ) + pszSubKey;
			}
			else
			{
				strPath = std::wstring( L"HKEY_CURRENT_USER\\" ) + REGISTRY_KEY;
			}

			if ( pszSection && *pszSection )
			{
				strPath += L"\\";
				strPath += pszSection;
			}
			return strPath;
		}

		static tinyxml2::XMLElement* FindKeyRecursive(tinyxml2::XMLElement* pParent, const std::wstring& strPath)
		{
			if ( pParent == NULL )
				return NULL;

			for ( tinyxml2::XMLElement* pKey = pParent->FirstChildElement( "key" ) ; pKey ; pKey = pKey->NextSiblingElement( "key" ) )
			{
				const char* pszPath = pKey->Attribute( "path" );
				if ( pszPath && _wcsicmp( Conv::Wide( pszPath ).c_str(), strPath.c_str() ) == 0 )
					return pKey;

				tinyxml2::XMLElement* pFound = FindKeyRecursive( pKey, strPath );
				if ( pFound )
					return pFound;
			}
			return NULL;
		}

		tinyxml2::XMLElement* FindKey(const std::wstring& strPath)
		{
			EnsureLoaded();
			return FindKeyRecursive( m_pRoot, strPath );
		}

		tinyxml2::XMLElement* GetOrCreateKey(const std::wstring& strPath)
		{
			tinyxml2::XMLElement* pKey = FindKey( strPath );
			if ( pKey )
				return pKey;

			// Attach under the closest existing parent key; otherwise under <registry>
			tinyxml2::XMLElement* pParentKey = NULL;
			std::wstring strParent = strPath;
			for ( ;; )
			{
				int32_t nSlash = strParent.rfind(  '\\'  );
				if ( nSlash <= 0 )
					break;
				strParent = strParent.substr( 0,  nSlash  );
				pParentKey = FindKey( strParent );
				if ( pParentKey )
					break;
			}
			if ( pParentKey == NULL )
				pParentKey = m_pRoot;

			pKey = m_oDoc.NewElement( "key" );
			pKey->SetAttribute( "path", Conv::Utf8( strPath ).c_str() );
			pParentKey->InsertEndChild( pKey );
			m_bDirty = true;
			return pKey;
		}

		tinyxml2::XMLElement* FindValue(tinyxml2::XMLElement* pKey, const wchar_t* pszName) const
		{
			if ( pKey == NULL )
				return NULL;
			for ( tinyxml2::XMLElement* pValue = pKey->FirstChildElement( "value" ) ; pValue ; pValue = pValue->NextSiblingElement( "value" ) )
			{
				const char* pszValueName = pValue->Attribute( "name" );
				if ( pszValueName && _wcsicmp( Conv::Wide( pszValueName ).c_str(), pszName ) == 0 )
					return pValue;
			}
			return NULL;
		}

		std::wstring GetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszDefault, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue )
			{
				const char* pszType = pValue->Attribute( "type" );
				if ( pszType == NULL || _stricmp( pszType, "REG_SZ" ) == 0 || _stricmp( pszType, "REG_EXPAND_SZ" ) == 0 )
				{
					const char* pszText = pValue->GetText();
					return pszText ? Conv::Wide( pszText ) : std::wstring();
				}
			}
			return pszDefault ? std::wstring( pszDefault ) : std::wstring();
		}

		uint32_t GetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nDefault, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue )
			{
				const char* pszType = pValue->Attribute( "type" );
				if ( pszType && _stricmp( pszType, "REG_DWORD" ) == 0 )
				{
					const char* pszText = pValue->GetText();
					if ( pszText && *pszText )
						return (uint32_t)wcstoul( Conv::Wide( pszText ).c_str(), NULL, 10 );
				}
			}
			return nDefault;
		}

		BOOL SetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszValue, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = GetOrCreateKey( strKeyPath );
			if ( pKey == NULL )
				return FALSE;

			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == NULL )
			{
				pValue = m_oDoc.NewElement( "value" );
				pValue->SetAttribute( "name", Conv::Utf8( pszName ).c_str() );
				pKey->InsertEndChild( pValue );
			}
			pValue->SetAttribute( "type", "REG_SZ" );
			pValue->SetText( pszValue ? Conv::Utf8( pszValue ).c_str() : "" );
			m_bDirty = true;
			AutoFlush();
			return TRUE;
		}

		BOOL SetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nValue, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = GetOrCreateKey( strKeyPath );
			if ( pKey == NULL )
				return FALSE;

			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == NULL )
			{
				pValue = m_oDoc.NewElement( "value" );
				pValue->SetAttribute( "name", Conv::Utf8( pszName ).c_str() );
				pKey->InsertEndChild( pValue );
			}
			pValue->SetAttribute( "type", "REG_DWORD" );
			std::wstring strValue;
			strValue = std::format( L"{}",  (uint32_t)nValue  );
			pValue->SetText( Conv::Utf8( strValue ).c_str() );
			m_bDirty = true;
			AutoFlush();
			return TRUE;
		}

		BOOL DeleteValue(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == NULL )
				return FALSE;

			pKey->DeleteChild( pValue );
			m_bDirty = true;
			AutoFlush();
			return TRUE;
		}

		void GetValueNames(const wchar_t* pszSection, CListCompat<std::wstring>& oNames, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			if ( pKey == NULL )
				return;

			for ( tinyxml2::XMLElement* pValue = pKey->FirstChildElement( "value" ) ; pValue ; pValue = pValue->NextSiblingElement( "value" ) )
			{
				const char* pszName = pValue->Attribute( "name" );
				if ( pszName )
					oNames.push_back( Conv::Wide( pszName ) );
			}
		}

		void BeginBatch() { m_nBatch++; }

		void EndBatch()
		{
			if ( m_nBatch > 0 )
				m_nBatch--;
			if ( m_nBatch == 0 )
				Flush();
		}

		void Flush()
		{
			if ( ! m_bLoaded || ! m_bDirty || m_pRoot == NULL )
				return;
			Save();
		}

		void AutoFlush()
		{
			if ( m_nBatch == 0 )
				Flush();
		}

		void Save()
		{
			tinyxml2::XMLPrinter oPrinter( NULL, false, 0 );
			m_oDoc.Print( &oPrinter );

			size_t nSize = oPrinter.CStrSize();
			if ( nSize > 0 && oPrinter.CStr()[ nSize - 1 ] == 0 )
				nSize--;

			std::wstring strFile = GetRegistryFilePath();
			std::wstring strTemp = strFile + L".tmp";

			HANDLE hFile = CreateFile( strTemp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
			if ( hFile == INVALID_HANDLE_VALUE )
				return;

			uint32_t nWritten = 0;
			BOOL bOk = WriteFile( hFile, oPrinter.CStr(), (uint32_t)nSize, (LPDWORD)&nWritten, NULL );
			CloseHandle( hFile );

			if ( bOk && nWritten == (uint32_t)nSize )
			{
				if ( MoveFileEx( strTemp.c_str(), strFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
					m_bDirty = false;
			}
		}

		tinyxml2::XMLDocument m_oDoc;
		tinyxml2::XMLElement* m_pRoot;
		bool m_bLoaded;
		bool m_bDirty;
		int32_t m_nBatch;
	};

	CRegistryStore& GetStore()
	{
		static CRegistryStore s_oStore;
		return s_oStore;
	}
}

//////////////////////////////////////////////////////////////////////
// CRegistry read a string value

std::wstring CRegistry::GetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszDefault, const wchar_t* pszSubKey, BOOL /*bIgnoreHKCU*/)
{
	return GetStore().GetString( pszSection, pszName, pszDefault, pszSubKey );
}

//////////////////////////////////////////////////////////////////////
// CRegistry read an integer value

uint32_t CRegistry::GetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nDefault, const wchar_t* pszSubKey)
{
	return GetStore().GetDword( pszSection, pszName, nDefault, pszSubKey );
}

//////////////////////////////////////////////////////////////////////
// CRegistry write a string value

BOOL CRegistry::SetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszValue, const wchar_t* pszSubKey)
{
	return GetStore().SetString( pszSection, pszName, pszValue, pszSubKey );
}

//////////////////////////////////////////////////////////////////////
// CRegistry write an int value

BOOL CRegistry::SetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nValue, const wchar_t* pszSubKey)
{
	return GetStore().SetDword( pszSection, pszName, nValue, pszSubKey );
}

BOOL CRegistry::DeleteValue(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszSubKey)
{
	return GetStore().DeleteValue( pszSection, pszName, pszSubKey );
}

void CRegistry::GetValueNames(const wchar_t* pszSection, CListCompat<std::wstring>& oNames, const wchar_t* pszSubKey)
{
	GetStore().GetValueNames( pszSection, oNames, pszSubKey );
}

void CRegistry::BeginBatch()
{
	GetStore().BeginBatch();
}

void CRegistry::EndBatch()
{
	GetStore().EndBatch();
}

void CRegistry::Flush()
{
	GetStore().Flush();
}
