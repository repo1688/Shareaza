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
	CGuardedGuid	oGUID;
	// BitTorrent GUID (160 bit), first 128 bit are same as oGUID
	CGuardedBtGuid	oGUIDBT;

	// Create default local profile
	void			Create();
	// Create remote profile from XML
	bool			FromXML(const CXMLElement* pXML);
	// Load local profile from file at Shareaza start up
	bool			Load();
	// Save local profile to file
	bool			Save();
	// Load/Save browsed host profile

	bool			IsValid() const;

	CXMLElement*	GetXML(const wchar_t* pszElement = nullptr, bool bCreate = false);
	std::wstring			GetNick() const;
	std::wstring			GetContact(const wchar_t* pszType) const;
	uint32_t			GetPackedGPS() const;

	CG2Packet*		CreateAvatar() const;

protected:
	CXMLElement*	m_pXML;			// Real profile
	CXMLElement*	m_pXMLExport;	// Profile for export recreated from m_pXML by GetXML()
	static const wchar_t*	xmlns;

	// Create BitTorrent GUID from Gnutella GUID
	void			CreateBT();
};

extern CGProfile MyProfile;
