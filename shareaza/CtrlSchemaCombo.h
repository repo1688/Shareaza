#pragma once

#include "Schema.h"


class CSchemaCombo : public CComboBox
{
// Construction
public:
	CSchemaCombo();

// Attributes
public:
	CString		m_sNoSchemaText;
	CSchema::Type m_nType;
	CSchema::Availability m_nAvailability;
protected:
	HWND		m_hListBox;
	WNDPROC		m_pWndProc;
	CString		m_sPreDrop;

// Operations
public:
	void		SetEmptyString(UINT nID);
	void		Load(LPCTSTR pszSelectURI = NULL, CSchema::Type nType = CSchema::stFile, CSchema::Availability nAvailability = CSchema::saDefault, BOOL bReset = TRUE);
	void		Select(LPCTSTR pszURI);
	void		Select(CSchemaPtr pSchema);
	CSchemaPtr	GetSelected() const;
	CString		GetSelectedURI() const;
protected:
	static LRESULT PASCAL ListWndProc(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam);
	int			FindSchema(CSchemaPtr pSchema);
	BOOL		OnClickItem(int nItem, BOOL bDown);

// Overrides
public:
	virtual BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	virtual void MeasureItem(LPMEASUREITEMSTRUCT lpMeasureItemStruct);
	virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);
	virtual BOOL PreTranslateMessage(MSG* pMsg);

// Implementation
protected:
	DECLARE_MESSAGE_MAP()
	afx_msg LRESULT OnCtlColorListBox(WPARAM wParam, LPARAM lParam);
	afx_msg void OnDropDown();
};
