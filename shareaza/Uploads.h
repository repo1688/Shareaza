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
	DWORD		m_nCount;			// Active count
	DWORD		m_nBandwidth;		// Total speed
	DWORD		m_nTorrentSpeed;	// BitTorrent clamp
public:
	BOOL		m_bStable;			// Stable flag
	DWORD		m_nBestSpeed;		// Best speed
protected:
	CListCompat< CUploadTransfer* >	m_pList;

// Operations
public:
	void		Clear(BOOL bMessage = TRUE);
	DWORD		GetCount(CUploadTransfer* pExcept, int32_t nState = -1) const;
	DWORD		GetTorrentCount(int32_t nState) const;
public:
	BOOL		AllowMoreTo(const IN_ADDR* pAddress) const;
	BOOL		AllowMoreTo(const IN6_ADDR* pAddress) const;
	BOOL		CanUploadFileTo(const IN_ADDR* pAddress, const CShareazaFile* pFile) const;
	BOOL		CanUploadFileTo(const IN6_ADDR* pAddress, const CShareazaFile* pFile) const;
	BOOL		EnforcePerHostLimit(CUploadTransfer* pUpload, BOOL bRequest = FALSE);
public:
	void		SetStable(DWORD nSpeed);
	DWORD		GetBandwidth() const;
	// Calculate upload limit (Bytes/s)
	DWORD		GetBandwidthLimit() const;
	void		OnRun();
	BOOL		OnAccept(CConnection* pConnection);
	// Rename, delete or release uploading file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	void		OnRename(LPCTSTR pszSource, LPCTSTR pszTarget);
public:
	void		Add(CUploadTransfer* pUpload);
	void		Remove(CUploadTransfer* pUpload);

// List Access
public:
	inline POSITION GetIterator() const
	{
		if ( m_pList.empty() ) return NULL;
		auto pIt = new CListCompat<CUploadTransfer*>::const_iterator( m_pList.begin() );
		return (POSITION)pIt;
	}

	inline CUploadTransfer* GetNext(POSITION& pos) const
	{
		auto pIt = (CListCompat<CUploadTransfer*>::const_iterator*)pos;
		CUploadTransfer* p = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pList.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return p;
	}

	inline BOOL Check(CUploadTransfer* pUpload) const
	{
		return std::find( m_pList.begin(), m_pList.end(), pUpload ) != m_pList.end();
	}

	inline INT_PTR GetTransferCount() const
	{
		return GetCount( NULL, -2 );
	}

	inline DWORD GetTorrentTransferCount() const
	{
		return GetTorrentCount( -2 );
	}

	inline DWORD GetTorrentUploadCount() const
	{
		return GetTorrentCount( -3 );
	}

};

extern CUploads Uploads;
