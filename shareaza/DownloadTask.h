#pragma once

#include "FileFragments.hpp"
#include "ThreadImpl.h"

class CDownload;
class CHttpRequest;


enum dtask
{
	dtaskNone = 0,			// No task
	dtaskAllocate,			// Allocating...
	dtaskCopy,				// Moving...
	dtaskPreviewRequest,	// Previewing...
	dtaskMergeFile			// Merging...
};


class CDownloadTask : public CThreadImpl
{
public:
	CDownloadTask(CDownload* pDownload);
	virtual ~CDownloadTask();

	void				Allocate();
	void				Copy();
	void				PreviewRequest(LPCTSTR szURL);
	void				MergeFile(CList< CString >* pFiles, BOOL bValidation, const Fragments::List* pGaps);

	bool				HasSucceeded() const;
	void				Abort();
	DWORD				GetFileError() const;
	dtask				GetTaskType() const;
	CString				GetRequest() const;
	// Get progress of current operation (0..100%)
	float				GetProgress() const;
	CBuffer*			IsPreviewAnswerValid(const Hashes::Sha1Hash& oRequestedSHA1) const;

private:
	CDownload*			m_pDownload;
	dtask				m_nTask;
	CAutoPtr< CHttpRequest > m_pRequest;
	bool				m_bSuccess;
	CString				m_sDestination;
	DWORD				m_nFileError;
	CList< CString >	m_oMergeFiles;		// Source filenames
	Fragments::List		m_oMergeGaps;		// Missed ranges in source file
	BOOL				m_bMergeValidation;	// Run validation after merging
	float				m_fProgress;		// Progress of current operation (0..100%)

	void				Construct(dtask nTask);

	static DWORD CALLBACK CopyProgressRoutine(LARGE_INTEGER TotalFileSize,
		LARGE_INTEGER TotalBytesTransferred, LARGE_INTEGER StreamSize,
		LARGE_INTEGER StreamBytesTransferred, DWORD dwStreamNumber,
		DWORD dwCallbackReason, HANDLE hSourceFile, HANDLE hDestinationFile,
		LPVOID lpData);

	void				RunAllocate();
	void				RunCopy();
	void				RunPreviewRequest();
	void				RunMerge();
	void				OnRun();
};
