#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Application.h"
#include "Library.h"

#include "XML.h"
#include "XMLCOM.h"

IMPLEMENT_DYNAMIC(CApplication, CComObject)

// {E9B2EF9B-4A0C-451e-801F-257861B87FAD}
IMPLEMENT_OLECREATE_FLAGS(CApplication, CLIENT_NAME _T(".Application"),
	afxRegFreeThreading|afxRegApartmentThreading,
	0xe9b2ef9b, 0x4a0c, 0x451e, 0x80, 0x1f, 0x25, 0x78, 0x61, 0xb8, 0x7f, 0xad)

BEGIN_INTERFACE_MAP(CApplication, CComObject)
	INTERFACE_PART(CApplication, IID_IApplication, Application)
	INTERFACE_PART(CApplication, IID_ISettings, Settings)
END_INTERFACE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CApplication construction

CApplication::CApplication()
{
	EnableDispatch( IID_IApplication );
	EnableDispatch( IID_ISettings );
}

CApplication::~CApplication()
{
}

/////////////////////////////////////////////////////////////////////////////
// CApplication operations

HRESULT CApplication::GetApp(IApplication** ppIApplication) throw()
{
	if ( ! ppIApplication )
		return E_POINTER;
	CApplication* pApp = new CApplication;
	if ( ! pApp )
		return E_OUTOFMEMORY;
	*ppIApplication = static_cast< IApplication* >( pApp->GetInterface( IID_IApplication ) );
	return *ppIApplication ? S_OK : E_NOINTERFACE;
}

HRESULT CApplication::GetSettings(ISettings** ppISettings) throw()
{
	if ( ! ppISettings )
		return E_POINTER;
	CApplication* pApp = new CApplication;
	if ( ! pApp )
		return E_OUTOFMEMORY;
	*ppISettings = static_cast< ISettings* >( pApp->GetInterface( IID_ISettings ) );
	return *ppISettings ? S_OK : E_NOINTERFACE;
}

/////////////////////////////////////////////////////////////////////////////
// CApplication IApplication

IMPLEMENT_DISPATCH(CApplication, Application)

STDMETHODIMP CApplication::XApplication::get_Application(IApplication FAR* FAR* ppApplication)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( ppApplication == NULL ) return E_INVALIDARG;
	*ppApplication = (IApplication*)pThis->GetInterface( IID_IApplication, TRUE );
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::get_Version(BSTR FAR* psVersion)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( psVersion == NULL ) return E_INVALIDARG;
	*psVersion = CComBSTR( theApp.m_sVersion ).Detach();
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::CheckVersion(BSTR sVersion)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( sVersion == NULL ) return E_INVALIDARG;

	int nDesired[4];

	if ( swscanf_s( sVersion, L"%i.%i.%i.%i", &nDesired[3], &nDesired[2],
		&nDesired[1], &nDesired[0] ) != 4 ) return E_INVALIDARG;

	// NOTE: Assumes each version component is 8 bit
	BOOL bOk = ( theApp.m_nVersion[0] << 24 ) + ( theApp.m_nVersion[1] << 16 ) + ( theApp.m_nVersion[2] << 8 ) + theApp.m_nVersion[3]
			>= ( nDesired[3] << 24 ) + ( nDesired[2] << 16 ) + ( nDesired[1] << 8 ) + nDesired[0];

	return bOk ? S_OK : S_FALSE;
}

STDMETHODIMP CApplication::XApplication::CreateXML(ISXMLElement FAR* FAR* ppXML)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( ppXML == NULL ) return E_INVALIDARG;
	CXMLElement* pXML = new CXMLElement();
	*ppXML = (ISXMLElement*)CXMLCOM::Wrap( pXML, IID_ISXMLElement );
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::get_Library(ILibrary FAR* FAR* ppLibrary)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( ppLibrary == NULL ) return E_INVALIDARG;
	*ppLibrary = (ILibrary*)Library.GetInterface( IID_ILibrary, TRUE );
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::get_Settings(ISettings FAR* FAR* ppSettings)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( ppSettings == NULL ) return E_INVALIDARG;
	*ppSettings = (ISettings*)pThis->GetInterface( IID_ISettings, TRUE );
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::get_SmartAgent(BSTR FAR* psSmartAgent)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( psSmartAgent == NULL ) return E_INVALIDARG;
	*psSmartAgent = CComBSTR( Settings.SmartAgent() ).Detach();
	return S_OK;
}

STDMETHODIMP CApplication::XApplication::Message(WORD nType, BSTR bsMessage)
{
	METHOD_PROLOGUE( CApplication, Application )
	if ( bsMessage == NULL ) return E_INVALIDARG;
	theApp.PrintMessage( nType, bsMessage );
	return S_OK;
}

/////////////////////////////////////////////////////////////////////////////
// CApplication ISettings

IMPLEMENT_DISPATCH(CApplication, Settings)

STDMETHODIMP CApplication::XSettings::GetValue(VARIANT* value)
{
	METHOD_PROLOGUE( CApplication, Settings )

	if ( value == NULL || value->vt != VT_BSTR ) 
		return E_INVALIDARG;

	CString strPath( value->bstrVal );

	if ( strPath.IsEmpty() )
		return E_INVALIDARG;

	SysFreeString( value->bstrVal );
	value->vt = VT_EMPTY;

	if ( Settings.GetValue( strPath, value ) ) 
		return S_OK;

	return E_FAIL;
}
