#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Transfers.h"
#include "DownloadWithExtras.h"
#include <tinyxml2.h>
#include "ValueConv.h"


//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras construction

CDownloadWithExtras::CDownloadWithExtras() :
	m_pReviewFirst			( NULL )
,	m_pReviewLast			( NULL )
,	m_nReviewCount			( 0 )
{
}

CDownloadWithExtras::~CDownloadWithExtras()
{
	DeleteReviews();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras review file management

BOOL CDownloadWithExtras::AddReview(IN_ADDR* pIP, int32_t nClientID, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment)
{
	// If we have too may reviews, then exit
	if ( m_nReviewCount > Settings.Downloads.MaxReviews )
	{
		wprintf( L"Maximum number of reviews reached\n" );
		return FALSE;
	}

	// If we already have a review from this IP, then exit
	if ( FindReview( pIP ) )
	{
		wprintf( L"Ignoring multiple reviews from %s\n", inet_ntoa( *pIP ) );
		return FALSE;
	}

	// If we already have a review from this user name with the same data, then exit
	if ( FindReview( nRating, pszUserName, pszComment ) )
	{
		wprintf( L"Ignoring duplicate review from %s\n", inet_ntoa( *pIP ) );
		return FALSE;
	}

	// Add the review
	CDownloadReview* pReview = new CDownloadReview(pIP, nClientID, nRating, pszUserName, pszComment);
	m_nReviewCount++;

	pReview->m_pPrev = m_pReviewLast;
	pReview->m_pNext = NULL;

	if ( m_pReviewLast != NULL )
	{
		m_pReviewLast->m_pNext = pReview;
		m_pReviewLast = pReview;
	}
	else
	{
		m_pReviewFirst = m_pReviewLast = pReview;
	}

	return TRUE;
}


BOOL CDownloadWithExtras::AddReview(CDownloadReview* pReview)
{
	// If we have too may reviews, then exit
	if ( m_nReviewCount > Settings.Downloads.MaxReviews )
	{
		wprintf( L"Maximum number of reviews reached\n" );
		delete pReview;
		return FALSE;
	}

	// Add the review
	m_nReviewCount++;

	pReview->m_pPrev = m_pReviewLast;
	pReview->m_pNext = NULL;

	if ( m_pReviewLast != NULL )
	{
		m_pReviewLast->m_pNext = pReview;
		m_pReviewLast = pReview;
	}
	else
	{
		m_pReviewFirst = m_pReviewLast = pReview;
	}

	return TRUE;
}

// Delete a reviews
void CDownloadWithExtras::DeleteReview(CDownloadReview *pReview)
{
	if ( pReview == NULL ) return;

	if ( m_nReviewCount ) m_nReviewCount--;

	if ( pReview->m_pNext == NULL )
	{
		if ( pReview->m_pPrev == NULL )
		{
			// Delete the last review on the list
			m_pReviewFirst = m_pReviewLast = NULL;
			delete pReview;
			return;
		}
		else
		{
			// Delete the only review
			pReview->m_pPrev->m_pNext = NULL;
			m_pReviewLast = pReview->m_pPrev;
			delete pReview;
			return;
		}
	}
	else if ( pReview->m_pPrev == NULL )
	{
		// Delete the first review on the list
		pReview->m_pNext->m_pPrev = NULL;
		m_pReviewFirst = pReview->m_pNext;
		delete pReview;
		return;

	}
	else
	{
		// Delete a review in the middle of the list
		pReview->m_pPrev->m_pNext = pReview->m_pNext;
		pReview->m_pNext->m_pPrev = pReview->m_pPrev;
		delete pReview;
		return;
	}
}

// Delete all reviews
void CDownloadWithExtras::DeleteReviews()
{
	CDownloadReview *pNext = NULL, *pReview = m_pReviewFirst;

	while ( pReview )
	{
		pNext = pReview->m_pNext;
		delete pReview;
		pReview = pNext;
	}

	m_pReviewFirst	= NULL;
	m_pReviewLast	= NULL;
	m_nReviewCount	= 0;
}

// Find a review given an IP
CDownloadReview* CDownloadWithExtras::FindReview(IN_ADDR* pIP) const
{
	CDownloadReview *pReview = m_pReviewFirst;
	if ( pIP == NULL ) return NULL;

	while ( pReview )
	{
		if ( pReview->m_pUserIP.S_un.S_addr == pIP->S_un.S_addr )
			return pReview;
		pReview = pReview->m_pNext;
	}

	return NULL;
}

// Find a review given a user name
CDownloadReview* CDownloadWithExtras::FindReview(const wchar_t* pszUserName) const
{
	CDownloadReview *pReview = m_pReviewFirst;
	if ( ! *pszUserName ) return NULL;

	while ( pReview )
	{
		if ( wcscmp( pReview->m_sUserName.c_str(), pszUserName ) == 0 )
			return pReview;
		pReview = pReview->m_pNext;
	}

	return NULL;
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

	return NULL;
}

// Get the average rating of all reviews
int32_t CDownloadWithExtras::GetReviewAverage() const
{
	int32_t nAverageRating = 0, nCount = 0;

	CDownloadReview *pNext = NULL, *pReview = m_pReviewFirst;

	while ( pReview )
	{
		pNext = pReview->m_pNext;
		if ( pReview->m_nFileRating > 0 )
		{
			nAverageRating += pReview->m_nFileRating;
			nCount ++;
		}
		pReview = pNext;
	}

	if ( nCount ) nAverageRating /= nCount;

	return nAverageRating;
}


//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras monitor window

void CDownloadWithExtras::ShowMonitor()
{
	ASSUME_LOCK( Transfers.m_pSection );
}

BOOL CDownloadWithExtras::IsMonitorVisible() const
{
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithExtras serialize


//////////////////////////////////////////////////////////////////////
// CDownloadReview construction

CDownloadReview::CDownloadReview()
{
	m_pNext			= NULL;
	m_pPrev			= NULL;

	m_nUserPicture	= 0;
	m_nFileRating	= 0;
}

CDownloadReview::CDownloadReview(in_addr *pIP, int32_t nUserPicture, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment)
{
	m_pNext			= NULL;
	m_pPrev			= NULL;

	m_nUserPicture	= nUserPicture;
	m_sUserName		= pszUserName;
	m_nFileRating	= nRating;

	m_sFileComments = pszComment;

	if ( pIP != NULL )
	{
		m_pUserIP = *pIP;
		if ( m_sUserName.empty() ) m_sUserName = WideFromAscii( inet_ntoa( *pIP ) );
	}
	else
	{
		m_pUserIP.S_un.S_addr = 0;
	}
}

CDownloadReview::~CDownloadReview()
{
	// If a preview pic or any other dynamically added item is ever added to the review, remember
	// to delete it here.

}

//////////////////////////////////////////////////////////////////////
// CDownloadReview serialize


//////////////////////////////////////////////////////////////////////
// CDownloadReview XML persistence

void CDownloadReview::ToXML(tinyxml2::XMLElement* pNode)
{
	(pNode)->SetAttribute( "ip", (uint32_t)m_pUserIP.S_un.S_addr );
	(pNode)->SetAttribute( "userPicture", m_nUserPicture );
	{ std::string strVal = Conv::Utf8( m_sUserName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "userName", strVal.c_str() ); };
	(pNode)->SetAttribute( "rating", m_nFileRating );
	{ std::string strVal = Conv::Utf8( m_sFileComments ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comment", strVal.c_str() ); };
}

void CDownloadReview::FromXML(const tinyxml2::XMLElement* pNode)
{
	m_pUserIP.S_un.S_addr = (ULONG)(uint32_t)(pNode)->UnsignedAttribute( "ip" );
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

	if ( m_pReviewFirst == NULL )
		return;

	tinyxml2::XMLElement* pReviews = (pNode)->InsertNewChildElement( "reviews" );

	for ( CDownloadReview* pReview = m_pReviewFirst ; pReview != NULL ; pReview = pReview->m_pNext )
		pReview->ToXML( (pReviews)->InsertNewChildElement( "review" ) );
}

bool CDownloadWithExtras::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithTiger::FromXML( pNode ) )
		return false;

	if ( const tinyxml2::XMLElement* pReviews = (pNode)->FirstChildElement( "reviews" ) )
	{
		for ( const tinyxml2::XMLElement* pReviewElem = pReviews->FirstChildElement( "review" ) ;
			pReviewElem != NULL ; pReviewElem = pReviewElem->NextSiblingElement( "review" ) )
		{
			CDownloadReview* pReview = new CDownloadReview;
			if ( pReview == NULL )
				RazaThrowMemoryException();

			pReview->FromXML( pReviewElem );
			AddReview( pReview );
		}
	}

	return true;
}
