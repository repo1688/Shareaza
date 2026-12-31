#pragma once

#include "FileFragments.hpp"
#include "ThreadImpl.h"

class CDownload;


enum dtask
{
	dtaskNone = 0,			// No task
	dtaskAllocate,			// Allocating...
	dtaskCopy,				// Moving...
	dtaskMergeFile			// Merging...
};


class CDownloadTask : public CThreadImpl
{
public:
	CDownloadTask(CDownload* pDownload);
	virtual ~CDownloadTask();

	void				Allocate();
	void				Copy();
	void				MergeFile(std::list< std::wstring >* pFiles, BOOL bValidation, const Fragments::List* pGaps);

	void				Abort();
	uint32_t				GetFileError() const;
	dtask				GetTaskType() const;
	// Get progress of current operation (0..100%)
	float				GetProgress() const;

private:
	CDownload*			m_pDownload;
	dtask				m_nTask;
	bool				m_bSuccess;
	std::wstring				m_sDestination;
	uint32_t				m_nFileError;
	std::list< std::wstring >	m_oMergeFiles;		// Source filenames
	Fragments::List		m_oMergeGaps;		// Missed ranges in source file
	BOOL				m_bMergeValidation;	// Run validation after merging
	float				m_fProgress;		// Progress of current operation (0..100%)

	void				Construct(dtask nTask);

	static bool CopyProgressRoutine(uint64_t nTotal, uint64_t nTransferred, void* pData);

	void				RunAllocate();
	void				RunCopy();
	void				RunMerge();
	void				OnRun();
};
