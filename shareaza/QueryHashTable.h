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
	uint32_t				m_nCookie;
	uint8_t*				m_pHash;
	uint32_t				m_nHash;
	uint32_t				m_nBits;
	uint32_t				m_nInfinity;
	uint32_t				m_nCount;
	CBuffer*			m_pBuffer;
	CQueryHashGroup*	m_pGroup;

public:
	// Split phrase to keywords
	static void		MakeKeywords(const std::wstring& strPhrase, StringList& oKeywords);
	static uint32_t	HashWord(const wchar_t* pszString, size_t nStart, size_t nLength, uint32_t nBits);

protected:
	// Split word to keywords (Katakana/Hiragana/Kanji helper)
	static void		MakeKeywords(const std::wstring& strWord, uint16_t nWordType, StringList& oKeywords);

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
	void	AddExactString(const std::wstring& strString);
	bool	Check(const CQuerySearch* pSearch) const;
	// Hash string (MUST BE LOWERCASED)
	uint32_t	HashWord(const wchar_t* pszString, size_t nStart, size_t nLength) const;
	bool	CheckHash(const uint32_t nHash) const;
	int32_t		GetPercent() const;
	void	Draw(HDC hDC, const RECT* pRC);
protected:
	bool	OnReset(CPacket* pPacket);
	bool	OnPatch(CPacket* pPacket);
	bool	PatchToOldShareaza(const CQueryHashTable* pTarget, CNeighbour* pNeighbour);
};
