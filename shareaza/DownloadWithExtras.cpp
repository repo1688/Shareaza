#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DownloadWithExtras.h"
#include <tinyxml2.h>
#include "ValueConv.h"

//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras construction

CDownloadWithExtras::CDownloadWithExtras() :
	m_pReviewFirst			( nullptr )
,	m_pReviewLast			( nullptr )
,	m_nReviewCount			( 0 )
{
}

CDownloadWithExtras::~CDownloadWithExtras()
{
	DeleteReviews();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras review file management

bool CDownloadWithExtras::AddReview(in_addr* pIP, int32_t nClientID, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment)
{
	// If we have too may reviews, then exit
	if ( m_nReviewCount > Settings.Downloads.MaxReviews )
	{
		return false;
	}

	// If we already have a review from this IP, then exit
	if ( FindReview( pIP ) )
	{
		return false;
	}

	// If we already have a review from this user name with the same data, then exit
	if ( FindReview( nRating, pszUserName, pszComment ) )
	{
		return false;
	}

	// Add the review
	CDownloadReview* pReview = new CDownloadReview(pIP, nClientID, nRating, pszUserName, pszComment);
	m_nReviewCount++;

	pReview->m_pPrev = m_pReviewLast;
	pReview->m_pNext = nullptr;

	if ( m_pReviewLast != nullptr )
	{
		m_pReviewLast->m_pNext = pReview;
		m_pReviewLast = pReview;
	}
	else
	{
		m_pReviewFirst = m_pReviewLast = pReview;
	}

	return true;
}

bool CDownloadWithExtras::AddReview(CDownloadReview* pReview)
{
	// If we have too may reviews, then exit
	if ( m_nReviewCount > Settings.Downloads.MaxReviews )
	{
		delete pReview;
		return false;
	}

	// Add the review
	m_nReviewCount++;

	pReview->m_pPrev = m_pReviewLast;
	pReview->m_pNext = nullptr;

	if ( m_pReviewLast != nullptr )
	{
		m_pReviewLast->m_pNext = pReview;
		m_pReviewLast = pReview;
	}
	else
	{
		m_pReviewFirst = m_pReviewLast = pReview;
	}

	return true;
}

// Delete all reviews
void CDownloadWithExtras::DeleteReviews()
{
	CDownloadReview *pNext = nullptr, *pReview = m_pReviewFirst;

	while ( pReview )
	{
		pNext = pReview->m_pNext;
		delete pReview;
		pReview = pNext;
	}

	m_pReviewFirst	= nullptr;
	m_pReviewLast	= nullptr;
	m_nReviewCount	= 0;
}

// Find a review given an IP
CDownloadReview* CDownloadWithExtras::FindReview(in_addr* pIP) const
{
	CDownloadReview *pReview = m_pReviewFirst;
	if ( pIP == nullptr ) return nullptr;

	while ( pReview )
	{
		if ( pReview->m_pUserIP.s_addr == pIP->s_addr )
			return pReview;
		pReview = pReview->m_pNext;
	}

	return nullptr;
}

// Find a review given a user name
CDownloadReview* CDownloadWithExtras::FindReview(const wchar_t* pszUserName) const
{
	CDownloadReview *pReview = m_pReviewFirst;
	if ( ! *pszUserName ) return nullptr;

	while ( pReview )
	{
		if ( wcscmp( pReview->m_sUserName.c_str(), pszUserName ) == 0 )
			return pReview;
		pReview = pReview->m_pNext;
	}

	return nullptr;
}

// Find a review given a rating/name/comment
CDownloadReview* CDownloadWithExtras::FindReview(int32_t nRating, const wchar_t* pszName, const wchar_t* pszComment) const
{
	CDownloadReview *pReview = m_pReviewFirst;
	std::wstring strName, strComment;
	strName = pszName;
	strComment = pszComment;

	while ( pReview )
	{
		if ( ( pReview->m_nFileRating == nRating ) &&
			 ( wcscmp( pReview->m_sUserName.c_str(), pszName ) == 0 ) &&
			 ( wcscmp( pReview->m_sFileComments.c_str(), pszComment ) == 0 ) )
			return pReview;
		pReview = pReview->m_pNext;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CDownloadReview construction

CDownloadReview::CDownloadReview()
{
	m_pNext			= nullptr;
	m_pPrev			= nullptr;

	m_nUserPicture	= 0;
	m_nFileRating	= 0;
}

CDownloadReview::CDownloadReview(in_addr *pIP, int32_t nUserPicture, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment)
{
	m_pNext			= nullptr;
	m_pPrev			= nullptr;

	m_nUserPicture	= nUserPicture;
	m_sUserName		= pszUserName;
	m_nFileRating	= nRating;

	m_sFileComments = pszComment;

	if ( pIP != nullptr )
	{
		m_pUserIP = *pIP;
		if ( m_sUserName.empty() ) m_sUserName = WideFromAscii( inet_ntoa( *pIP ) );
	}
	else
	{
		m_pUserIP.s_addr = 0;
	}
}

CDownloadReview::~CDownloadReview()
{
	// If a preview pic or any other dynamically added item is ever added to the review, remember
	// to delete it here.

}

//////////////////////////////////////////////////////////////////////
// CDownloadReview XML persistence

void CDownloadReview::ToXML(tinyxml2::XMLElement* pNode)
{
	(pNode)->SetAttribute( "ip", (uint32_t)m_pUserIP.s_addr );
	(pNode)->SetAttribute( "userPicture", m_nUserPicture );
	{ std::string strVal = Conv::Utf8( m_sUserName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "userName", strVal.c_str() ); };
	(pNode)->SetAttribute( "rating", m_nFileRating );
	{ std::string strVal = Conv::Utf8( m_sFileComments ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comment", strVal.c_str() ); };
}

void CDownloadReview::FromXML(const tinyxml2::XMLElement* pNode)
{
	m_pUserIP.s_addr = (uint32_t)(uint32_t)(pNode)->UnsignedAttribute( "ip" );
	m_nUserPicture = (int32_t)(pNode)->IntAttribute( "userPicture" );
	m_sUserName = Conv::Wide( (pNode)->Attribute( "userName" ) );
	m_nFileRating = (int32_t)(pNode)->IntAttribute( "rating" );
	m_sFileComments = Conv::Wide( (pNode)->Attribute( "comment" ) );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras XML persistence

void CDownloadWithExtras::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithTiger::ToXML( pNode );

	if ( m_pReviewFirst == nullptr )
		return;

	tinyxml2::XMLElement* pReviews = (pNode)->InsertNewChildElement( "reviews" );

	for ( CDownloadReview* pReview = m_pReviewFirst ; pReview != nullptr ; pReview = pReview->m_pNext )
		pReview->ToXML( (pReviews)->InsertNewChildElement( "review" ) );
}

bool CDownloadWithExtras::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithTiger::FromXML( pNode ) )
		return false;

	if ( const tinyxml2::XMLElement* pReviews = (pNode)->FirstChildElement( "reviews" ) )
	{
		for ( const tinyxml2::XMLElement* pReviewElem = pReviews->FirstChildElement( "review" ) ;
			pReviewElem != nullptr ; pReviewElem = pReviewElem->NextSiblingElement( "review" ) )
		{
			CDownloadReview* pReview = new CDownloadReview;
			if ( pReview == nullptr )
				RazaThrowMemoryException();

			pReview->FromXML( pReviewElem );
			AddReview( pReview );
		}
	}

	return true;
}
