#pragma once

class CBuffer;
class CNeighbour;
class CPacket;
class CQueryHashGroup;
class CQuerySearch;
class CShareazaFile;
class CXMLElement;


class CQueryHashTable
{
// Construction
public:
	CQueryHashTable();
	virtual ~CQueryHashTable();

// Attributes
public:
	bool				m_bLive;
	DWORD				m_nCookie;
	BYTE*				m_pHash;
	DWORD				m_nHash;
	DWORD				m_nBits;
	DWORD				m_nInfinity;
	DWORD				m_nCount;
	CBuffer*			m_pBuffer;
	CQueryHashGroup*	m_pGroup;

public:
	// Split phrase to keywords
	static void		MakeKeywords(const CString& strPhrase, CStringList& oKeywords);
	static DWORD	HashWord(LPCTSTR pszString, size_t nStart, size_t nLength, DWORD nBits);

protected:
	// Split word to keywords (Katakana/Hiragana/Kanji helper)
	static void		MakeKeywords(const CString& strWord, WORD nWordType, CStringList& oKeywords);

// Operations
public:
	void	Create();
	void	Clear();
	bool	Merge(const CQueryHashTable* pSource);
	bool	Merge(const CQueryHashGroup* pSource);
	bool	PatchTo(const CQueryHashTable* pTarget, CNeighbour* pNeighbour);
	bool	OnPacket(CPacket* pPacket);
	// Add file hashes and file name splitted on keywords
	void	AddFile(const CShareazaFile& oFile);
	// Add file hashes
	void	AddHashes(const CShareazaFile& oFile);
	// Add string exactly
	void	AddExactString(const CString& strString);
	bool	Check(const CQuerySearch* pSearch) const;
	// Hash string (MUST BE LOWERCASED)
	DWORD	HashWord(LPCTSTR pszString, size_t nStart, size_t nLength) const;
	bool	CheckHash(const DWORD nHash) const;
	int32_t		GetPercent() const;
	void	Draw(HDC hDC, const RECT* pRC);
protected:
	bool	OnReset(CPacket* pPacket);
	bool	OnPatch(CPacket* pPacket);
	bool	PatchToOldShareaza(const CQueryHashTable* pTarget, CNeighbour* pNeighbour);
};
