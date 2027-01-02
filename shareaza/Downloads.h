#pragma once

class CBuffer;
class CConnection;
class CDownload;
class CDownloadSource;
class CEDClient;
class CLibraryFile;
class CMatchFile;
class CQueryHit;
class CShareazaURL;

class CDownloads
{
public:
	enum { dlPathNull, dlPathComplete, dlPathIncomplete };

// Construction
public:
	CDownloads();
	virtual ~CDownloads();

// Attributes
public:
	uint64_t			m_tBandwidthAtMax;			// The last time download bandwidth was all in use
	uint64_t			m_tBandwidthAtMaxED2K;		// The last time all ed2k bandwidth was used
	uint32_t			m_nTransfers;
	uint32_t			m_nBandwidth;
	uint32_t			m_nTryingCount;
	uint32_t			m_nTryingNoSourcesCount;
	bool			m_bClosing;
	uint64_t			m_nComplete;				// The last complete size of incomplete downloads
	uint64_t			m_nTotal;					// The last total size of incomplete downloads
	uint32_t			m_tDateAdded;				// The time file was added in the downloads

private:
	std::list< CDownload* >	m_pList;
	// Phase 3: CMap<ULONG,ULONG,DWORD,DWORD> → std::unordered_map
	std::unordered_map< uint32_t, uint32_t > m_pHostLimits;
	int32_t				m_nRunCookie;
	uint64_t			m_tBandwidthLastCalc;		// The last time the bandwidth was calculated
	bool			m_bAllowMoreDownloads;
	bool			m_bAllowMoreTransfers;

// Operations
public:
	CDownload*	Add(bool bAddToHead = false);
	CDownload*	Add(CQueryHit* pHit, bool bAddToHead = false);
	CDownload*	Add(CMatchFile* pFile, bool bAddToHead = false);
	CDownload*	Add(const CShareazaURL& oURL, bool bAddToHead = false, const wchar_t* pszTargetFolder = nullptr);
	void		Clear(bool bClosing = false);
	void		CloseTransfers();

	intptr_t		GetCount(bool bActiveOnly = false) const;
	uint32_t		GetTryingCount(bool bTorrentsOnly = false, uint32_t nLimit = 0) const;
	uint32_t		GetConnectingTransferCount(uint32_t nLimit = 0) const;
	bool		Check(CDownloadSource* pSource) const;
	bool		Move(CDownload* pDownload, int32_t nDelta);
	bool		Reorder(CDownload* pDownload, CDownload* pBefore);
	uint64_t		GetAmountDownloadedFrom(in_addr* pAddress);

	CDownload*	FindBySDName(const std::wstring& sSDName) const;
	CDownload*	FindByPath(const std::wstring& sPath) const;
	CDownload*	FindByURN(const wchar_t* pszURN, bool bSharedOnly = false) const;
	CDownload*	FindBySHA1(const Hashes::Sha1Hash& oSHA1, bool bSharedOnly = false) const;
	CDownload*	FindByTiger(const Hashes::TigerHash& oTiger, bool bSharedOnly = false) const;
	CDownload*	FindByED2K(const Hashes::Ed2kHash& oED2K, bool bSharedOnly = false) const;
	CDownload*	FindByBTH(const Hashes::BtHash& oBTH, bool bSharedOnly = false) const;
	CDownload*	FindByMD5(const Hashes::Md5Hash& oMD5, bool bSharedOnly = false) const;
	CDownload*	FindBySID(uint32_t nSerID) const;
	uint32_t		GetFreeSID();

	// Load all available .sd-files from Incomplete folder
	void		Load();
	// Load specified .sd-file
	CDownload*	Load(const std::wstring& strPath);
	void		Save(bool bForce = true);
	void		OnRun();
	bool		OnPush(const Hashes::Guid& oGUID, CConnection* pConnection);
	bool		OnQueryHits(const CQueryHit* pHits);
	// File was hashed and verified in the Library
	void		OnVerify(const CLibraryFile* pFile, TRISTATE bVerified);
	// Rename, delete or release downloading file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	void		OnRename(const wchar_t* pszSource, const wchar_t* pszTarget);
	void		SetPerHostLimit(in_addr* pAddress, uint32_t nLimit);
	bool		IsSpaceAvailable(uint64_t nVolume, int32_t nPath = dlPathNull);

	void		UpdateAllows();
	bool		AllowMoreDownloads() const;
	bool		AllowMoreTransfers() const;
	bool		AllowMoreTransfers(in_addr* pAdress, bool bFirstAttempt = false) const;
	void		Remove(CDownload* pDownload);

	const std::list< CDownload* >& GetList() const;
	bool		Check(CDownload* pDownload) const;
private:
//	DWORD		GetTransferCount() const;
	uint32_t		GetBandwidth() const;
	bool		OnDonkeyCallback(CEDClient* pClient, CDownloadSource* pExcept = nullptr);

	CDownloads(const CDownloads&);
};

extern CDownloads Downloads;
