#pragma once

class CFontCombo : public CComboBox
{
	DECLARE_DYNAMIC(CFontCombo)

public:
	CFontCombo();

	CString m_sSelectedFont;
	
	void Initialize();
	virtual BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	void SelectFont(const CString& strFontName);
	CString GetSelectedFont() const;
	void SetFontHeight(int nNewHeight, BOOL bReinitialize = TRUE);
	int GetFontHeight() const;

protected:
	CImageList		m_pImages;	
	CMapStringToPtr	m_pFonts;
	int				m_nFontHeight;

	BOOL AddFont(const CString& strFontName);
	void DeleteAllFonts();
	static BOOL CALLBACK EnumFontProc(LPENUMLOGFONTEX lplf, NEWTEXTMETRICEX* lpntm, DWORD dwFontType, LPVOID lpData);

	virtual void PreSubclassWindow();
	virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);

	afx_msg void OnDropdown();
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg LRESULT OnOcmDrawItem(WPARAM /*wParam*/, LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};

void PASCAL DDX_FontCombo(CDataExchange* pDX, int nIDC, CString& strFontName);
