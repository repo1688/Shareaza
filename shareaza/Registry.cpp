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
		CRegistryStore() : m_pRoot( nullptr ), m_bLoaded( false ), m_bDirty( false ), m_nBatch( 0 ) {}

		bool EnsureLoaded()
		{
			if ( m_bLoaded )
				return m_pRoot != nullptr;

			m_bLoaded = true;

			std::wstring strFile = GetRegistryFilePath();
			if ( m_oDoc.LoadFile( Conv::Utf8( strFile ).c_str() ) == tinyxml2::XML_SUCCESS )
			{
				m_pRoot = m_oDoc.FirstChildElement( "registry" );
			}

			if ( m_pRoot == nullptr )
			{
				m_oDoc.Clear();
				m_oDoc.InsertEndChild( m_oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
				m_pRoot = m_oDoc.NewElement( "registry" );
				m_pRoot->SetAttribute( "root", "HKEY_CURRENT_USER\\Software\\Shareaza" );
				m_oDoc.InsertEndChild( m_pRoot );
			}

			return true;
		}

		static std::wstring GetRegistryFilePath()
		{
			return GetShareazaAppDataPath() + L"\\reg.xml";
		}

		static std::wstring BuildKeyPath(const wchar_t* pszSection, const wchar_t* pszSubKey)
		{
			std::wstring strPath;
			if ( pszSubKey && *pszSubKey )
			{
				if ( RazaStrNICmp( pszSubKey, L"HKEY_", 5 ) == 0 )
					strPath = pszSubKey;
				else
					strPath = std::wstring( L"HKEY_CURRENT_USER\\" ) + pszSubKey;
			}
			else
			{
				strPath = L"HKEY_CURRENT_USER\\Software\\Shareaza\\Shareaza";
			}

			if ( pszSection && *pszSection )
			{
				strPath += L"\\";
				strPath += pszSection;
			}
			return strPath;
		}

		static tinyxml2::XMLElement* FindPreConnectRecursive(tinyxml2::XMLElement* pParent)
		{
			if ( pParent == nullptr )
				return nullptr;

			for ( tinyxml2::XMLElement* pChild = pParent->FirstChildElement() ; pChild ; pChild = pChild->NextSiblingElement() )
			{
				if ( RazaStrICmp( pChild->Name(), "PreConnect" ) == 0 )
					return pChild;

				tinyxml2::XMLElement* pFound = FindPreConnectRecursive( pChild );
				if ( pFound )
					return pFound;
			}
			return nullptr;
		}

		static std::wstring TrimWhitespace(const std::wstring& s)
		{
			size_t nBegin = s.find_first_not_of( L" \t\r\n" );
			if ( nBegin == std::wstring::npos ) return std::wstring();
			size_t nEnd = s.find_last_not_of( L" \t\r\n" );
			return s.substr( nBegin, nEnd - nBegin + 1 );
		}

		static bool ParseHostPort(const std::wstring& sText, std::wstring& sHost, uint16_t& nPort)
		{

			std::wstring s = TrimWhitespace( sText );
			size_t nColon = std::wstring::npos;
			if ( ! s.empty() && s[ 0 ] == L'[' )
			{
				size_t nClose = s.find( L']' );
				if ( nClose == std::wstring::npos )
					return false;
				sHost = TrimWhitespace( s.substr( 1, nClose - 1 ) );
				nColon = s.find( L':', nClose + 1 );
			}
			else
			{
				nColon = s.rfind( L':' );
				if ( nColon != std::wstring::npos )
					sHost = TrimWhitespace( s.substr( 0, nColon ) );
			}
			if ( sHost.empty() || nColon == std::wstring::npos )
				return false;

			std::wstring sPort = TrimWhitespace( s.substr( nColon + 1 ) );
			if ( sPort.empty() )
				return false;
			wchar_t* pszEnd = nullptr;
			unsigned long nValue = wcstoul( sPort.c_str(), &pszEnd, 10 );
			if ( ! pszEnd || *pszEnd != 0 || nValue == 0 || nValue > 65535 )
				return false;

			nPort = (uint16_t)nValue;
			return true;
		}

		static std::wstring NormalizeProtocol(const wchar_t* pszProtocol)
		{
			if ( ! pszProtocol )
				return std::wstring();
			std::wstring s = pszProtocol;
			for ( wchar_t& ch : s ) ch = (wchar_t)RazaToLower16( ch );
			if ( s == L"bt" || s == L"bit" || s == L"bittorrent" )
				return L"bt";
			if ( s == L"ed2k" || s == L"donkey" || s == L"edonkey" )
				return L"ed2k";
			return std::wstring();
		}

		void GetPreConnect(std::vector<CPreConnectItem>& oItems)
		{
			oItems.clear();
			EnsureLoaded();
			tinyxml2::XMLElement* pNode = FindPreConnectRecursive( m_pRoot );
			if ( pNode == nullptr )
				return;

			for ( tinyxml2::XMLElement* pItem = pNode->FirstChildElement( "item" ) ; pItem ; pItem = pItem->NextSiblingElement( "item" ) )
			{
				std::wstring sProtocol = NormalizeProtocol( Conv::Wide( pItem->Attribute( "protocol" ) ? pItem->Attribute( "protocol" ) : "" ).c_str() );
				if ( sProtocol.empty() )
					continue;

				std::wstring sHost;
				uint16_t nPort = 0;
				const char* pszText = pItem->GetText();
				if ( ! pszText || ! ParseHostPort( Conv::Wide( pszText ), sHost, nPort ) )
				{
					const char* pszHost = pItem->Attribute( "host" );
					const char* pszPort = pItem->Attribute( "port" );
					if ( ! pszHost || ! pszPort )
						continue;
					sHost = Conv::Wide( pszHost );
					std::wstring sPort = Conv::Wide( pszPort );
					wchar_t* pszEnd = nullptr;
					unsigned long nValue = wcstoul( sPort.c_str(), &pszEnd, 10 );
					if ( ! pszEnd || *pszEnd != 0 || nValue == 0 || nValue > 65535 )
						continue;
					nPort = (uint16_t)nValue;
				}

				bool bDuplicate = false;
				for ( const CPreConnectItem& oExisting : oItems )
					if ( oExisting.m_sProtocol == sProtocol && oExisting.m_sHost == sHost && oExisting.m_nPort == nPort )
						{ bDuplicate = true; break; }
				if ( ! bDuplicate )
					oItems.push_back( CPreConnectItem{ sProtocol, sHost, nPort } );
			}
		}

		static tinyxml2::XMLElement* FindKeyRecursive(tinyxml2::XMLElement* pParent, const std::wstring& strPath)
		{
			if ( pParent == nullptr )
				return nullptr;

			for ( tinyxml2::XMLElement* pKey = pParent->FirstChildElement( "key" ) ; pKey ; pKey = pKey->NextSiblingElement( "key" ) )
			{
				const char* pszPath = pKey->Attribute( "path" );
				if ( pszPath && RazaStrICmp( Conv::Wide( pszPath ).c_str(), strPath.c_str() ) == 0 )
					return pKey;

				tinyxml2::XMLElement* pFound = FindKeyRecursive( pKey, strPath );
				if ( pFound )
					return pFound;
			}
			return nullptr;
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
			tinyxml2::XMLElement* pParentKey = nullptr;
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
			if ( pParentKey == nullptr )
				pParentKey = m_pRoot;

			pKey = m_oDoc.NewElement( "key" );
			pKey->SetAttribute( "path", Conv::Utf8( strPath ).c_str() );
			pParentKey->InsertEndChild( pKey );
			m_bDirty = true;
			return pKey;
		}

		tinyxml2::XMLElement* FindValue(tinyxml2::XMLElement* pKey, const wchar_t* pszName) const
		{
			if ( pKey == nullptr )
				return nullptr;
			for ( tinyxml2::XMLElement* pValue = pKey->FirstChildElement( "value" ) ; pValue ; pValue = pValue->NextSiblingElement( "value" ) )
			{
				const char* pszValueName = pValue->Attribute( "name" );
				if ( pszValueName && RazaStrICmp( Conv::Wide( pszValueName ).c_str(), pszName ) == 0 )
					return pValue;
			}
			return nullptr;
		}

		std::wstring GetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszDefault, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue )
			{
				const char* pszType = pValue->Attribute( "type" );
				if ( pszType == nullptr || RazaStrICmp( pszType, "REG_SZ" ) == 0 || RazaStrICmp( pszType, "REG_EXPAND_SZ" ) == 0 )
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
				if ( pszType && RazaStrICmp( pszType, "REG_DWORD" ) == 0 )
				{
					const char* pszText = pValue->GetText();
					if ( pszText && *pszText )
						return (uint32_t)wcstoul( Conv::Wide( pszText ).c_str(), nullptr, 10 );
				}
			}
			return nDefault;
		}

		bool SetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszValue, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = GetOrCreateKey( strKeyPath );
			if ( pKey == nullptr )
				return false;

			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == nullptr )
			{
				pValue = m_oDoc.NewElement( "value" );
				pValue->SetAttribute( "name", Conv::Utf8( pszName ).c_str() );
				pKey->InsertEndChild( pValue );
			}
			pValue->SetAttribute( "type", "REG_SZ" );
			pValue->SetText( pszValue ? Conv::Utf8( pszValue ).c_str() : "" );
			m_bDirty = true;
			AutoFlush();
			return true;
		}

		bool SetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nValue, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = GetOrCreateKey( strKeyPath );
			if ( pKey == nullptr )
				return false;

			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == nullptr )
			{
				pValue = m_oDoc.NewElement( "value" );
				pValue->SetAttribute( "name", Conv::Utf8( pszName ).c_str() );
				pKey->InsertEndChild( pValue );
			}
			pValue->SetAttribute( "type", "REG_DWORD" );
			std::wstring strValue;
			strValue = std::to_wstring( (uint32_t)nValue );
			pValue->SetText( Conv::Utf8( strValue ).c_str() );
			m_bDirty = true;
			AutoFlush();
			return true;
		}

		bool DeleteValue(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			tinyxml2::XMLElement* pValue = FindValue( pKey, pszName );
			if ( pValue == nullptr )
				return false;

			pKey->DeleteChild( pValue );
			m_bDirty = true;
			AutoFlush();
			return true;
		}

		void GetValueNames(const wchar_t* pszSection, std::list<std::wstring>& oNames, const wchar_t* pszSubKey)
		{
			std::wstring strKeyPath = BuildKeyPath( pszSection, pszSubKey );
			tinyxml2::XMLElement* pKey = FindKey( strKeyPath );
			if ( pKey == nullptr )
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
			if ( ! m_bLoaded || ! m_bDirty || m_pRoot == nullptr )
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
			tinyxml2::XMLPrinter oPrinter( nullptr, false, 0 );
			m_oDoc.Print( &oPrinter );

			size_t nSize = oPrinter.CStrSize();
			if ( nSize > 0 && oPrinter.CStr()[ nSize - 1 ] == 0 )
				nSize--;

			std::wstring strFile = GetRegistryFilePath();
			std::wstring strTemp = strFile + L".tmp";

			uv_file hFile;
			{ uv_fs_t oFs69 = {}; hFile = uv_fs_open( nullptr, &oFs69, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs69 ); }
			if ( hFile == -1 )
				return;

			int64_t nWritten;
			{ uv_fs_t oFs70 = {}; uv_buf_t oBuf70 = uv_buf_init( reinterpret_cast< char* >( const_cast< void* >( static_cast< const void* >( oPrinter.CStr() ) ) ), static_cast< unsigned int >( nSize ) ); nWritten = ( (hFile) < 0 || (nSize) == 0 ) ? -1 : uv_fs_write( nullptr, &oFs70, hFile, &oBuf70, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs70 ); }
			{ uv_fs_t oFs71 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs71, hFile, nullptr ); uv_fs_req_cleanup( &oFs71 ); } }

			if ( nWritten == static_cast< int64_t >( nSize ) )
			{
				uv_fs_t oFsM19 = {}; const int nResM19 = uv_fs_rename( nullptr, &oFsM19, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM19 ); if ( nResM19 == 0 )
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
// CRegistry read pre-configured peer endpoints

void CRegistry::GetPreConnect(std::vector<CPreConnectItem>& oItems)
{
	GetStore().GetPreConnect( oItems );
}

//////////////////////////////////////////////////////////////////////
// CRegistry read a string value

std::wstring CRegistry::GetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszDefault, const wchar_t* pszSubKey, bool /*bIgnoreHKCU*/)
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

bool CRegistry::SetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszValue, const wchar_t* pszSubKey)
{
	return GetStore().SetString( pszSection, pszName, pszValue, pszSubKey );
}

//////////////////////////////////////////////////////////////////////
// CRegistry write an int value

bool CRegistry::SetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nValue, const wchar_t* pszSubKey)
{
	return GetStore().SetDword( pszSection, pszName, nValue, pszSubKey );
}

bool CRegistry::DeleteValue(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszSubKey)
{
	return GetStore().DeleteValue( pszSection, pszName, pszSubKey );
}

void CRegistry::GetValueNames(const wchar_t* pszSection, std::list<std::wstring>& oNames, const wchar_t* pszSubKey)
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
