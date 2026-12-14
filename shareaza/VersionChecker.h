#pragma once

#include "HttpRequest.h"

class CLibraryFile;


class CVersionChecker : public CThreadImpl
{
// Construction
public:
	CVersionChecker();
	virtual ~CVersionChecker();
	
// Attributes
public:
	CString		m_sMessage;
	CString		m_sUpgradePath;

protected:
	bool			m_bVerbose;
	CHttpRequest	m_pRequest;
	CStringIMap		m_pResponse;

// Operations
public:
	BOOL		Start();
	void		Stop();
	static void ClearVersionCheck();
	void		ForceCheck();
	void		SetNextCheck(int nDays);
    BOOL		CheckUpgradeHash(const CLibraryFile* pFile = NULL);

	// Test if available version is newer than current
	static BOOL	IsVersionNewer();

	inline bool	IsUpgradeAvailable() const throw()
	{
		return ! Settings.VersionCheck.UpgradePrompt.IsEmpty();
	}

	inline bool IsVerbose() const throw()
	{
		return m_bVerbose;
	}

protected:
	BOOL		NeedToCheck();
	void		OnRun();
	BOOL		ExecuteRequest();
	void		ProcessResponse();
};

extern CVersionChecker VersionChecker;

enum VERSION_CHECK	// WM_VERSIONCHECK message wParam argument
{
	VC_MESSAGE_AND_CONFIRM = 0, // Show message and then ask to download new version
	VC_CONFIRM = 1,				// Ask to download new version
	VC_UPGRADE = 2				// Ask then start upgrading of already downloaded installer
};
