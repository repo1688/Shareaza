

#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "GProfile.h"
#include "G2Packet.h"
#include "XML.h"


#define WORDLIM(x)  (uint16_t)( ( (x) < 0 ) ? 0 : ( ( (x) > 65535 ) ? 65535 : (x) ) )

const wchar_t* CGProfile::xmlns = L"http://www.shareaza.com/schemas/GProfile.xsd";

CGProfile	MyProfile;


//////////////////////////////////////////////////////////////////////
// CGProfile construction

CGProfile::CGProfile() :
	m_pXML( new CXMLElement( NULL, L"gProfile" ) )
{
	assert( m_pXML );
	VERIFY( m_pXML->AddAttribute( L"xmlns", xmlns ) );
}

CGProfile::~CGProfile()
{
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
	m_pXMLExport.Free();
	m_pXMLExport.Attach( m_pXML->Clone() );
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
	VERIFY( ShareazaCreateGuid( reinterpret_cast< GUID* > ( &tmp[0] ) ) );
	
	VERIFY( tmp.validate() );
	oGUID = tmp;

	CXMLElement* pGnutella = m_pXML->GetElementByName( L"gnutella", TRUE );
	VERIFY( pGnutella->AddAttribute( L"guid", tmp.toString().c_str() ) ) ;

	CreateBT();
}

void CGProfile::CreateBT()
{
	// Convert Gnutella GUID (128 bits) to BitTorrent GUID (160 bits)
	Hashes::BtGuid tmp_bt;
	CopyMemory( &tmp_bt[0], &((Hashes::Guid)oGUID)[0], ((Hashes::Guid)oGUID).byteCount );
	for ( size_t nByte = ((Hashes::Guid)oGUID).byteCount ; nByte < tmp_bt.byteCount ; nByte++ )
		tmp_bt[ nByte ] = GetRandomNum( 0ui8, _UI8_MAX );
	
	VERIFY( tmp_bt.validate() );
	oGUIDBT = tmp_bt;

	CXMLElement* pBitTorrent = m_pXML->GetElementByName( L"bittorrent", TRUE );
	VERIFY( pBitTorrent->AddAttribute( L"guid", tmp_bt.toString().c_str() ) );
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
	CRazaFile pFile;
	if ( ! pFile.Open( ( Settings.General.UserPath + L"\\Data\\Profile.xml" ).c_str(),
		CRazaFile::modeWrite | CRazaFile::modeCreate ) )
		return FALSE;

	std::string strUTF8 = UTF8Encode( m_pXML->ToString( TRUE, TRUE ) );
	pFile.Write( strUTF8.c_str(), strUTF8.length() );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CGProfile XML assignment

BOOL CGProfile::FromXML(const CXMLElement* pXML)
{
	// Checking XML for validness
	if ( pXML == NULL ||
		 _wcsicmp( pXML->GetAttributeValue( L"xmlns" ).c_str(), xmlns ) ||
		 pXML->IsNamed( L"gProfile" ) == FALSE )
		 return FALSE;

	// Loading Gnutella GUID (required)
	const CXMLElement* pGnutella = pXML->GetElementByName( L"gnutella" );
	if ( pGnutella == NULL )
		return FALSE;

	Hashes::Guid tmp;
	if ( ! tmp.fromString( pGnutella->GetAttributeValue( L"guid" ).c_str() ) )
		return FALSE;

	oGUID = tmp;

	// Loading BitTorrent GUID (optional)
	if ( const CXMLElement* pBitTorrent = pXML->GetElementByName( L"bittorrent" ) )
	{
		Hashes::BtGuid tmp_bt;
		if ( tmp_bt.fromString( pBitTorrent->GetAttributeValue( L"guid" ).c_str() ) )
			oGUIDBT = tmp_bt;
	}

	// Replace XML
	m_pXML.Free();
	m_pXML.Attach( const_cast< CXMLElement* >( pXML ) );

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

std::wstring CGProfile::GetLocation() const
{
	if ( const CXMLElement* pLocation = m_pXML->GetElementByName( L"location" ) )
	{
		if ( const CXMLElement* pPolitical = pLocation->GetElementByName( L"political" ) )
		{
			std::wstring strCity = pPolitical->GetAttributeValue( L"city" );
			std::wstring strState = pPolitical->GetAttributeValue( L"state" );
			std::wstring strCountry = pPolitical->GetAttributeValue( L"country" );

			std::wstring str = strCity;
			if ( strState.length() )
			{
				if ( str.length() ) str += L", ";
				str += strState;
			}
			if ( strCountry.length() )
			{
				if ( str.length() ) str += L", ";
				str += strCountry;
			}

			return str;
		}
	}
	return std::wstring();
}

std::wstring CGProfile::GetContact(const wchar_t* pszType) const
{
	if ( const CXMLElement* pContacts = m_pXML->GetElementByName( L"contacts" ) )
	{
		for ( POSITION pos = pContacts->GetElementIterator() ; pos ; )
		{
			const CXMLElement* pGroup = pContacts->GetNextElement( pos );

			if ( pGroup->IsNamed( L"group" ) &&
				 _wcsicmp( pGroup->GetAttributeValue( L"type" ).c_str(), pszType ) == 0 )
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
			if ( _stscanf( pCoordinates->GetAttributeValue( L"latitude" ).c_str() , L"%f", &nLatitude  ) == 1 &&
				 _stscanf( pCoordinates->GetAttributeValue( L"longitude" ).c_str(), L"%f", &nLongitude ) == 1 )
			{
				return ( (uint32_t)WORDLIM( ( nLatitude  + 90.0f )  * 65535.0f / 180.0f ) << 16 ) +
						 (uint32_t)WORDLIM( ( nLongitude + 180.0f ) * 65535.0f / 360.0f );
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

	CRazaFile pFile;
	if ( ! pFile.Open( strPath.c_str(), CRazaFile::modeRead ) )
		return NULL;

	int32_t nPos = strPath.rfind(  '\\'  );
	if ( nPos >= 0 )
		strPath = strPath.substr( (std::min)( size_t(  nPos + 1  ), strPath.size() ) );

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PROFILE_AVATAR );
	if ( ! pPacket )
		return NULL;

	pPacket->WritePacket( G2_PACKET_NAME, pPacket->GetStringLen( strPath.c_str() ) );
	pPacket->WriteString( strPath.c_str(), FALSE );

	pPacket->WritePacket( G2_PACKET_BODY, (uint32_t)pFile.GetLength() );
	if ( LPBYTE pBody = pPacket->WriteGetPointer( (uint32_t)pFile.GetLength() ) )
	{
		pFile.Read( pBody, (uint32_t)pFile.GetLength() );
	}

	return pPacket;
}

//////////////////////////////////////////////////////////////////////
// CGProfile serialize

