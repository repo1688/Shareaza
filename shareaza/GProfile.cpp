
#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "GProfile.h"
#include "G2Packet.h"
#include "XML.h"

inline uint16_t WordLim(float fValue)
{
	if ( fValue < 0.0f ) return 0;
	if ( fValue > 65535.0f ) return 65535;
	return (uint16_t)fValue;
}

const wchar_t* CGProfile::xmlns = L"http://www.shareaza.com/schemas/GProfile.xsd";

CGProfile	MyProfile;

//////////////////////////////////////////////////////////////////////
// CGProfile construction

CGProfile::CGProfile() :
	m_pXML( new CXMLElement( nullptr, L"gProfile" ) ),
	m_pXMLExport( nullptr )
{
	assert( m_pXML );
	Verify( m_pXML->AddAttribute( L"xmlns", xmlns ) );
}

CGProfile::~CGProfile()
{
	delete m_pXML;
	delete m_pXMLExport;
}

//////////////////////////////////////////////////////////////////////
// CGProfile access

bool CGProfile::IsValid() const
{
	// The whole identity and location tags are deleted if no attributes are present
	return ( this && m_pXML && (
		m_pXML->GetElementByName( L"identity" ) ||
		m_pXML->GetElementByName( L"location" ) ) );
}

CXMLElement* CGProfile::GetXML(const wchar_t* pszElement, bool bCreate)
{
	if ( pszElement )
		return m_pXML->GetElementByName( pszElement, bCreate );

	// Remove "avatar" element
	delete m_pXMLExport;
	m_pXMLExport = m_pXML->Clone();
	if ( CXMLElement* pAvatar = m_pXMLExport->GetElementByName( L"avatar", false ) )
	{
		pAvatar->Delete();
	}

	return m_pXMLExport;
}

//////////////////////////////////////////////////////////////////////
// CGProfile core

void CGProfile::Create()
{
	// Generate new Gnutella GUID
	Hashes::Guid tmp;
	Verify( ShareazaCreateGuid( &tmp[ 0 ] ) );
	
	Verify( tmp.validate() );
	oGUID.Assign( tmp );

	CXMLElement* pGnutella = m_pXML->GetElementByName( L"gnutella", true );
	Verify( pGnutella->AddAttribute( L"guid", tmp.toString().c_str() ) ) ;

	CreateBT();
}

void CGProfile::CreateBT()
{
	// Convert Gnutella GUID (128 bits) to BitTorrent GUID (160 bits)
	Hashes::BtGuid tmp_bt;
	std::memcpy( &tmp_bt[0], &((Hashes::Guid)oGUID)[0], ((Hashes::Guid)oGUID).byteCount );
	for ( size_t nByte = ((Hashes::Guid)oGUID).byteCount ; nByte < tmp_bt.byteCount ; nByte++ )
		tmp_bt[ nByte ] = GetRandomNum( uint8_t(0), std::numeric_limits< uint8_t >::max() );
	
	Verify( tmp_bt.validate() );
	oGUIDBT.Assign( tmp_bt );

	CXMLElement* pBitTorrent = m_pXML->GetElementByName( L"bittorrent", true );
	Verify( pBitTorrent->AddAttribute( L"guid", tmp_bt.toString().c_str() ) );
}

//////////////////////////////////////////////////////////////////////
// CGProfile loading and saving

bool CGProfile::Load()
{
	const CXMLElement* pXML = CXMLElement::FromFile(
		( Settings.General.UserPath + L"\\Data\\Profile.xml" ).c_str(), true );
	if ( pXML == nullptr )
	{
		Create();

		return false;
	}

	if ( ! FromXML( pXML ) )
	{
		delete pXML;
		return false;
	}
		
	if ( ! (Hashes::BtGuid)oGUIDBT )
	{
		// Upgrade
		CreateBT();
		Save();
	}

	return true;
}

bool CGProfile::Save()
{
	uv_file hFile;
	{ uv_fs_t oFs38 = {}; hFile = uv_fs_open( nullptr, &oFs38, RazaUtf16ToUtf8( ( Settings.General.UserPath + L"\\Data\\Profile.xml" ).c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs38 ); }
	if ( hFile == -1 )
		return false;

	const std::string strUTF8 = UTF8Encode( m_pXML->ToString( true, true ) );
	int64_t nWritten;
	{ uv_fs_t oFs39 = {}; uv_buf_t oBuf39 = uv_buf_init( reinterpret_cast< char* >( const_cast< void* >( static_cast< const void* >( strUTF8.data() ) ) ), static_cast< unsigned int >( strUTF8.length() ) ); nWritten = ( (hFile) < 0 || (strUTF8.length()) == 0 ) ? -1 : uv_fs_write( nullptr, &oFs39, hFile, &oBuf39, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs39 ); }
	{ uv_fs_t oFs40 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs40, hFile, nullptr ); uv_fs_req_cleanup( &oFs40 ); } }
	const bool bOk = ( nWritten == static_cast< int64_t >( strUTF8.length() ) );

	return bOk;
}

//////////////////////////////////////////////////////////////////////
// CGProfile XML assignment

