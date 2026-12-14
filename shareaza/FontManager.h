#pragma once

class CFontManager : public COccManager
{
public:
	CFontManager(void);

	CString	m_sFontName;
	WORD	m_nDefaultSize;

	virtual const DLGTEMPLATE* PreCreateDialog(_AFX_OCC_DIALOG_INFO* pOccDialogInfo, 
											   const DLGTEMPLATE* pOrigTemplate);
};
