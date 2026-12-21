#pragma once

#include "NeighboursWithConnect.h"

class CNeighbours : public CNeighboursWithConnect
{
public:
	CNeighbours();
	virtual ~CNeighbours();

	std::wstring GetName(const CNeighbour* pNeighbour) const;
	std::wstring GetAgent(const CNeighbour* pNeighbour) const;
	std::wstring GetNick(const CNeighbour* pNeighbour) const;
	std::wstring GetNeighbourList(const wchar_t* szFormat) const;

public:
	friend class CNeighbour;
	friend class CShakeNeighbour;
};

extern CNeighbours Neighbours;