bool CGProfile::FromXML(const CXMLElement* pXML)
{
	// Checking XML for validness
	if ( pXML == nullptr ||
		 RazaStrICmp( pXML->GetAttributeValue( L"xmlns" ).c_str(), xmlns ) ||
		 pXML->IsNamed( L"gProfile" ) == false )
		 return false;

	// Loading Gnutella GUID (required)
	const CXMLElement* pGnutella = pXML->GetElementByName( L"gnutella" );
	if ( pGnutella == nullptr )
		return false;

	Hashes::Guid tmp;
	if ( ! tmp.fromString( pGnutella->GetAttributeValue( L"guid" ).c_str() ) )
		return false;

	oGUID.Assign( tmp );

	// Loading BitTorrent GUID (optional)
	if ( const CXMLElement* pBitTorrent = pXML->GetElementByName( L"bittorrent" ) )
	{
		Hashes::BtGuid tmp_bt;
		if ( tmp_bt.fromString( pBitTorrent->GetAttributeValue( L"guid" ).c_str() ) )
			oGUIDBT.Assign( tmp_bt );
	}

	// Replace XML
	delete m_pXML;
	m_pXML = const_cast< CXMLElement* >( pXML );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CGProfile field access

std::wstring CGProfile::GetNick() const
{
	if ( const CXMLElement* pIdentity = m_pXML->GetElementByName( L"identity" ) )
	{
		if ( const CXMLElement* pHandle = pIdentity->GetElementByName( L"handle" ) )
		{
			return pHandle->GetAttributeValue( L"primary" );
		}
	}
	return std::wstring();
}

std::wstring CGProfile::GetContact(const wchar_t* pszType) const
{
	if ( const CXMLElement* pContacts = m_pXML->GetElementByName( L"contacts" ) )
	{
		for ( auto pos = pContacts->GetElements().begin() ; pos != pContacts->GetElements().end() ; )
		{
			const CXMLElement* pGroup = *pos++;

			if ( pGroup->IsNamed( L"group" ) &&
				 RazaStrICmp( pGroup->GetAttributeValue( L"type" ).c_str(), pszType ) == 0 )
			{
				if ( const CXMLElement* pAddress = pGroup->GetElementByName( L"address" ) )
				{
					return pAddress->GetAttributeValue( L"content" );
				}
			}
		}
	}
	return std::wstring();
}

uint32_t CGProfile::GetPackedGPS() const
{
	if ( const CXMLElement* pLocation = m_pXML->GetElementByName( L"location" ) )
	{
		if ( const CXMLElement* pCoordinates = pLocation->GetElementByName( L"coordinates" ) )
		{
			float nLatitude = 0, nLongitude = 0;
			if ( std::swscanf( pCoordinates->GetAttributeValue( L"latitude" ).c_str() , L"%f", &nLatitude  ) == 1 &&
				 std::swscanf( pCoordinates->GetAttributeValue( L"longitude" ).c_str(), L"%f", &nLongitude ) == 1 )
			{
				return ( (uint32_t)WordLim( ( nLatitude  + 90.0f )  * 65535.0f / 180.0f ) << 16 ) +
						 (uint32_t)WordLim( ( nLongitude + 180.0f ) * 65535.0f / 360.0f );
			}
		}
	}
	return 0;
}

//////////////////////////////////////////////////////////////////////
// CGProfile create avatar packet

CG2Packet* CGProfile::CreateAvatar() const
{
	const CXMLElement* pAvatar = m_pXML->GetElementByName( L"avatar" );
	if ( pAvatar == nullptr )
		return nullptr;

	std::wstring strPath = pAvatar->GetAttributeValue( L"path" );
	if ( strPath.empty() )
		return nullptr;

	uv_file hFile;
	{ uv_fs_t oFs41 = {}; hFile = uv_fs_open( nullptr, &oFs41, RazaUtf16ToUtf8( strPath.c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs41 ); }
	if ( hFile == -1 )
		return nullptr;

	int32_t nPos = strPath.rfind(  '\\'  );
	if ( nPos >= 0 )
		strPath = strPath.substr( std::min( size_t(  nPos + 1  ), strPath.size() ) );

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PROFILE_AVATAR );
	if ( ! pPacket )
		return nullptr;

	pPacket->WritePacket( G2_PACKET_NAME, pPacket->GetStringLen( strPath.c_str() ) );
	pPacket->WriteString( strPath.c_str(), false );

	int64_t nSize;
	{ uv_fs_t oFs42 = {}; const int nRes42 = uv_fs_fstat( nullptr, &oFs42, hFile, nullptr ); nSize = nRes42 < 0 ? -1 : static_cast< int64_t >( oFs42.statbuf.st_size ); uv_fs_req_cleanup( &oFs42 ); }
	const uint32_t dwSize = nSize > 0 ? static_cast< uint32_t >( nSize ) : 0;
	pPacket->WritePacket( G2_PACKET_BODY, dwSize );
	if ( uint8_t* pBody = pPacket->WriteGetPointer( dwSize ) )
	{
		int64_t nReadBody = 0;
		{ uv_fs_t oFsM5 = {}; uv_buf_t oBufM5 = uv_buf_init( reinterpret_cast< char* >( pBody ), static_cast< unsigned int >( dwSize ) ); nReadBody = ( (hFile) < 0 || (dwSize) == 0 ) ? -1 : uv_fs_read( nullptr, &oFsM5, hFile, &oBufM5, 1, -1, nullptr ); uv_fs_req_cleanup( &oFsM5 ); }
		if ( nReadBody < 0 )
			CRazaFileException::ThrowOsError( static_cast< uint32_t >( errno ) );
	}
	{ uv_fs_t oFs43 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs43, hFile, nullptr ); uv_fs_req_cleanup( &oFs43 ); } }

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CGProfile serialize

