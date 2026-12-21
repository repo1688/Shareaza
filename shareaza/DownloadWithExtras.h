#pragma once

#include "DownloadWithSearch.h"


// CDownloadReview stores a review of a download. It can be either a G2 review, copied from the
// search, or an ed2k review recieved during download.
class CDownloadReview
{
// Construction
public:
	CDownloadReview();
	CDownloadReview(in_addr *pIP, int32_t nUserPicture, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment);
	~CDownloadReview();

// Attributes
public:
	in_addr				m_pUserIP;			// To prevent duplicate reviews
	int32_t					m_nUserPicture;		// Picture to display. 2 = G2, 3 = ED2K
	std::wstring				m_sUserName;		// User who made comments
	int32_t					m_nFileRating;		// 0 = Unrated, 1 = Fake, 1-6 = Num Stars
	std::wstring				m_sFileComments;	// The review/comments

	CDownloadReview*	m_pNext;			// Next review in list (or NULL for the last)
	CDownloadReview*	m_pPrev;			// PRevious review in list (or NULL for the first)

// Operations
	void ToXML(tinyxml2::XMLElement* pNode);
	void FromXML(const tinyxml2::XMLElement* pNode);

	friend class		CDownloadWithExtras;
};

class CDownloadWithExtras : public CDownloadWithSearch
{
// Construction
protected:
	CDownloadWithExtras();
	virtual ~CDownloadWithExtras();
	
// Attributes
protected:
	CDownloadReview*	m_pReviewFirst;
	CDownloadReview*	m_pReviewLast;
	uint32_t				m_nReviewCount;

// Operations
public:
	void		ShowMonitor();
	BOOL		AddReview(IN_ADDR* pIP, int32_t nUserPicture, int32_t nRating, const wchar_t* pszUserName, const wchar_t* pszComment);
	BOOL		AddReview(CDownloadReview* pReview);
	void		DeleteReviews();
	void		DeleteReview(CDownloadReview* pReview);
	void		ToXML(tinyxml2::XMLElement* pNode);
	bool		FromXML(const tinyxml2::XMLElement* pNode);
	int32_t			GetReviewCount() const { return m_nReviewCount; }
	int32_t			GetReviewAverage() const;
protected:
public:
	CDownloadReview* GetFirstReview() const { return m_pReviewFirst; }
private:
	CDownloadReview* FindReview(IN_ADDR* pIP) const;
	CDownloadReview* FindReview(const wchar_t* pszUserName) const;
	CDownloadReview* FindReview(int32_t nRating, const wchar_t* pszName, const wchar_t* pszComment) const;

public:
	BOOL		IsMonitorVisible() const;

};
