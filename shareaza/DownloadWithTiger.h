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
	uint64_t		m_nVerifyOffset;
	uint64_t		m_nVerifyLength;

	mutable std::recursive_timed_mutex			m_pTigerSection;

	mutable uint64_t				m_nWFLCookie;		// Wanted fragment list cookie
	mutable Fragments::List		m_oWFLCache;		// Wanted fragment list cache

// Operations
public:
	bool		NeedTigerTree() const;
	bool		SetTigerTree(uint8_t* pTiger, uint32_t nTiger, bool bLevel1 = false);
	const CTigerTree* GetTigerTree() const;
	bool		NeedHashset() const;
	bool		SetHashset(uint8_t* pSource, uint32_t nSource);
	const CED2K* GetHashset() const;

	void		FindZerosRangesHashset();
	void		FindZerosRangesTreeTiger();

	bool		RunMergeFile(const wchar_t* szFilename, bool bMergeValidation, const Fragments::List& oMissedGaps, CDownloadTask* pTask);
	void		ResetVerification();
	void		ClearVerification();
	void		RunValidation();
	uint32_t		GetVerifyLength(PROTOCOLID nProtocol = PROTOCOL_ANY, int32_t nHash = HASH_NULL) const;

	// Get list of empty fragments we really want to download
	Fragments::List GetWantedFragmentList() const;

	// Check range against fragments list got from GetWantedFragmentList() call
	bool		AreRangesUseful(const Fragments::List& oAvailable) const;
	bool		IsRangeUseful(uint64_t nOffset, uint64_t nLength) const;

	// Like IsRangeUseful() but take the amount of useful ranges
	// relative to the amount of garbage and source speed into account
	bool		IsRangeUsefulEnough(CDownloadTransfer* pTransfer, uint64_t nOffset, uint64_t nLength) const;

	// Select a fragment for a transfer
	bool		GetFragment(CDownloadTransfer* pTransfer);

	inline bool IsTigerSet() const{
		return m_pTigerBlock != nullptr && m_nTigerBlock > 0;
	}

	inline bool IsHashsetSet() const{
		return m_pHashsetBlock != nullptr && m_nHashsetBlock > 0;
	}

protected:
	bool		IsFullyVerified() const;

public:
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

private:
	bool		FindNewValidationBlock(int32_t nHash);
	void		ContinueValidation();
	void		FinishValidation();
	void		SubtractHelper(Fragments::List& ppCorrupted, uint8_t* pBlock, uint64_t nBlock, uint64_t nSize);

	// Get list of all fragments which must be downloaded
	// but rounded to nearest smallest hash block (torrent, tiger or ed2k)
	Fragments::List GetHashableFragmentList() const;

	// Get a list of possible download fragments
	Fragments::List GetPossibleFragments(const Fragments::List& oAvailable, Fragments::Fragment& oLargest);

	friend class CEDClient; // AddSourceED2K && m_nHashsetBlock && m_pHashsetBlock
};
