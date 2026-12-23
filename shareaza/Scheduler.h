#pragma once

//TODO: Add new tasks here
enum ScheduleTask
{
	BANDWIDTH_FULLSPEED = 0,
	BANDWIDTH_REDUCEDSPEED,
	BANDWIDTH_STOP,
	// 3 = legacy SYSTEM_DIALUP_DC (removed)
	SYSTEM_EXIT = 4,
	SYSTEM_SHUTDOWN,
	SYSTEM_START
};

//////////////////////////////////////////////////////////////////////
// CScheduler class: Controls scheduler operations

class CScheduler  
{
public:
	static void		Execute(const std::wstring& sTaskData);
	static void		Execute(HWND hShareazaWnd, const std::wstring& sTaskData);
	static bool		ShutDownComputer();
	static bool		SetShutdownRights();
};
