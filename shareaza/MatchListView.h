#pragma once

class CMatchList;
class CDownloads;


class CMatchListView : public CComObject
{
	DECLARE_DYNAMIC(CMatchListView)

public:
	static IGenericView* Attach(LPCTSTR pszName, CMatchList* pList);
	static IGenericView* Attach(LPCTSTR pszName, CDownloads* pDownloads);

protected:
	CString					m_sName;
	CList< CShareazaFile >	m_pSelection;

	CMatchListView();
	CMatchListView(LPCTSTR pszName, CMatchList* pList);
	CMatchListView(LPCTSTR pszName, CDownloads* pDownloads);
	virtual ~CMatchListView();

// Automation
	BEGIN_INTERFACE_PART(GenericView, IGenericView)
		DECLARE_DISPATCH()
		STDMETHOD(get_Name)(BSTR FAR* psName);
		STDMETHOD(get_Unknown)(IUnknown FAR* FAR* ppUnknown);
		STDMETHOD(get_Param)(LONG FAR* pnParam);
		STDMETHOD(get_Count)(LONG FAR* pnCount);
		STDMETHOD(get_Item)(VARIANT vIndex, VARIANT FAR* pvItem);
		STDMETHOD(get__NewEnum)(IUnknown FAR* FAR* ppEnum);
	END_INTERFACE_PART(GenericView)

	BEGIN_INTERFACE_PART(EnumVARIANT, IEnumVARIANT)
		STDMETHOD(Next)(THIS_ DWORD celt, VARIANT FAR* rgvar, DWORD FAR* pceltFetched);
		STDMETHOD(Skip)(THIS_ DWORD celt);
		STDMETHOD(Reset)(THIS);
		STDMETHOD(Clone)(THIS_ IEnumVARIANT FAR* FAR* ppenum);
		POSITION m_pos;
	END_INTERFACE_PART(EnumVARIANT)

	DECLARE_INTERFACE_MAP()
};
