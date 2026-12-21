#pragma once

#include "DownloadWithTorrent.h"

class CDownloadTransfer;


class CDownloadWithTiger : public CDownloadWithTorrent
{
// Construction
protected:
	CDownloadWithTiger();
	virtual ~CDownloadWithTiger();

// Attributes
private:
	CTigerTree	m_pTigerTree;
	uint8_t*		m_pTigerBlock;
	uint32_t		m_nTigerBlock;
	uint32_t		m_nTigerSize;
	uint32_t		m_nTigerSuccess;

	CED2K		m_pHashset;
	uint8_t*		m_pHashsetBlock;
	uint32_t		m_nHashsetBlock;
	uint32_t		m_nHashsetSuccess;

	uint32_t		m_nVerifyCookie;
	int32_t			m_nVerifyHash;
	uint32_t		m_nVerifyBlock;
	QWORD		m_nVerifyOffset;
	QWORD		m_nVerifyLength;
	uint32_t		m_tVerifyLast;

	mutable CMutexEx			m_pTigerSection;

	mutable QWORD				m_nWFLCookie;		// Wanted fragment list cookie
	mutable Fragments::List		m_oWFLCache;		// Wanted fragment list cache

// Operations
public:
	BOOL		GetNextVerifyRange(QWORD& nOffset, QWORD& nLength, BOOL& bSuccess, int32_t nHash = HASH_NULL) const;
	BOOL		NeedTigerTree() const;
	BOOL		SetTigerTree(uint8_t* pTiger, uint32_t nTiger, BOOL bLevel1 = FALSE);
	const CTigerTree* GetTigerTree() const;
	BOOL		NeedHashset() const;
	BOOL		SetHashset(uint8_t* pSource, uint32_t nSource);
	const CED2K* GetHashset() const;

	void		FindZerosRangesHashset();
	void		FindZerosRangesTreeTiger();

	bool		RunMergeFile(const wchar_t* szFilename, BOOL bMergeValidation, const Fragments::List& oMissedGaps, CDownloadTask* pTask);
	void		ResetVerification();
	void		ClearVerification();
	void		RunValidation();
	uint32_t		GetVerifyLength(PROTOCOLID nProtocol = PROTOCOL_ANY, int32_t nHash = HASH_NULL) const;

	// Get list of empty fragments we really want to download
	Fragments::List GetWantedFragmentList() const;

	// Check range against fragments list got from GetWantedFragmentList() call
	BOOL		AreRangesUseful(const Fragments::List& oAvailable) const;
	BOOL		IsRangeUseful(QWORD nOffset, QWORD nLength) const;

	// Like IsRangeUseful() but take the amount of useful ranges
	// relative to the amount of garbage and source speed into account
	BOOL		IsRangeUsefulEnough(CDownloadTransfer* pTransfer, QWORD nOffset, QWORD nLength) const;

	// Select a fragment for a transfer
	BOOL		GetFragment(CDownloadTransfer* pTransfer);

	inline BOOL IsTigerSet() const{
		return m_pTigerBlock != NULL && m_nTigerBlock > 0;
	}

	inline BOOL IsHashsetSet() const{
		return m_pHashsetBlock != NULL && m_nHashsetBlock > 0;
	}

protected:
	bool		IsFullyVerified() const;

public:
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

private:
	uint32_t		GetValidationCookie() const;
	BOOL		FindNewValidationBlock(int32_t nHash);
	void		ContinueValidation();
	void		FinishValidation();
	void		SubtractHelper(Fragments::List& ppCorrupted, uint8_t* pBlock, QWORD nBlock, QWORD nSize);

	// Get list of all fragments which must be downloaded
	// but rounded to nearest smallest hash block (torrent, tiger or ed2k)
	Fragments::List GetHashableFragmentList() const;

	// Get a list of possible download fragments
	Fragments::List GetPossibleFragments(const Fragments::List& oAvailable, Fragments::Fragment& oLargest);

	friend class CEDClient; // AddSourceED2K && m_nHashsetBlock && m_pHashsetBlock
};
