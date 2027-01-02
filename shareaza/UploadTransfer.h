#pragma once

#include "Transfer.h"
#include "ShareazaFile.h"
#include "FragmentedFile.h"

class CUploadQueue;
class CUploadFile;
class CLibraryFile;
class CDownload;

#define ULA_SLOTS	16


class CUploadTransfer : public CTransfer
{
public:
	CUploadTransfer(PROTOCOLID nProtocol);
	virtual ~CUploadTransfer();

public:
	CShareazaFile m_oFile;
	bool Equals(const CShareazaFile& oFile) const { return m_oFile.Equals( oFile ); }

	CUploadQueue*	m_pQueue;		// Queue reference
	CUploadFile*	m_pBaseFile;	// Reference file
	uint32_t			m_nUserRating;	// Has the downloader uploaded anything?

	uint64_t			m_nFileBase;	// Base offset in requested file
	bool			m_bFilePartial;	// Partial file flag
	std::wstring			m_sFileTags;	// File sharing tags

	bool			m_bLive;		// Live connection tag
	uint32_t			m_nRequests;	// Request count
	uint64_t			m_nUploaded;	// Bytes uploaded
	uint64_t			m_tContent;		// Send start timestamp

protected:
	bool			m_bStopTransfer;// Should this transfer stop? (to allow queue rotation, etc)
	uint64_t			m_tRotateTime;
	uint64_t			m_tAverageTime;
	int32_t				m_nAveragePos;
	uint32_t			m_nAverageRate[ULA_SLOTS];
	uint32_t			m_nMaxRate;		// Maximum average speed we got
	uint64_t			m_tRatingTime;	// When rating was last calculated

private:
	CFragmentedFile* m_pFile;	// Disk file

public:
	virtual void	Remove(bool bMessage = true, const wchar_t* pszReason = nullptr);
	virtual void	Close(const wchar_t* pszReason = nullptr);
	// Rename, delete or release uploading file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	virtual bool	OnRename(const wchar_t* pszSource, const wchar_t* pszTarget);

	virtual float	GetProgress() const;
	virtual uint32_t	GetAverageSpeed();
	virtual uint32_t	GetMeasuredSpeed();
	virtual uint32_t	GetMaxSpeed() const;
	virtual void	SetSpeedLimit(uint32_t nLimit);

protected:
	virtual bool	OnRun();
	virtual bool	OnRead();
	virtual bool	OnWrite();
	virtual void	OnQueueKick() {};

	void		LongTermAverage(uint64_t tNow);
	void		RotatingQueue(uint64_t tNow);
	void		CalculateRating(uint64_t tNow);
	void		ClearHashes();
	bool		HashesFromURN(const wchar_t* pszURN);
	void		ClearRequest();
	bool		RequestComplete(const CLibraryFile* pFile);
	bool		RequestPartial(CDownload* pDownload);
	void		StartSending(int32_t nState);
	void		AllocateBaseFile();
	void		AttachFile(CFragmentedFile* pFile);

	virtual bool	IsFileOpen() const;
	virtual bool	OpenFile();
	virtual void	CloseFile();
	virtual bool	WriteFile(uint64_t nOffset, const void * pData, uint64_t nLength, uint64_t* pnWritten = nullptr);
	virtual bool	ReadFile(uint64_t nOffset, void * pData, uint64_t nLength, uint64_t* pnRead = nullptr);
};

enum UserRating
{
	urNull, urCredit, urSharing, urNew, urNotSharing
	// 1 = Uploaded more to us than we have to them (We 'owe' them upload)
	// 2 = Known Sharer (We've given them more than they have given us)
	// 3 = New user ()
	// 4 = Known user who has not uploaded (May simply not have anything we want)
};


enum UploadState
{
	upsNull, upsReady, upsConnecting,
	upsRequest, upsHeaders, upsQueued,
	upsUploading, upsResponse,
	upsBrowse, upsTigerTree, upsMetadata, upsPreQueue
};
