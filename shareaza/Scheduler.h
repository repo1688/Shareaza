#pragma once

//TODO: Add new tasks here
enum ScheduleTask
{
	BANDWIDTH_FULLSPEED = 0,
	BANDWIDTH_REDUCEDSPEED,
	BANDWIDTH_STOP,
	SYSTEM_DIALUP_DC,
	SYSTEM_EXIT,
	SYSTEM_SHUTDOWN,
	SYSTEM_START
};

//////////////////////////////////////////////////////////////////////
// CScheduler class: Controls scheduler operations

class CScheduler  
{
public:
	static void		Execute(const CString& sTaskData);
	static void		Execute(HWND hShareazaWnd, const CString& sTaskData);
	static void		HangUpConnection();
	static bool		ShutDownComputer();
	static bool		SetShutdownRights();
};
