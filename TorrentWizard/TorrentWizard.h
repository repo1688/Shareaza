#pragma once

#include "Resource.h"
#include "WizardSheet.h"


class CTorrentWizardApp : public CWinApp
{
public:
	CTorrentWizardApp();

	CString		m_sPath;
	CString		m_sVersion;
	uint16_t		m_nVersion[4];
	CFont		m_fntNormal;
	CFont		m_fntBold;
	CFont		m_fntLine;
	CFont		m_fntHeader;
	CFont		m_fntTiny;

	CString		m_sCommandLineSourceFile;
	CString		m_sCommandLineDestination;
	CString		m_sCommandLineTracker;
	CString		m_sCommandLineComment;
	
protected:
	CWizardSheet*	m_pSheet;

	void		InitEnvironment();
	void		InitResources();
	
	virtual BOOL InitInstance();

	afx_msg void OnHelp();

	DECLARE_MESSAGE_MAP()
};

extern CTorrentWizardApp theApp;

CString SmartSize(QWORD nVolume);
