#pragma once

class CXMLElement;
class CG2Packet;


class CGProfile : public CComObject
{
// Construction
public:
	CGProfile();
	virtual ~CGProfile();

	// Gnutella GUID (128 bit)
	CGuarded< Hashes::Guid >	oGUID;
	// BitTorrent GUID (160 bit), first 128 bit are same as oGUID
	CGuarded< Hashes::BtGuid >	oGUIDBT;

	// Create default local profile
	void			Create();
	// Create remote profile from XML
	BOOL			FromXML(const CXMLElement* pXML);
	// Load local profile from file at Shareaza start up
	BOOL			Load();
	// Save local profile to file
	BOOL			Save();
	// Load/Save browsed host profile

	BOOL			IsValid() const;

	CXMLElement*	GetXML(const wchar_t* pszElement = NULL, BOOL bCreate = FALSE);
	std::wstring			GetNick() const;
	std::wstring			GetContact(const wchar_t* pszType) const;
	std::wstring			GetLocation() const;
	uint32_t			GetPackedGPS() const;

	CG2Packet*		CreateAvatar() const;

protected:
	CAutoPtr< CXMLElement >	m_pXML;			// Real profile
	CAutoPtr< CXMLElement >	m_pXMLExport;	// Profile for export recreated from m_pXML by GetXML()
	static const wchar_t*	xmlns;

	// Create BitTorrent GUID from Gnutella GUID
	void			CreateBT();
};

extern CGProfile MyProfile;
