#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "SchemaCache.h"
#include "Schema.h"
#include "XML.h"
#include "ZLibWarp.h"

CSchemaCache SchemaCache;

//////////////////////////////////////////////////////////////////////
// CSchemaCache construction

CSchemaCache::CSchemaCache()
{
	// experimental values
	m_pURIs.reserve( 61 );
	m_pNames.reserve( 61 );
	m_pTypeFilters.reserve( 1021 );
}

CSchemaCache::~CSchemaCache()
{
	// 进程退出时让 OS 回收 CSchema 对象，避免静态析构顺序问题
}

//////////////////////////////////////////////////////////////////////
// CSchemaCache load

int32_t CSchemaCache::Load()
{
#ifdef _DEBUG
	int64_t nStartTotal = ( int64_t )( uv_hrtime() / 1000ull );
#endif

	Clear();

	const auto oNames = RazaListDirectory( std::format( L"{}\\Schemas", Settings.General.Path.c_str() ) );
	if ( oNames.empty() )
		return 0;

	int32_t nCount = 0;
	for ( const std::wstring& sName : oNames )
	{
		if ( RazaStrICmp( RazaPathFindExtension( sName.c_str() ), L".xsd" ) != 0 )
			continue;
#ifdef _DEBUG
		int64_t nStart = ( int64_t )( uv_hrtime() / 1000ull );
#endif
		const std::wstring strPath = std::format( L"{}\\Schemas\\{}", Settings.General.Path.c_str(), sName );

		CSchema* pSchema = new CSchema();
		if ( pSchema && pSchema->Load( strPath.c_str() ) )
		{
			m_pURIs[  pSchema->GetURI() ] =  pSchema ;
			m_pNames[  pSchema->m_sSingular ] =  pSchema ;

			for ( const auto& entry : pSchema->GetTypeFilters() )
			{
				if ( entry.second )
				{
					m_pTypeFilters[ entry.first ] = pSchema;
				}
			}

			++nCount;
		}
		else
		{
			delete pSchema;
			pSchema = nullptr;
		}

#ifdef _DEBUG
		int64_t nEnd = ( int64_t )( uv_hrtime() / 1000ull );
		#ifndef NDEBUG
		fprintf( stderr, "Schema \"%s\" load time : %lld ms : %s\n", AnsiEncode(strPath.c_str()).c_str(),
			(long long)( ( nEnd - nStart ) / 1000 ), pSchema ? "SUCCESS" : "FAILED" );
		#endif
#endif
	}

#ifdef _DEBUG
	int64_t nEndTotal = ( int64_t )( uv_hrtime() / 1000ull );
	#ifndef NDEBUG
	fprintf( stderr, "Schemas load time : %lld ms. Found %d types.\n",
		( nEndTotal - nStartTotal ) / 1000, m_pTypeFilters.size() );
	#endif
#endif

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CSchemaCache clear

void CSchemaCache::Clear()
{
	for ( const auto& entry : m_pURIs )
	{
		delete entry.second;
	}

	m_pURIs.clear();
	m_pNames.clear();
	m_pTypeFilters.clear();
}

bool CSchemaCache::Normalize(CSchemaPtr& pSchema, CXMLElement*& pXML) const
{
	pSchema = nullptr;

	if ( pXML )
	{
		pSchema = SchemaCache.Get( pXML->GetAttributeValue( CXMLAttribute::schemaName ).c_str() );
		if ( ! pSchema )
		{
			// Schemas do not match by URN, get first element to compare
			// with names map of schemas (which are singulars)
			if ( CXMLElement* pElement = pXML->GetFirstElement() )
			{
				pSchema = Guess( pElement->GetName().c_str() );
				if ( pSchema )
				{
					// Strip envelope
					pElement->Detach();
					pXML->Delete();
					pXML = pElement;
				}
			}
			if ( ! pSchema ) // has no plural envelope
			{
				pSchema = Guess( pXML->GetName().c_str() );
			}
		}
	}

	return ( pSchema != nullptr );
}

