#pragma once

#include "UPnP.h"

class CUPnPNAT : public CUPnP, public CThreadImpl
{
public:
	CUPnPNAT();
	virtual ~CUPnPNAT();

	virtual void StartDiscovery();
	virtual void StopAsyncFind();
	virtual void DeletePorts();
	virtual bool IsAsyncFindRunning();

protected:
	WORD	m_nExternalTCPPort;
	WORD	m_nExternalUDPPort;
	CString	m_sExternalAddress;

	void OnRun();

	// Create port mapping
	WORD MapPort(IStaticPortMappingCollection* pCollection, LPCWSTR szLocalIP, WORD nPort, LPCWSTR szProtocol, LPCWSTR szDescription);
};
