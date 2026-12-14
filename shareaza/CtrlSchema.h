#pragma once

#include "XML.h"
#include "Schema.h"

class CXMLElement;


class CSchemaCtrl : public CWnd
{
// Construction
public:
	CSchemaCtrl();

// Attributes
public:
	int				m_nCaptionWidth;
	int				m_nItemHeight;
	BOOL			m_bShowBorder;

protected:
	CSchemaPtr		m_pSchema;
	CArray< CWnd* >	m_pControls;
	CArray< CString >	m_pCaptions;
	int				m_nScroll;
	int				m_nScrollWheelLines;
	CString			m_strMultipleString;

	// Additional items for schema members
	typedef CMap< CSchemaMemberPtr, CSchemaMemberPtr, CList< CString >*, CList< CString >* > CItemMap;
	CItemMap		m_pItems;

// Operations
public:
	void		SetSchema(CSchemaPtr pSchema, BOOL bPromptOnly = FALSE);
	DWORD		UpdateData(CXMLElement* pBase, BOOL bSaveAndValidate, BOOL bRealSave = TRUE);
	void		AddItem(CSchemaMemberPtr pMember, const CString& strItem); 
	CString		GetSchemaURI() const;
	void		Disable();
	void		Enable();
	void		ScrollBy(int nDelta);
	virtual BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);

protected:
	void		Layout();

	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnDestroy();
	afx_msg void OnPaint();
	afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnNcPaint();
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnControlSetFocus();
	afx_msg void OnControlEdit();

	DECLARE_MESSAGE_MAP()
};

#define IDC_METADATA_CONTROL	99
