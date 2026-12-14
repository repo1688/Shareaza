#if !defined(AFX_LIVELISTSIZER_H__22F38637_F279_48B6_A0A4_1B3CD5E27F76__INCLUDED_)
#define AFX_LIVELISTSIZER_H__22F38637_F279_48B6_A0A4_1B3CD5E27F76__INCLUDED_

#pragma once


class CLiveListSizer
{
// Construction
public:
	CLiveListSizer(CListCtrl* pCtrl = NULL);
	virtual ~CLiveListSizer();

// Attributes
protected:
	CListCtrl*	m_pCtrl;
	int			m_nWidth;
	int			m_nColumns;
	int*		m_pWidth;
	float*		m_pTake;

// Operations
public:
	void	Attach(CListCtrl* pCtrl, BOOL bScale = FALSE);
	void	Detach();
	BOOL	Resize(int nWidth = 0, BOOL bScale = FALSE);

};

#endif // !defined(AFX_LIVELISTSIZER_H__22F38637_F279_48B6_A0A4_1B3CD5E27F76__INCLUDED_)
