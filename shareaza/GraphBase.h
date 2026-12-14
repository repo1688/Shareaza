#if !defined(AFX_GRAPHBASE_H__63FD4BDF_BEBE_4526_94FC_746EE0641321__INCLUDED_)
#define AFX_GRAPHBASE_H__63FD4BDF_BEBE_4526_94FC_746EE0641321__INCLUDED_

#pragma once


class CGraphBase
{
// Construction
public:
	CGraphBase();
	virtual ~CGraphBase();

// Attributes
protected:
	CDC			m_pDC;
	CBitmap		m_pImage;
	HBITMAP		m_hOldImage;
	CSize		m_szImage;

// Operations
public:
	virtual void	CreateDefaults();
	virtual void	Serialize(CArchive& ar);
	virtual BOOL	Update();
	virtual void	Clear();
	virtual void	Paint(CDC* pDC, CRect* pRect);
	virtual void	BufferedPaint(CDC* pDC, CRect* pRect);

};

#endif // !defined(AFX_GRAPHBASE_H__63FD4BDF_BEBE_4526_94FC_746EE0641321__INCLUDED_)
