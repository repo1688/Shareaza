#include "StdAfx.h"
#include "Shareaza.h"
#include "LibraryBuilder.h"
#include "LibraryBuilderPlugins.h"
#include "Plugins.h"
#include "XML.h"
#include "XMLCOM.h"

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderPlugins construction

HRESULT CLibraryBuilderPlugins::SafeProcess(ILibraryBuilderPlugin* pPlugin, BSTR szPath, ISXMLElement* pElement)
{
	__try
	{
		return pPlugin->Process( szPath, pElement );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return RPC_E_SERVERFAULT;
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderPlugins extract

bool CLibraryBuilderPlugins::ExtractPluginMetadata(DWORD nIndex, const CString& strPath)
{
	LPCTSTR szType = PathFindExtension( strPath );

	for ( int i = 0; i < 2; ++i )
	{
		CComQIPtr< ILibraryBuilderPlugin > pPlugin( Plugins.GetPlugin( _T( "LibraryBuilder" ), szType ) );
		if ( ! pPlugin )
			break;

		auto_ptr< CXMLElement > pXML( new CXMLElement() );
		CComPtr< ISXMLElement > pISXMLElement;
		pISXMLElement.Attach(
			(ISXMLElement*)CXMLCOM::Wrap( pXML.get(), IID_ISXMLElement ) );
		HRESULT hr = SafeProcess( pPlugin, CComBSTR( strPath ), pISXMLElement );
		if ( SUCCEEDED( hr ) )
		{
			if ( CXMLElement* pOuter = pXML->GetFirstElement() )
			{
				CXMLElement* pInner		= pOuter->GetFirstElement();
				CString strSchemaURI	= pOuter->GetAttributeValue( CXMLAttribute::schemaName );

				if ( pInner && strSchemaURI.GetLength() )
				{
					pInner = pInner->Detach();
					return LibraryBuilder.SubmitMetadata( nIndex, strSchemaURI, pInner ) != 0;
				}
			}
		}
		else if ( hr == E_UNEXPECTED )
		{
			return LibraryBuilder.SubmitCorrupted( nIndex );
		}
		else if ( SERVERLOST( hr ) )
		{
			Plugins.ReloadPlugin( _T("LibraryBuilder"), szType );

			pPlugin.Release();

			// Try again
			continue;
		}

		break;
	}

	return false;
}
