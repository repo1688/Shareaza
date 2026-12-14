#if !defined(AFX_RICHFRAGMENT_H__B52AE063_BDD3_41D8_BE1D_D78C47A634A6__INCLUDED_)
#define AFX_RICHFRAGMENT_H__B52AE063_BDD3_41D8_BE1D_D78C47A634A6__INCLUDED_

#pragma once

class CRichElement;
class CRichViewCtrl;


class CRichFragment
{
// Construction
public:
	CRichFragment(CRichElement* pElement, int nOffset, int nLength, CPoint* pPoint, CSize* pSize);
	CRichFragment(CRichElement* pElement, CPoint* pPoint);
	virtual ~CRichFragment();

// Attributes
public:
	CRichElement*	m_pElement;
	CPoint			m_pt;
	CSize			m_sz;
	WORD			m_nOffset;
	WORD			m_nLength;

// Operations
public:
	void	Add(int nLength, CSize* pSize);
	void	Paint(CDC* pDC, CRichViewCtrl* pCtrl, int nFragment);

};

#endif // !defined(AFX_RICHFRAGMENT_H__B52AE063_BDD3_41D8_BE1D_D78C47A634A6__INCLUDED_)
