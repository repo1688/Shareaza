#pragma once


// Control the Windows Firewall, and talk UPnP to the NAT router to setup port forwarding
class CFirewall
{
public:
	CFirewall();
	~CFirewall();

	// Windows Firewall COM interfaces accessed with the object
    CComPtr< INetFwMgr >					FwManager;
    CComPtr< INetFwPolicy >					Policy;
	CComPtr< INetFwProfile >				Profile;
	CComPtr< INetFwServices >				ServiceList;
	CComPtr< INetFwAuthorizedApplications >	ProgramList;
    CComPtr< INetFwOpenPorts >				PortList;

	// Windows Firewall COM interfaces accessed in methods
	CComPtr< INetFwService >				Service;
	CComPtr< INetFwAuthorizedApplication >	Program;
    CComPtr< INetFwOpenPort >				Port;

	// Examples controlling Windows Firewall
	//
	//	// Let a program listen on a socket without Windows Firewall poping up a warning
	//	CFirewall firewall;
	//	firewall.SetupProgram( "C:\\Program Files\\Outlook Express\\msimn.exe", "Outlook Express" );
	//
	//	// Enable the UPnP service in Windows Firewall so we can talk UPnP through it
	//	firewall.SetupService( NET_FW_SERVICE_UPNP );

	// Windows Firewall Methods

	// Initialization
	BOOL Init();
	// Find out if the system is in no-exceptions mode
	BOOL AreExceptionsAllowed() const;
	// Check a box for a service on the Windows Firewall exceptions list
	BOOL SetupService(NET_FW_SERVICE_TYPE service);
	// List a program and check its box
	BOOL SetupProgram(const CString& path, const CString& name, BOOL bRemove);
	// Determine if a program is on the exceptions list
	BOOL IsProgramListed(const CString& path, BOOL* listed);
	// Determine if a service is checked
	BOOL IsServiceEnabled(NET_FW_SERVICE_TYPE service, BOOL* enabled);
	// Determine if a listed program is checked
	BOOL IsProgramEnabled(const CString& path, BOOL* enabled);
	// Add a program to the list with a checked box
	BOOL AddProgram(const CString& path, const CString& name);
	// Add a program to the list with a checked box
	BOOL RemoveProgram(const CString& path);
	// Check the box for a service
	BOOL EnableService(NET_FW_SERVICE_TYPE service);
	// Check the box for a program
	BOOL EnableProgram(const CString& path);
};
