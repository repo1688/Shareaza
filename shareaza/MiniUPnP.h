#pragma once

#include "UPnP.h"

class CMiniUPnP : public CUPnP, public CThreadImpl
{
public:
	CMiniUPnP();
	virtual ~CMiniUPnP();

	virtual void StartDiscovery();
	virtual void StopAsyncFind();
	virtual void DeletePorts();
	virtual bool IsAsyncFindRunning();

protected:
	uint16_t		m_nExternalTCPPort;
	uint16_t		m_nExternalUDPPort;
	CStringA	m_sControlURL;
	CStringA	m_sServiceType;
	CStringA	m_sExternalAddress;

	void OnRun();
};
