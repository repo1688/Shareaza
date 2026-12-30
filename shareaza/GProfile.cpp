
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
	m_pXML( new CXMLElement( NULL, L"gProfile" ) ),
	m_pXMLExport( NULL )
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

BOOL CGProfile::IsValid() const
{
	// The whole identity and location tags are deleted if no attributes are present
	return ( this && m_pXML && (
		m_pXML->GetElementByName( L"identity" ) ||
		m_pXML->GetElementByName( L"location" ) ) );
}

CXMLElement* CGProfile::GetXML(const wchar_t* pszElement, BOOL bCreate)
{
	if ( pszElement )
		return m_pXML->GetElementByName( pszElement, bCreate );

	// Remove "avatar" element
	delete m_pXMLExport;
	m_pXMLExport = m_pXML->Clone();
	if ( CXMLElement* pAvatar = m_pXMLExport->GetElementByName( L"avatar", FALSE ) )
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
	Verify( ShareazaCreateGuid( reinterpret_cast< GUID* > ( &tmp[0] ) ) );
	
	Verify( tmp.validate() );
	oGUID.Assign( tmp );

	CXMLElement* pGnutella = m_pXML->GetElementByName( L"gnutella", TRUE );
	Verify( pGnutella->AddAttribute( L"guid", tmp.toString().c_str() ) ) ;

	CreateBT();
}

void CGProfile::CreateBT()
{
	// Convert Gnutella GUID (128 bits) to BitTorrent GUID (160 bits)
	Hashes::BtGuid tmp_bt;
	CopyMemory( &tmp_bt[0], &((Hashes::Guid)oGUID)[0], ((Hashes::Guid)oGUID).byteCount );
	for ( size_t nByte = ((Hashes::Guid)oGUID).byteCount ; nByte < tmp_bt.byteCount ; nByte++ )
		tmp_bt[ nByte ] = GetRandomNum( uint8_t(0), uint8_t(_UI8_MAX) );
	
	Verify( tmp_bt.validate() );
	oGUIDBT.Assign( tmp_bt );

	CXMLElement* pBitTorrent = m_pXML->GetElementByName( L"bittorrent", TRUE );
	Verify( pBitTorrent->AddAttribute( L"guid", tmp_bt.toString().c_str() ) );
}

//////////////////////////////////////////////////////////////////////
// CGProfile loading and saving

BOOL CGProfile::Load()
{
	const CXMLElement* pXML = CXMLElement::FromFile(
		( Settings.General.UserPath + L"\\Data\\Profile.xml" ).c_str(), TRUE );
	if ( pXML == NULL )
	{
		Create();

		return FALSE;
	}

	if ( ! FromXML( pXML ) )
	{
		delete pXML;
		return FALSE;
	}
		
	if ( ! (Hashes::BtGuid)oGUIDBT )
	{
		// Upgrade
		CreateBT();
		Save();
	}

	return TRUE;
}

BOOL CGProfile::Save()
{
	HANDLE hFile = CreateFileW( ( Settings.General.UserPath + L"\\Data\\Profile.xml" ).c_str(),
		GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
		return FALSE;

	std::string strUTF8 = UTF8Encode( m_pXML->ToString( TRUE, TRUE ) );
	DWORD dwWritten = 0;
	BOOL bOk = WriteFile( hFile, strUTF8.c_str(), (DWORD)strUTF8.length(), &dwWritten, NULL ) &&
		dwWritten == strUTF8.length();
	CloseHandle( hFile );

	return bOk;
}

//////////////////////////////////////////////////////////////////////
// CGProfile XML assignment

BOOL CGProfile::FromXML(const CXMLElement* pXML)
{
	// Checking XML for validness
	if ( pXML == NULL ||
		 RazaStrICmp( pXML->GetAttributeValue( L"xmlns" ).c_str(), xmlns ) ||
		 pXML->IsNamed( L"gProfile" ) == FALSE )
		 return FALSE;

	// Loading Gnutella GUID (required)
	const CXMLElement* pGnutella = pXML->GetElementByName( L"gnutella" );
	if ( pGnutella == NULL )
		return FALSE;

	Hashes::Guid tmp;
	if ( ! tmp.fromString( pGnutella->GetAttributeValue( L"guid" ).c_str() ) )
		return FALSE;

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

	return TRUE;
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
	if ( pAvatar == NULL )
		return NULL;

	std::wstring strPath = pAvatar->GetAttributeValue( L"path" );
	if ( strPath.empty() )
		return NULL;

	HANDLE hFile = CreateFileW( strPath.c_str(), GENERIC_READ, 0, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
		return NULL;

	int32_t nPos = strPath.rfind(  '\\'  );
	if ( nPos >= 0 )
		strPath = strPath.substr( std::min( size_t(  nPos + 1  ), strPath.size() ) );

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PROFILE_AVATAR );
	if ( ! pPacket )
		return NULL;

	pPacket->WritePacket( G2_PACKET_NAME, pPacket->GetStringLen( strPath.c_str() ) );
	pPacket->WriteString( strPath.c_str(), FALSE );

	LARGE_INTEGER liSize = {};
	GetFileSizeEx( hFile, &liSize );
	DWORD dwSize = (DWORD)liSize.QuadPart;
	pPacket->WritePacket( G2_PACKET_BODY, dwSize );
	if ( LPBYTE pBody = pPacket->WriteGetPointer( dwSize ) )
	{
		DWORD dwRead = 0;
		if ( ! ReadFile( hFile, pBody, dwSize, &dwRead, NULL ) )
			CRazaFileException::ThrowOsError( GetLastError() );
	}
	CloseHandle( hFile );

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CGProfile serialize

