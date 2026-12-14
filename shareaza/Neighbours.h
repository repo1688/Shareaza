#pragma once

#include "NeighboursWithConnect.h"

class CNeighbours : public CNeighboursWithConnect
{
public:
	CNeighbours();
	virtual ~CNeighbours();

	CString GetName(const CNeighbour* pNeighbour) const;
	CString GetAgent(const CNeighbour* pNeighbour) const;
	CString GetNick(const CNeighbour* pNeighbour) const;
	CString GetNeighbourList(LPCTSTR szFormat) const;

public:
	friend class CNeighbour;
	friend class CShakeNeighbour;
};

extern CNeighbours Neighbours;
