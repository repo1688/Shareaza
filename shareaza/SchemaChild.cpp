#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "SchemaChild.h"
#include "XML.h"


//////////////////////////////////////////////////////////////////////
// CSchemaChild construction

CSchemaChild::CSchemaChild(CSchemaPtr pSchema)
	: m_pSchema	( pSchema )
	, m_nType	( CSchema::stFile )
{
}

CSchemaChild::~CSchemaChild()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CSchemaChild load

BOOL CSchemaChild::Load(const CXMLElement* pXML)
{
	m_sURI = pXML->GetAttributeValue( L"location" );
	if ( m_sURI.empty() ) return FALSE;

	std::wstring strType = pXML->GetAttributeValue( L"type" );

	if ( strType == L"folder" )
		m_nType = CSchema::stFolder;
	else if ( strType == L"file" )
		m_nType = CSchema::stFile;
	else
		return FALSE;

	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		CXMLElement* pElement = pXML->GetNextElement( pos );

		if (	pElement->IsNamed( L"identity" ) ||
				pElement->IsNamed( L"shared" ) )
		{
			CSchemaChildMap* pMap = new CSchemaChildMap();

			if ( pMap->Load( pElement ) )
			{
				m_pMap.push_back( pMap );
			}
			else
			{
				delete pMap;
				return FALSE;
			}
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSchemaChild clear

void CSchemaChild::Clear()
{
	for ( POSITION pos = m_pMap.GetHeadPosition() ; pos ; )
	{
		delete m_pMap.GetNext( pos );
	}
	m_pMap.clear();
}

//////////////////////////////////////////////////////////////////////
// CSchemaChild member copy

BOOL CSchemaChild::MemberCopy(CXMLElement* pLocal, CXMLElement* pRemote, BOOL bToRemote, BOOL bAggressive) const
{
	if ( ! pLocal || ! pRemote ) return FALSE;

	BOOL bChanged = FALSE;

	for ( POSITION pos = m_pMap.GetHeadPosition() ; pos ; )
	{
		CSchemaChildMapPtr pMap = m_pMap.GetNext( pos );
		const CXMLAttribute* pAttribute1	= NULL;
		const CXMLAttribute* pAttribute2	= NULL;

		if ( bToRemote )
		{
			pAttribute1 = pLocal->GetAttribute( pMap->m_sLocal.c_str() );
			pAttribute2 = pRemote->GetAttribute( pMap->m_sRemote.c_str() );
		}
		else
		{
			pAttribute1 = pRemote->GetAttribute( pMap->m_sRemote.c_str() );
			pAttribute2 = pLocal->GetAttribute( pMap->m_sLocal.c_str() );
		}

		if ( pAttribute1 && ( ! pAttribute2 || bAggressive ) )
		{
			std::wstring strValue( pAttribute1->GetValue() );

			if ( pMap->m_bIdentity ) CXMLNode::UniformString( strValue );

			if ( bToRemote )
				pRemote->AddAttribute( pMap->m_sRemote.c_str(), strValue.c_str() );
			else
				pLocal->AddAttribute( pMap->m_sLocal.c_str(), strValue.c_str() );

			bChanged = TRUE;
		}
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CSchemaChildMap construction

CSchemaChildMap::CSchemaChildMap()
	: m_bIdentity ( FALSE )
{
}

//////////////////////////////////////////////////////////////////////
// CSchemaChildMap operation

BOOL CSchemaChildMap::Load(const CXMLElement* pXML)
{
	if ( pXML->IsNamed( L"identity" ) )
		m_bIdentity = TRUE;
	else if ( pXML->IsNamed( L"shared" ) )
		m_bIdentity = FALSE;
	else
		return FALSE;

	m_sLocal	= pXML->GetAttributeValue( L"local" );
	m_sRemote	= pXML->GetAttributeValue( L"remote" );

	if ( m_sLocal.empty() || m_sRemote.empty() ) return FALSE;

	return TRUE;
}
