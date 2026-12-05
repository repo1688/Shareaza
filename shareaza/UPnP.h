#pragma once

class CUPnP
{
public:
	CUPnP() {}
	virtual ~CUPnP() {}

	virtual void StartDiscovery() = 0;
	virtual void StopAsyncFind() = 0;
	virtual void DeletePorts() = 0;
	virtual bool IsAsyncFindRunning() = 0;
};
