#pragma once

#include "SharedFile.h"
#include "DownloadTask.h"

namespace tinyxml2 { class XMLElement; }


class CDownloadBase : public CShareazaFile
{

protected:
	CDownloadBase();
	virtual ~CDownloadBase();

public:
	bool			m_bSHA1Trusted;		// True if SHA1 hash is trusted
	bool			m_bTigerTrusted;	// True if TTH hash is trusted
	bool			m_bED2KTrusted;		// True if ED2K hash is trusted
	bool			m_bBTHTrusted;		// True if BTH hash is trusted
	bool			m_bMD5Trusted;		// True if MD5 hash is trusted

	void			SetModified();
	bool			IsModified() const;

	// Semantic XML persistence (used by .sd files)
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

	virtual bool	SubmitData(uint64_t nOffset, uint8_t* pData, uint64_t nLength) = 0;

	// Set download new (and safe) name
	virtual bool	Rename(const std::wstring& strName) = 0;

	// Set download new size
	virtual bool	Resize(uint64_t nNewSize) = 0;

	// Return currently running task
	virtual dtask	GetTaskType() const = 0;

	// Statistics
	virtual float	GetProgress() const = 0;

	// Check if a task is already running
	virtual bool	IsTasking() const = 0;

	// Check if a task is already running and its a moving task
	virtual bool	IsMoving() const = 0;

	virtual bool	IsCompleted() const = 0;

	virtual bool	IsPaused(bool bRealState = false) const = 0;

	// Is the download currently trying to download?
	virtual bool	IsTrying() const = 0;

	// File was moved to the Library
	virtual void	OnMoved() = 0;

	// File was hashed and verified in the Library
	virtual bool	OnVerify(const CLibraryFile* pFile, TRISTATE bVerified) = 0;

protected:
	int32_t				m_nCookie;
	int32_t				m_nSaveCookie;

};
