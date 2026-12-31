#pragma once

class CShareazaFile;
class CBuffer;
class CConnection;
class CUploadTransfer;


class CUploads
{
// Construction
public:
	CUploads();
	~CUploads();

// Attributes
public:
	uint32_t		m_nCount;			// Active count
	uint32_t		m_nBandwidth;		// Total speed
	uint32_t		m_nTorrentSpeed;	// BitTorrent clamp
public:
	BOOL		m_bStable;			// Stable flag
	uint32_t		m_nBestSpeed;		// Best speed
protected:
	std::list< CUploadTransfer* >	m_pList;

// Operations
public:
	void		Clear(BOOL bMessage = TRUE);
	uint32_t		GetCount(CUploadTransfer* pExcept, int32_t nState = -1) const;
	uint32_t		GetTorrentCount(int32_t nState) const;
public:
	BOOL		AllowMoreTo(const in_addr* pAddress) const;
	BOOL		AllowMoreTo(const in6_addr* pAddress) const;
	BOOL		CanUploadFileTo(const in_addr* pAddress, const CShareazaFile* pFile) const;
	BOOL		CanUploadFileTo(const in6_addr* pAddress, const CShareazaFile* pFile) const;
	BOOL		EnforcePerHostLimit(CUploadTransfer* pUpload, BOOL bRequest = FALSE);
public:
	void		SetStable(uint32_t nSpeed);
	uint32_t		GetBandwidth() const;
	// Calculate upload limit (Bytes/s)
	uint32_t		GetBandwidthLimit() const;
	void		OnRun();
	BOOL		OnAccept(CConnection* pConnection);
	// Rename, delete or release uploading file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	void		OnRename(const wchar_t* pszSource, const wchar_t* pszTarget);
public:
	void		Add(CUploadTransfer* pUpload);
	void		Remove(CUploadTransfer* pUpload);

// List Access
public:
	const std::list< CUploadTransfer* >& GetList() const { return m_pList; }

	inline BOOL Check(CUploadTransfer* pUpload) const
	{
		return std::find( m_pList.begin(), m_pList.end(), pUpload ) != m_pList.end();
	}

	inline INT_PTR GetTransferCount() const
	{
		return GetCount( NULL, -2 );
	}

	inline uint32_t GetTorrentTransferCount() const
	{
		return GetTorrentCount( -2 );
	}

	inline uint32_t GetTorrentUploadCount() const
	{
		return GetTorrentCount( -3 );
	}

};

extern CUploads Uploads;
