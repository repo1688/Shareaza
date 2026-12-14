#pragma once

class CImageFile;

// Loads 26x26 Flags.png image
class CFlags
{
public:
	CFlags();
	~CFlags();

	BOOL		Load();
	void		Clear();
	int			GetCount() const;
	int			GetFlagIndex(const CString& sCountry) const;
	BOOL		Draw(int i, HDC hdcDst, int x, int y, COLORREF rgbBk, COLORREF rgbFg = CLR_NONE, UINT fStyle = ILD_NORMAL);
	HICON		ExtractIcon(int i);

protected:
	CImageList	m_pImage;	// Flag images

	void		AddFlag(CImageFile* pImage, CRect* pRect, COLORREF crBack);

private:
	CFlags(const CFlags&);
	CFlags& operator=(const CFlags&);
};

extern CFlags Flags;
