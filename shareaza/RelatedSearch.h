#if !defined(AFX_RELATEDSEARCH_H__B8423011_3B98_44E5_9B09_40AA1E08EA4A__INCLUDED_)
#define AFX_RELATEDSEARCH_H__B8423011_3B98_44E5_9B09_40AA1E08EA4A__INCLUDED_

#pragma once

#include "ShareazaFile.h"

class CXMLElement;
class CMatchFile;
class CLibraryFile;


class CRelatedSearch : public CShareazaFile
{
// Construction
public:
	CRelatedSearch(CMatchFile* pFile);
	CRelatedSearch(CLibraryFile* pFile);
	virtual ~CRelatedSearch();

// Attributes
public:
	CSchemaPtr		m_pSchema;
	CXMLElement*	m_pXML;
	BOOL			m_bXML;

// Operations
public:
	BOOL		CanSearchForThis();
public:
	BOOL		CanSearchForSimilar();
public:
	BOOL		CanSearchForArtist();
public:
	BOOL		CanSearchForAlbum();
public:
	BOOL		CanSearchForSeries();
protected:
	static std::wstring Tokenise(const wchar_t* psz);

};

#endif // !defined(AFX_RELATEDSEARCH_H__B8423011_3B98_44E5_9B09_40AA1E08EA4A__INCLUDED_)
