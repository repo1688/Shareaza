#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "Registry.h"

#define SMART_VERSION	61

#define Kilo	( 1024 )
#define Mega	( Kilo * 1024 )
#define Giga	( Mega * 1024 )
#define Tera	( Giga * 1024ui64 )
#define Peta	( Tera * 1024ui64 )
#define Exa		( Peta * 1024ui64 )

#define fKilo	( 1024.0 )
#define fMega	( fKilo * 1024.0 )
#define fGiga	( fMega * 1024.0 )
#define fTera	( fGiga * 1024.0 )
#define fPeta	( fTera * 1024.0 )
#define fExa	( fPeta * 1024.0 )

CSettings Settings;

//////////////////////////////////////////////////////////////////////
// CSettings construction

CSettings::CSettings()
{
	// Reset 'live' values.
	Live.DiskSpaceWarning			= false;
	Live.DiskWriteWarning			= false;
	Live.AdultWarning				= false;
	Live.QueueLimitWarning			= false;
	Live.DefaultED2KServersLoaded	= false;
	Live.DefaultDCServersLoaded		= false;
	Live.DonkeyServerWarning		= false;
	Live.UploadLimitWarning			= false;
	Live.DiskSpaceStop				= false;
	Live.BandwidthScale				= 100;
	Live.LoadWindowState			= false;
	Live.AutoClose					= false;
	Live.FirstRun					= false;
}

CSettings::~CSettings()
{
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		delete m_pItems.GetNext( pos );
	}
}

//////////////////////////////////////////////////////////////////////
// CSettings load

void CSettings::Load()
{
	// Add all settings
	Add( L"", L"DebugBTSources", &General.DebugBTSources, false );
	Add( L"", L"DebugLog", &General.DebugLog, false );
	Add( L"", L"DiskSpaceStop", &General.DiskSpaceStop, 25, 1, 0, 1000 , L" M" );
	Add( L"", L"DiskSpaceWarning", &General.DiskSpaceWarning, 500, 1, 5, 2000 , L" M" );
	Add( L"", L"HashIntegrity", &General.HashIntegrity, true );
	Add( L"", L"ItWasLimited", &General.ItWasLimited, false, true );
	Add( L"", L"MaxDebugLogSize", &General.MaxDebugLogSize, 10*Mega, Mega, 0, 100, L" MB" );
	Add( L"", L"MinTransfersRest", &General.MinTransfersRest, 50, 1, 1, 100, L" ms" );
	Add( L"", L"Path", &General.Path );
	Add( L"", L"LogLevel", &General.LogLevel, MSG_INFO, 1, MSG_ERROR, MSG_DEBUG, L" level" );
	Add( L"", L"SearchLog", &General.SearchLog, true );
	Add( L"General", L"UserPath", &General.UserPath );
	Add( L"", L"DialogScan", &General.DialogScan, false );
	Add( L"", L"UnlimitedSettings", &General.UnlimitedSettings, false );

	Add( L"Settings", L"AlwaysOpenURLs", &General.AlwaysOpenURLs, false );
	Add( L"Settings", L"CloseMode", &General.CloseMode, 0, 1, 0, 3 );
	Add( L"Settings", L"FirstRun", &General.FirstRun, true, true );
	Add( L"Settings", L"Upgrade", &General.Upgrade, true, true );
	Add( L"Settings", L"GUIMode", &General.GUIMode, GUI_BASIC );
	Add( L"Settings", L"IgnoreXPsp2", &General.IgnoreXPsp2, false );
	Add( L"Settings", L"Language", &General.Language, L"en" );
	Add( L"Settings", L"LanguageRTL", &General.LanguageRTL, false );
	Add( L"Settings", L"RatesInBytes", &General.RatesInBytes, true );
	Add( L"Settings", L"RatesUnit", &General.RatesUnit, 0 );
	Add( L"Settings", L"Running", &General.Running, false, true );
	Add( L"Settings", L"ShowTimestamp", &General.ShowTimestamp, true );
	Add( L"Settings", L"SizeLists", &General.SizeLists, false );
	Add( L"Settings", L"SmartVersion", &General.SmartVersion, SMART_VERSION );
	Add( L"Settings", L"TrayMinimise", &General.TrayMinimise, false );
	Add( L"Settings", L"LastSettingsPage", &General.LastSettingsPage );
	Add( L"Settings", L"LastSettingsIndex", &General.LastSettingsIndex, 0 );
	Add( L"Settings", L"SearchPanelResults", &General.SearchPanelResults, true );

	Add( L"Interface", L"AutoComplete", &Interface.AutoComplete, true );
	Add( L"Interface", L"CoolMenuEnable", &Interface.CoolMenuEnable, true );
	Add( L"Interface", L"LowResMode", &Interface.LowResMode, false );
	Add( L"Interface", L"TipAlpha", &Interface.TipAlpha, 255, 1, 0, 255 );
	Add( L"Interface", L"TipDelay", &Interface.TipDelay, 600, 1, 100, 5000, L" ms" );
	Add( L"Interface", L"TipDownloads", &Interface.TipDownloads, true );
	Add( L"Interface", L"TipLibrary", &Interface.TipLibrary, true );
	Add( L"Interface", L"TipMedia", &Interface.TipMedia, true );
	Add( L"Interface", L"TipNeighbours", &Interface.TipNeighbours, true );
	Add( L"Interface", L"TipSearch", &Interface.TipSearch, true );
	Add( L"Interface", L"TipUploads", &Interface.TipUploads, true );
	Add( L"Interface", L"Snarl", &Interface.Snarl, false );
	Add( L"Interface", L"SearchWindowsLimit", &Interface.SearchWindowsLimit, 10, 1, 0, 100, L" windows" );
	Add( L"Interface", L"BrowseWindowsLimit", &Interface.BrowseWindowsLimit, 10, 1, 0, 50, L" windows" );

	Add( L"Windows", L"RunWizard", &Windows.RunWizard, false );
	Add( L"Windows", L"RunWarnings", &Windows.RunWarnings, false );
	Add( L"Windows", L"RunPromote", &Windows.RunPromote, false );

	Add( L"Toolbars", L"ShowRemote", &Toolbars.ShowRemote, true );
	Add( L"Toolbars", L"ShowMonitor", &Toolbars.ShowMonitor, true );

	Add( L"Fonts", L"DefaultFont", &Fonts.DefaultFont, NULL, false, setFont );
	Add( L"Fonts", L"PacketDumpFont", &Fonts.PacketDumpFont, NULL, false, setFont );
	Add( L"Fonts", L"SystemLogFont", &Fonts.SystemLogFont, NULL, false, setFont );
	Add( L"Fonts", L"FontSize", &Fonts.FontSize, 11, 1, 8, 48, L" px" );

	Add( L"Library", L"CreateGhosts", &Library.CreateGhosts, true );
	Add( L"Library", L"GhostLimit", &Library.GhostLimit, 1000, 1, 0, 100000, L" files" );
	Add( L"Library", L"FilterURI", &Library.FilterURI );
	Add( L"Library", L"HashWindow", &Library.HashWindow, true );
	Add( L"Library", L"HighPriorityHash", &Library.HighPriorityHash, false );
	Add( L"Library", L"HighPriorityHashing", &Library.HighPriorityHashing, 20, 1, 1, 100, L" MB/s" );
	Add( L"Library", L"HistoryDays", &Library.HistoryDays, 3, 1, 0, 365, L" days" );
	Add( L"Library", L"HistoryTotal", &Library.HistoryTotal, 32, 1, 0, 100, L" files" );
	Add( L"Library", L"LowPriorityHashing", &Library.LowPriorityHashing, 2, 1, 1, 100, L" MB/s" );
	Add( L"Library", L"MarkFileAsDownload", &Library.MarkFileAsDownload, true );
	Add( L"Library", L"MaxMaliciousFileSize", &Library.MaxMaliciousFileSize, Kilo, 1, Kilo, 5*Kilo, L" B" );
	Add( L"Library", L"PanelSize", &Library.PanelSize, 146, 1, 0, 1024, L" px" );
	Add( L"Library", L"PrivateTypes", &Library.PrivateTypes, L"|dtapart|kdbx|ps1|ps1xml|ps2|ps2xml|psc1|psc2|ws|wsf|wsc|wsh|scf|vb|vbs|vbe|js|jse|hta|scr|application|jc!|fb!|bc!|!ut|dbx|part|partial|crdownload|pst|reget|getright|pif|lnk|sd|url|wab|infodb|racestats|chk|tmp|temp|ini|inf|log|old|manifest|met|bak|$$$|---|~~~|###|__incomplete___|" );
	Add( L"Library", L"QueryRouteSize", &Library.QueryRouteSize, 20, 1, 8, 24 );
	Add( L"Library", L"SafeExecute", &Library.SafeExecute, L"" );
	Add( L"Library", L"ScanAPE", &Library.ScanAPE, true );
	Add( L"Library", L"ScanASF", &Library.ScanASF, true );
	Add( L"Library", L"ScanAVI", &Library.ScanAVI, true );
	Add( L"Library", L"ScanCHM", &Library.ScanCHM, true );
	Add( L"Library", L"ScanEXE", &Library.ScanEXE, true );
	Add( L"Library", L"ScanFLV", &Library.ScanFLV, true );
	Add( L"Library", L"ScanImage", &Library.ScanImage, true );
	Add( L"Library", L"ScanMP3", &Library.ScanMP3, true );
	Add( L"Library", L"ScanMPEG", &Library.ScanMPEG, true );
	Add( L"Library", L"ScanMSI", &Library.ScanMSI, true );
	Add( L"Library", L"ScanOGG", &Library.ScanOGG, true );
	Add( L"Library", L"ScanPDF", &Library.ScanPDF, true );
	Add( L"Library", L"SchemaURI", &Library.SchemaURI, CSchema::uriAudio );
	Add( L"Library", L"ShowCoverArt", &Library.ShowCoverArt, true );
	Add( L"Library", L"ShowPanel", &Library.ShowPanel, true );
	Add( L"Library", L"ShowVirtual", &Library.ShowVirtual, true );
	Add( L"Library", L"SourceExpire", &Library.SourceExpire, 24*60*60, 60, 60, 7*24*60*60, L" m" );
	Add( L"Library", L"SourceMesh", &Library.SourceMesh, true );
	Add( L"Library", L"StoreViews", &Library.StoreViews, true );
	Add( L"Library", L"ThumbSize", &Library.ThumbSize, 128, 1, 16, 256, L" px" );
	Add( L"Library", L"TigerHeight", &Library.TigerHeight, 9, 1, 1, 64 );
	Add( L"Library", L"TreeSize", &Library.TreeSize, 200, 1, 0, 1024, L" px" );
	Add( L"Library", L"UseCustomFolders", &Library.UseCustomFolders, true );
	Add( L"Library", L"UseWindowsLibrary", &Library.UseWindowsLibrary, true );
	Add( L"Library", L"UseFolderGUID", &Library.UseFolderGUID, true );
	Add( L"Library", L"VirtualFiles", &Library.VirtualFiles, false );
	Add( L"Library", L"WatchFolders", &Library.WatchFolders, true );
	Add( L"Library", L"WatchFoldersTimeout", &Library.WatchFoldersTimeout, 5, 1, 1, 60, L" s" );
	Add( L"Library", L"SmartSeriesDetection", &Library.SmartSeriesDetection, true );
	Add( L"Library", L"LastUsedView", &Library.LastUsedView );
	Add( L"Library", L"URLExportFormat", &Library.URLExportFormat, L"<a href=\"magnet:?xt=urn:bitprint:[SHA1].[TIGER]&amp;xt=urn:ed2khash:[ED2K]&amp;xt=urn:md5:[MD5]&amp;xl=[ByteSize]&amp;dn=[NameURI]\">[Name]</a><br>" );
	Add( L"Library", L"TooManyWarning", &Library.TooManyWarning, 0, 1, 0, 2 );

	Add( L"Search", L"AdultFilter", &Search.AdultFilter, false );
	Add( L"Search", L"AdvancedPanel", &Search.AdvancedPanel, true );
	Add( L"Search", L"BlankSchemaURI", &Search.BlankSchemaURI, CSchema::uriAudio );
	Add( L"Search", L"BrowseTreeSize", &Search.BrowseTreeSize, 180 );
	Add( L"Search", L"DetailPanelSize", &Search.DetailPanelSize, 100 );
	Add( L"Search", L"DetailPanelVisible", &Search.DetailPanelVisible, true );
	Add( L"Search", L"ExpandMatches", &Search.ExpandMatches, false );
	Add( L"Search", L"FilterMask", &Search.FilterMask, 0x168 );
	Add( L"Search", L"LowestPriorityThrottle", &Search.LowestPriorityThrottle, 30000, 1000, 1, 120, L" s" );
	Add( L"Search", L"MediumPriorityThrottle", &Search.MediumPriorityThrottle, 800, 1, 100, 5000, L" ms" );
	Add( L"Search", L"GeneralThrottle", &Search.GeneralThrottle, 200, 1, 200, 1000, L" ms" );
	Add( L"Search", L"HideSearchPanel", &Search.HideSearchPanel, false );
	Add( L"Search", L"HighlightNew", &Search.HighlightNew, true );
	Add( L"Search", L"LastSchemaURI", &Search.LastSchemaURI );
	Add( L"Search", L"MonitorFilter", &Search.MonitorFilter );
	Add( L"Search", L"MonitorQueue", &Search.MonitorQueue, 128, 1, 1, 4096 );
	Add( L"Search", L"MonitorSchemaURI", &Search.MonitorSchemaURI, CSchema::uriAudio );
	Add( L"Search", L"SchemaTypes", &Search.SchemaTypes, true );
	Add( L"Search", L"SearchPanel", &Search.SearchPanel, true );
	Add( L"Search", L"ShowNames", &Search.ShowNames, true );
	Add( L"Search", L"SpamFilterThreshold", &Search.SpamFilterThreshold, 20, 1, 0, 100, L"%" );
	Add( L"Search", L"SwitchToTransfers", &Search.SwitchToTransfers, true );
	Add( L"Search", L"ClearPrevious", &Search.ClearPrevious, 0, 1, 0, 2 );
	Add( L"Search", L"SanityCheck", &Search.SanityCheck, true );
	Add( L"Search", L"AutoPreview", &Search.AutoPreview, true );

	Add( L"MediaPlayer", L"Aspect", &MediaPlayer.Aspect, smaDefault );
	Add( L"MediaPlayer", L"AviPreviewCLSID", &MediaPlayer.AviPreviewCLSID, L"{394011F0-6D5C-42a3-96C6-24B9AD6B010C}" );
	Add( L"MediaPlayer", L"EnableEnqueue", &MediaPlayer.EnableEnqueue, false );
	Add( L"MediaPlayer", L"EnablePlay", &MediaPlayer.EnablePlay, false );
	Add( L"MediaPlayer", L"FileTypes", &MediaPlayer.FileTypes, L"" );
	Add( L"MediaPlayer", L"ListSize", &MediaPlayer.ListSize, 240 );
	Add( L"MediaPlayer", L"ListVisible", &MediaPlayer.ListVisible, true );
	Add( L"MediaPlayer", L"MediaServicesCLSID", &MediaPlayer.MediaServicesCLSID, L"{3DC28AA6-A597-4E03-96DF-ADA19155B0BE}" );
	Add( L"MediaPlayer", L"Mp3PreviewCLSID", &MediaPlayer.Mp3PreviewCLSID, L"{BF00DBCC-90A2-4f46-8171-7D4F929D035F}" );
	Add( L"MediaPlayer", L"Mpeg1PreviewCLSID", &MediaPlayer.Mpeg1PreviewCLSID, L"{9AA8DF47-B8FE-47da-AB1A-2DAA0DA0B646}" );
	Add( L"MediaPlayer", L"Random", &MediaPlayer.Random, false );
	Add( L"MediaPlayer", L"Repeat", &MediaPlayer.Repeat, false );
	Add( L"MediaPlayer", L"ServicePath", &MediaPlayer.ServicePath,L"");
	Add( L"MediaPlayer", L"ShortPaths", &MediaPlayer.ShortPaths, false );
	Add( L"MediaPlayer", L"StatusVisible", &MediaPlayer.StatusVisible, true );
	Add( L"MediaPlayer", L"VisCLSID", &MediaPlayer.VisCLSID, L"{591A5CFF-3172-4020-A067-238542DDE9C2}" );
	Add( L"MediaPlayer", L"VisPath", &MediaPlayer.VisPath );
	Add( L"MediaPlayer", L"VisSize", &MediaPlayer.VisSize, 1 );
	Add( L"MediaPlayer", L"VisSoniqueCLSID", &MediaPlayer.VisSoniqueCLSID, L"{D07E630D-A850-4f11-AD29-3D3848B67EFE}" );
	Add( L"MediaPlayer", L"VisWrapperCLSID", &MediaPlayer.VisWrapperCLSID, L"{C3B7B25C-6B8B-481A-BC48-59F9A6F7B69A}" );
	Add( L"MediaPlayer", L"Volume", &MediaPlayer.Volume, 1.0f );
	Add( L"MediaPlayer", L"Zoom", (uint32_t*)&MediaPlayer.Zoom, smzFill );

	Add( L"Web", L"ED2K", &Web.ED2K, true );
	Add( L"Web", L"Gnutella", &Web.Gnutella, true );
	Add( L"Web", L"Magnet", &Web.Magnet, true );
	Add( L"Web", L"Foxy", &Web.Foxy, true );
	Add( L"Web", L"Piolet", &Web.Piolet, true );
	Add( L"Web", L"Torrent", &Web.Torrent, true );
	Add( L"Web", L"DC", &Web.DC, true );

	Add( L"Connection", L"AutoConnect", &Connection.AutoConnect, true );
	Add( L"Connection", L"ConnectThrottle", &Connection.ConnectThrottle, 250, 1, 0, 5000, L" ms" );
	Add( L"Connection", L"DeleteUPnPPorts", &Connection.DeleteUPnPPorts, true );
	Add( L"Connection", L"DetectConnectionLoss", &Connection.DetectConnectionLoss, true );
	Add( L"Connection", L"DetectConnectionReset", &Connection.DetectConnectionReset, false );
	Add( L"Connection", L"EnableUPnP", &Connection.EnableUPnP, true );
	Add( L"Connection", L"FailureLimit", &Connection.FailureLimit, 3, 1, 1, 512 );
	Add( L"Connection", L"FailurePenalty", &Connection.FailurePenalty, 300, 1, 30, 3600, L" s" );
	Add( L"Connection", L"FirewallState", &Connection.FirewallState, CONNECTION_AUTO, 1, CONNECTION_AUTO, CONNECTION_OPEN_UDPONLY );
	Add( L"Connection", L"ForceConnectedState", &Connection.ForceConnectedState, true );
	Add( L"Connection", L"IgnoreLocalIP", &Connection.IgnoreLocalIP, true );
	Add( L"Connection", L"IgnoreOwnIP", &Connection.IgnoreOwnIP, true );
	Add( L"Connection", L"IgnoreOwnUDP", &Connection.IgnoreOwnUDP, true );
	Add( L"Connection", L"InBind", &Connection.InBind, false );
	Add( L"Connection", L"InHost", &Connection.InHost );
	Add( L"Connection", L"InPort", &Connection.InPort, protocolPorts[ PROTOCOL_G2 ], 1, 1, 65535 );
#ifdef LAN_MODE
	Add( L"Connection", L"InSpeed", &Connection.InSpeed, 40960 );
	Add( L"Connection", L"OutSpeed", &Connection.OutSpeed, 40960 );
#else  // LAN_MODE
	Add( L"Connection", L"InSpeed", &Connection.InSpeed, 2048 );
	Add( L"Connection", L"OutSpeed", &Connection.OutSpeed, 256 );
#endif // LAN_MODE
	Add( L"Connection", L"OutHost", &Connection.OutHost );
	Add( L"Connection", L"RandomPort", &Connection.RandomPort, false );
	Add( L"Connection", L"RequireForTransfers", &Connection.RequireForTransfers, true );
	Add( L"Connection", L"Reuse", &Connection.Reuse, false );
	Add( L"Connection", L"SendBuffer", &Connection.SendBuffer, 8*Kilo, 1, 0, 64*Kilo, L" B" );
	Add( L"Connection", L"SkipWANIPSetup", &Connection.SkipWANIPSetup, false );
	Add( L"Connection", L"SkipWANPPPSetup", &Connection.SkipWANPPPSetup, false );
	Add( L"Connection", L"SlowConnect", &Connection.SlowConnect, false );
	Add( L"Connection", L"TimeoutConnect", &Connection.TimeoutConnect, 16*1000, 1000, 1, 2*60, L" s" );
	Add( L"Connection", L"TimeoutHandshake", &Connection.TimeoutHandshake, 45*1000, 1000, 1, 5*60, L" s" );
	Add( L"Connection", L"TimeoutTraffic", &Connection.TimeoutTraffic, 140*1000, 1000, 10, 60*60, L" s" );
	Add( L"Connection", L"UPnPRefreshTime", &Connection.UPnPRefreshTime, 30*60*1000, 60*1000, 5, 24*60, L" m" );
	Add( L"Connection", L"UPnPTimeout", &Connection.UPnPTimeout, 5*1000, 1, 0, 60*1000, L" ms" );
	Add( L"Connection", L"ZLibCompressionLevel", &Connection.ZLibCompressionLevel, 9, 1, 0, 9, L" level" ); 
	Add( L"Connection", L"IgnoredCountry", &Connection.IgnoredCountry, L"|TW|HK|CN|" );
	Add( L"Connection", L"EnableMulticast", &Connection.EnableMulticast, true );
	Add( L"Connection", L"MulticastLoop", &Connection.MulticastLoop, false );
	Add( L"Connection", L"MulticastTTL", &Connection.MulticastTTL, 1, 1, 0, 255 );
#ifdef LAN_MODE
	Add( L"Connection", L"EnableBroadcast", &Connection.EnableBroadcast, true );
#else  // LAN_MODE
	Add( L"Connection", L"EnableBroadcast", &Connection.EnableBroadcast, false );
#endif // LAN_MODE

	Add( L"Bandwidth", L"Downloads", &Bandwidth.Downloads, 0 );
	Add( L"Bandwidth", L"HubIn", &Bandwidth.HubIn, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"HubOut", &Bandwidth.HubOut, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"LeafIn", &Bandwidth.LeafIn, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"LeafOut", &Bandwidth.LeafOut, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"PeerIn", &Bandwidth.PeerIn, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"PeerOut", &Bandwidth.PeerOut, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"Request", &Bandwidth.Request, 32*128, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"UdpOut", &Bandwidth.UdpOut, 0, 128, 0, 8192, L" Kb/s" );
	Add( L"Bandwidth", L"Uploads", &Bandwidth.Uploads, 0 );

	Add( L"Community", L"ServeFiles", &Community.ServeFiles, true );
	Add( L"Community", L"ServeProfile", &Community.ServeProfile, true );

	Add( L"Discovery", L"AccessThrottle", &Discovery.AccessThrottle, 60*60, 60, 1, 180, L" m" );
	Add( L"Discovery", L"BootstrapCount", &Discovery.BootstrapCount, 10, 1, 0, 20 );
	Add( L"Discovery", L"CacheCount", &Discovery.CacheCount, 50, 1, 1, 256 );
	Add( L"Discovery", L"DefaultUpdate", &Discovery.DefaultUpdate, 60*60, 60, 1, 60*24, L" m" );
	Add( L"Discovery", L"FailureLimit", &Discovery.FailureLimit, 2, 1, 1, 512 );
	Add( L"Discovery", L"Lowpoint", &Discovery.Lowpoint, 10, 1, 1, 512 );
	Add( L"Discovery", L"AccessPeriod", &Discovery.AccessPeriod, 30*60, 60, 1, 60*24, L" m" );

	Add( L"Gnutella", L"ConnectFactor", &Gnutella.ConnectFactor, 4, 1, 1, 20, L"x" );
	Add( L"Gnutella", L"ConnectThrottle", &Gnutella.ConnectThrottle, 30, 1, 0, 60*60, L" s" );
	Add( L"Gnutella", L"DeflateHub2Hub", &Gnutella.DeflateHub2Hub, true );
	Add( L"Gnutella", L"DeflateHub2Leaf", &Gnutella.DeflateHub2Leaf, true );
	Add( L"Gnutella", L"DeflateLeaf2Hub", &Gnutella.DeflateLeaf2Hub, false );
	Add( L"Gnutella", L"HitsPerPacket", &Gnutella.HitsPerPacket, 8, 1, 1, 8, L" files" );
	Add( L"Gnutella", L"HostCacheSize", &Gnutella.HostCacheSize, 1024, 1, 32, 16384, L" hosts" );
	Add( L"Gnutella", L"HostCacheView", &Gnutella.HostCacheView, PROTOCOL_ED2K );
	Add( L"Gnutella", L"MaxHits", &Gnutella.MaxHits, 64, 1, 0, 4096, L" files" );
	Add( L"Gnutella", L"MaximumPacket", &Gnutella.MaximumPacket, 64 * Kilo, Kilo, 32, 256, L" KB" );
	Add( L"Gnutella", L"MaxResults", &Gnutella.MaxResults, 150, 1, 1, 300, L" hits" );
	Add( L"Gnutella", L"RouteCache", &Gnutella.RouteCache, 600, 60, 1, 120, L" m" );
	Add( L"Gnutella", L"SpecifyProtocol", &Gnutella.SpecifyProtocol, true );

	Add( L"Gnutella1", L"ClientMode", &Gnutella1.ClientMode, MODE_LEAF, 1, MODE_AUTO, MODE_HUB );
	Add( L"Gnutella1", L"DefaultTTL", &Gnutella1.DefaultTTL, 3, 1, 1, 3 );
	Add( L"Gnutella1", L"EnableAlways", &Gnutella1.EnableAlways, false );
	Add( L"Gnutella1", L"EnableGGEP", &Gnutella1.EnableGGEP, true );
	Add( L"Gnutella1", L"EnableOOB", &Gnutella1.EnableOOB, false );	// TODO: Change this to "true" after OOB fully implemented.
	Add( L"Gnutella1", L"HostCount", &Gnutella1.HostCount, 15, 1, 1, 50 );
	Add( L"Gnutella1", L"HostExpire", &Gnutella1.HostExpire, 2*24*60*60, 24*60*60, 1, 100, L" d" );
	Add( L"Gnutella1", L"MaxHostsInPongs", &Gnutella1.MaxHostsInPongs, 10, 1, 5, 30 );
	Add( L"Gnutella1", L"MaximumQuery", &Gnutella1.MaximumQuery, 256, 1, 32, 262144 );
	Add( L"Gnutella1", L"MaximumTTL", &Gnutella1.MaximumTTL, 10, 1, 1, 10 );
	Add( L"Gnutella1", L"MCastPingRate", &Gnutella1.MCastPingRate, 60*1000, 1000, 60, 60*60, L" s" );
	Add( L"Gnutella1", L"NumHubs", &Gnutella1.NumHubs, 3, 1, 1, 5 );
	Add( L"Gnutella1", L"NumLeafs", &Gnutella1.NumLeafs, 50, 1, 5, 1024 );
	Add( L"Gnutella1", L"NumPeers", &Gnutella1.NumPeers, 32, 1, 15, 64 ); // For X-Degree
	Add( L"Gnutella1", L"PacketBufferSize", &Gnutella1.PacketBufferSize, 64, 1, 1, 1024, L" packets" );
	Add( L"Gnutella1", L"PacketBufferTime", &Gnutella1.PacketBufferTime, 60000, 1000, 10, 180, L" s" );
	Add( L"Gnutella1", L"PingFlood", &Gnutella1.PingFlood, 3000, 1000, 0, 30, L" s" );
	Add( L"Gnutella1", L"PingRate", &Gnutella1.PingRate, 30000, 1000, 15, 180, L" s" );
	Add( L"Gnutella1", L"PongCache", &Gnutella1.PongCache, 10000, 1000, 1, 180, L" s" );
	Add( L"Gnutella1", L"PongCount", &Gnutella1.PongCount, 10, 1, 1, 64 );
	Add( L"Gnutella1", L"QueryGlobalThrottle", &Gnutella1.QueryGlobalThrottle, 60*1000, 1000, 60, 60*60, L" s" );
	Add( L"Gnutella1", L"QueryHitUTF8", &Gnutella1.QueryHitUTF8, true );
	Add( L"Gnutella1", L"QuerySearchUTF8", &Gnutella1.QuerySearchUTF8, true );
	Add( L"Gnutella1", L"QueryThrottle", &Gnutella1.QueryThrottle, 120, 1, 30, 60*60, L" s" );
	Add( L"Gnutella1", L"SearchTTL", &Gnutella1.SearchTTL, 3, 1, 1, 3 );
	Add( L"Gnutella1", L"TranslateTTL", &Gnutella1.TranslateTTL, 2, 1, 1, 2 );
	Add( L"Gnutella1", L"VendorMsg", &Gnutella1.VendorMsg, true );

	Add( L"Gnutella2", L"ClientMode", &Gnutella2.ClientMode, MODE_AUTO );
	Add( L"Gnutella2", L"EnableAlways", &Gnutella2.EnableAlways, true );
	Add( L"Gnutella2", L"HAWPeriod", &Gnutella2.HAWPeriod, 5*60*1000, 1000, 1, 60*60, L" s" );
	Add( L"Gnutella2", L"HostCurrent", &Gnutella2.HostCurrent, 10*60, 60, 1, 24*60, L" m" );
	Add( L"Gnutella2", L"HostCount", &Gnutella2.HostCount, 15, 1, 1, 50 );
	Add( L"Gnutella2", L"HostExpire", &Gnutella2.HostExpire, 2*24*60*60, 24*60*60, 1, 100, L" d" );
	Add( L"Gnutella2", L"HubHorizonSize", &Gnutella2.HubHorizonSize, 128, 1, 32, 512 );
	Add( L"Gnutella2", L"HubVerified", &Gnutella2.HubVerified, false );
	Add( L"Gnutella2", L"KHLHubCount", &Gnutella2.KHLHubCount, 50, 1, 1, 256 );
	Add( L"Gnutella2", L"KHLPeriod", &Gnutella2.KHLPeriod, 60*1000, 1000, 1, 60*60, L" s" );
	Add( L"Gnutella2", L"LNIPeriod", &Gnutella2.LNIPeriod, 60*1000, 1000, 1, 60*60, L" s" );
#ifdef LAN_MODE
	Add( L"Gnutella2", L"NumHubs", &Gnutella2.NumHubs, 1, 1, 1, 3 );
	Add( L"Gnutella2", L"NumLeafs", &Gnutella2.NumLeafs, 1024, 1, 50, 1024 );
	Add( L"Gnutella2", L"NumPeers", &Gnutella2.NumPeers, 1, 1, 0, 64 );
#else // LAN_MODE
	Add( L"Gnutella2", L"NumHubs", &Gnutella2.NumHubs, 2, 1, 1, 3 );
	Add( L"Gnutella2", L"NumLeafs", &Gnutella2.NumLeafs, 300, 1, 50, 0x7FFFFFFF );
	Add( L"Gnutella2", L"NumPeers", &Gnutella2.NumPeers, 6, 1, 4, 64 );
#endif // LAN_MODE
	Add( L"Gnutella2", L"PingRate", &Gnutella2.PingRate, 15000, 1000, 5, 180, L" s" );
	Add( L"Gnutella2", L"PingRelayLimit", &Gnutella2.PingRelayLimit, 10, 1, 10, 30 );
	Add( L"Gnutella2", L"QueryGlobalThrottle", &Gnutella2.QueryGlobalThrottle, 125, 1, 1, 60*1000, L" ms" );
	Add( L"Gnutella2", L"QueryHostDeadline", &Gnutella2.QueryHostDeadline, 10*60, 1, 1, 120*60, L" s" );
	Add( L"Gnutella2", L"QueryThrottle", &Gnutella2.QueryThrottle, 120, 1, 30, 60*60, L" s" );
	Add( L"Gnutella2", L"QueryLimit", &Gnutella2.QueryLimit, 2400, 1, 0, 10000 );
	Add( L"Gnutella2", L"RequeryDelay", &Gnutella2.RequeryDelay, 4*60*60, 60*60, 1, 24, L" h" );
	Add( L"Gnutella2", L"UdpBuffers", &Gnutella2.UdpBuffers, 512, 1, 16, 2048 );
	Add( L"Gnutella2", L"UdpGlobalThrottle", &Gnutella2.UdpGlobalThrottle, 1, 1, 0, 10000 );
	Add( L"Gnutella2", L"UdpInExpire", &Gnutella2.UdpInExpire, 30000, 1000, 1, 300, L" s" );
	Add( L"Gnutella2", L"UdpInFrames", &Gnutella2.UdpInFrames, 256, 1, 16, 2048 );
	Add( L"Gnutella2", L"UdpMTU", &Gnutella2.UdpMTU, 500, 1, 16, 10*Kilo, L" B" );
	Add( L"Gnutella2", L"UdpOutExpire", &Gnutella2.UdpOutExpire, 26000, 1000, 1, 300, L" s" );
	Add( L"Gnutella2", L"UdpOutFrames", &Gnutella2.UdpOutFrames, 256, 1, 16, 2048 );
	Add( L"Gnutella2", L"UdpOutResend", &Gnutella2.UdpOutResend, 6000, 1000, 1, 300, L" s" );

	Add( L"eDonkey", L"CloseNeighboursOnConnect", &eDonkey.CloseNeighboursOnConnect, true );
	Add( L"eDonkey", L"DefaultServerFlags", &eDonkey.DefaultServerFlags, 0xFFFFFFFF );
	Add( L"eDonkey", L"DequeueTime", &eDonkey.DequeueTime, 3600, 60, 2, 512, L" m" );
	Add( L"eDonkey", L"EnableAlways", &eDonkey.EnableAlways, false );
	Add( L"eDonkey", L"Endgame", &eDonkey.Endgame, true );
	Add( L"eDonkey", L"ExtendedRequest", &eDonkey.ExtendedRequest, 2, 1, 0, 2 );
	Add( L"eDonkey", L"FastConnect", &eDonkey.FastConnect, false );
	Add( L"eDonkey", L"ForceHighID", &eDonkey.ForceHighID, true );
	Add( L"eDonkey", L"FrameSize", &eDonkey.FrameSize, 10*Kilo, Kilo, 1, Kilo, L" KB" );
	Add( L"eDonkey", L"GetSourcesThrottle", &eDonkey.GetSourcesThrottle, 8*60*60*1000, 60*60*1000, 1, 24, L" h" );
	Add( L"eDonkey", L"LargeFileSupport", &eDonkey.LargeFileSupport, true );
	Add( L"eDonkey", L"LearnNewServers", &eDonkey.LearnNewServers, false );
	Add( L"eDonkey", L"LearnNewServersClient", &eDonkey.LearnNewServersClient, false );
	Add( L"eDonkey", L"MagnetSearch", &eDonkey.MagnetSearch, true );
	Add( L"eDonkey", L"MaxLinks", &eDonkey.MaxLinks, 200, 1, 1, 2048 );
	Add( L"eDonkey", L"MaxResults", &eDonkey.MaxResults, 100, 1, 1, 200 );
	Add( L"eDonkey", L"MaxShareCount", &eDonkey.MaxShareCount, 1000, 1, 25, 20000 );
	Add( L"eDonkey", L"MinServerFileSize", &eDonkey.MinServerFileSize, 0, 1, 0, 50, L" MB" );
	Add( L"eDonkey", L"NumServers", &eDonkey.NumServers, 1, 1, 0, 1 );
	Add( L"eDonkey", L"PacketThrottle", &eDonkey.PacketThrottle, 500, 1, 250, 5000, L" ms" );
	Add( L"eDonkey", L"QueryFileThrottle", &eDonkey.QueryFileThrottle, 60*60*1000, 60*1000, 30, 120, L" m" );
	Add( L"eDonkey", L"QueryGlobalThrottle", &eDonkey.QueryGlobalThrottle, 1000, 1, 1000, 20000, L" ms" );
	Add( L"eDonkey", L"QueryThrottle", &eDonkey.QueryThrottle, 120, 1, 60, 60*60, L" s" );
	Add( L"eDonkey", L"QueueRankThrottle", &eDonkey.QueueRankThrottle, 2*60*1000, 1000, 60, 600, L" s" );
	Add( L"eDonkey", L"ReAskTime", &eDonkey.ReAskTime, 29*60, 60, 20, 360, L" m" );
	Add( L"eDonkey", L"RequestPipe", &eDonkey.RequestPipe, 3, 1, 1, 10 );
	Add( L"eDonkey", L"RequestSize", &eDonkey.RequestSize, 90*Kilo, Kilo, 10, Kilo, L" KB" );
	Add( L"eDonkey", L"SendPortServer", &eDonkey.SendPortServer, false );
	Add( L"eDonkey", L"ServerListURL", &eDonkey.ServerListURL, L"http://upd.emule-security.org/server.met" );
	Add( L"eDonkey", L"ServerWalk", &eDonkey.ServerWalk, true );
	Add( L"eDonkey", L"SourceThrottle", &eDonkey.SourceThrottle, 1000, 1, 250, 5000, L" ms" );
	Add( L"eDonkey", L"StatsGlobalThrottle", &eDonkey.StatsGlobalThrottle, 30*60*1000, 60*1000, 30, 120, L" m" );
	Add( L"eDonkey", L"StatsServerThrottle", &eDonkey.StatsServerThrottle, 4*60*60, 60, 1, 7*24*60, L" m" );
	Add( L"eDonkey", L"AutoDiscovery", &eDonkey.AutoDiscovery, true );

	Add( L"DC", L"DequeueTime", &DC.DequeueTime, 5*60*1000, 1000, 2*60, 60*60, L" s" );
	Add( L"DC", L"EnableAlways", &DC.EnableAlways, false );
	Add( L"DC", L"NumServers", &DC.NumServers, 1, 1, 0, 5 );
	Add( L"DC", L"QueryThrottle", &DC.QueryThrottle, 2*60, 1, 30, 60*60, L" s" );
	Add( L"DC", L"ReAskTime", &DC.ReAskTime, 60*1000, 1000, 30, 60*60, L" s" );
	Add( L"DC", L"AutoDiscovery", &DC.AutoDiscovery, true );

	Add( L"BitTorrent", L"AutoClear", &BitTorrent.AutoClear, false );
	Add( L"BitTorrent", L"AutoMerge", &BitTorrent.AutoMerge, true );
	Add( L"BitTorrent", L"AutoSeed", &BitTorrent.AutoSeed, true );
	Add( L"BitTorrent", L"BandwidthPercentage", &BitTorrent.BandwidthPercentage, 80, 1, 50, 95, L" %" );
	Add( L"BitTorrent", L"ClearRatio", &BitTorrent.ClearRatio, 120, 1, 100, 999, L" %" );
	Add( L"BitTorrent", L"ConnectThrottle", &BitTorrent.ConnectThrottle, 6*60, 1, 0, 60*60, L" s" );
	Add( L"BitTorrent", L"DefaultTracker", &BitTorrent.DefaultTracker, L"udp://tracker.openbittorrent.com:80" );
	Add( L"BitTorrent", L"DefaultTrackerPeriod", &BitTorrent.DefaultTrackerPeriod, 5*60000, 60000, 5, 120, L" m" );
	Add( L"BitTorrent", L"DownloadConnections", &BitTorrent.DownloadConnections, 40, 1, 1, 800 );
	Add( L"BitTorrent", L"DownloadTorrents", &BitTorrent.DownloadTorrents, 3, 1, 1, 10 );
	Add( L"BitTorrent", L"EnableAlways", &BitTorrent.EnableAlways, true );
	Add( L"BitTorrent", L"EnableDHT", &BitTorrent.EnableDHT, true );
	Add( L"BitTorrent", L"EnablePromote", &BitTorrent.EnablePromote, true );
	Add( L"BitTorrent", L"Endgame", &BitTorrent.Endgame, true );
	Add( L"BitTorrent", L"HostExpire", &BitTorrent.HostExpire, 2*24*60*60, 24*60*60, 1, 100, L" d" );
	Add( L"BitTorrent", L"LinkPing", &BitTorrent.LinkPing, 120*1000, 1000, 10, 60*10, L" s" );
	Add( L"BitTorrent", L"LinkTimeout", &BitTorrent.LinkTimeout, 180*1000, 1000, 10, 60*10, L" s" );
	Add( L"BitTorrent", L"PeerID", &BitTorrent.PeerID, L"" );
	Add( L"BitTorrent", L"PreferenceBTSources", &BitTorrent.PreferenceBTSources, true );
	Add( L"BitTorrent", L"QueryHostDeadline", &BitTorrent.QueryHostDeadline, 30, 1, 1, 60*60, L" s" );
	Add( L"BitTorrent", L"RandomPeriod", &BitTorrent.RandomPeriod, 30*1000, 1000, 1, 60*5, L" s" );
	Add( L"BitTorrent", L"RequestLimit", &BitTorrent.RequestLimit, 128*Kilo, Kilo, 1, 1024, L" KB" );
	Add( L"BitTorrent", L"RequestPipe", &BitTorrent.RequestPipe, 4, 1, 1, 10 );
	Add( L"BitTorrent", L"RequestSize", &BitTorrent.RequestSize, 16*Kilo, Kilo, 8, 128, L" KB" );
	Add( L"BitTorrent", L"SourceExchangePeriod", &BitTorrent.SourceExchangePeriod, 10, 1, 1, 60*5, L" m" );
	Add( L"BitTorrent", L"TorrentCodePage", &BitTorrent.TorrentCodePage, 0, 1, 0, 9999999 );
	Add( L"BitTorrent", L"TorrentCreatorPath", &BitTorrent.TorrentCreatorPath );
	Add( L"BitTorrent", L"TrackerKey", &BitTorrent.TrackerKey, true );
	Add( L"BitTorrent", L"UploadCount", &BitTorrent.UploadCount, 4, 1, 2, 16 );
	Add( L"BitTorrent", L"UtPexPeriod", &BitTorrent.UtPexPeriod, 60*1000, 1000, 10, 60*10, L" s" );

	Add( L"Downloads", L"AllowBackwards", &Downloads.AllowBackwards, true );
	Add( L"Downloads", L"AllowFirstAttempt", &Downloads.AllowUnlimitedFirstAttempt, false );
	Add( L"Downloads", L"AutoClear", &Downloads.AutoClear, false );
	Add( L"Downloads", L"AutoExpand", &Downloads.AutoExpand, false );
	Add( L"Downloads", L"AutoShow", &Downloads.AutoShow, true );
	Add( L"Downloads", L"BufferSize", &Downloads.BufferSize, 80*Kilo, Kilo, 0, 512, L" KB" );
	Add( L"Downloads", L"ChunkSize", &Downloads.ChunkSize, 512*Kilo, Kilo, 0, 10*Kilo, L" KB" );
	Add( L"Downloads", L"ChunkStrap", &Downloads.ChunkStrap, 128*Kilo, Kilo, 0, 10*Kilo, L" KB" );
	Add( L"Downloads", L"ClearDelay", &Downloads.ClearDelay, 30*1000, 1000, 1, 30*60, L" s" );
	Add( L"Downloads", L"ClearSourcesAfter", &Downloads.ClearSourcesAfter, true );
	Add( L"Downloads", L"CompletePath", &Downloads.CompletePath );
	Add( L"Downloads", L"ConnectThrottle", &Downloads.ConnectThrottle, 250, 1, 0, 5000, L" ms" );
	Add( L"Downloads", L"ForceBrowse", &Downloads.ForceBrowse, false );
	Add( L"Downloads", L"FilterMask", &Downloads.FilterMask, 0xFFFFFFFF );
	Add( L"Downloads", L"FlushSD", &Downloads.FlushSD, true );
	Add( L"Downloads", L"IncompletePath", &Downloads.IncompletePath );
	Add( L"Downloads", L"CountOnlyWithSources", &Downloads.CountOnlyWithSources, false );
	Add( L"Downloads", L"MaxAllowedFailures", &Downloads.MaxAllowedFailures, 10, 1, 3, 40 );
	Add( L"Downloads", L"MaxConnectingSources", &Downloads.MaxConnectingSources, 28, 1, 5, 50 );
	Add( L"Downloads", L"MaxFileSearches", &Downloads.MaxFileSearches, 2, 1, 0, 5 );
	Add( L"Downloads", L"MaxFileTransfers", &Downloads.MaxFileTransfers, 10, 1, 1, 250 );
	Add( L"Downloads", L"MaxFiles", &Downloads.MaxFiles, 20, 1, 1, 100 );
	Add( L"Downloads", L"MaxReviews", &Downloads.MaxReviews, 64, 1, 0, 256 );
	Add( L"Downloads", L"MaxTransfers", &Downloads.MaxTransfers, 100, 1, 1, 250 );
	Add( L"Downloads", L"Metadata", &Downloads.Metadata, true );
	Add( L"Downloads", L"MediaBuffer", &Downloads.MediaBuffer, 20*1000, 1000, 0, 180, L" s"  );
	Add( L"Downloads", L"MinSources", &Downloads.MinSources, 3, 1, 0, 6 );
	Add( L"Downloads", L"NeverDrop", &Downloads.NeverDrop, false );
	Add( L"Downloads", L"PushTimeout", &Downloads.PushTimeout, 45*1000, 1000, 5, 180, L" s" );
	Add( L"Downloads", L"QueueLimit", &Downloads.QueueLimit, 0, 1, 0, 20000 );
	Add( L"Downloads", L"RenameIfExists", &Downloads.RenameIfExists, false );
	Add( L"Downloads", L"RequestHTTP11", &Downloads.RequestHTTP11, true );
	Add( L"Downloads", L"RequestHash", &Downloads.RequestHash, true );
	Add( L"Downloads", L"RequestURLENC", &Downloads.RequestURLENC, true );
	Add( L"Downloads", L"RetryDelay", &Downloads.RetryDelay, 10*60*1000, 1000, 120, 60*60, L" s" );
	Add( L"Downloads", L"SaveInterval", &Downloads.SaveInterval, 60*1000, 1000, 1, 120, L" s" );
	Add( L"Downloads", L"SearchPeriod", &Downloads.SearchPeriod, 120*1000, 1000, 10, 4*60, L" s" );
	Add( L"Downloads", L"ShowGroups", &Downloads.ShowGroups, true );
	Add( L"Downloads", L"ShowMonitorURLs", &Downloads.ShowMonitorURLs, true );
	Add( L"Downloads", L"ShowPercent", &Downloads.ShowPercent, false );
	Add( L"Downloads", L"ShowSources", &Downloads.ShowSources, false );
	Add( L"Downloads", L"SimpleBar", &Downloads.SimpleBar, false );
	Add( L"Downloads", L"SortColumns", &Downloads.SortColumns, true );
	Add( L"Downloads", L"SortSources", &Downloads.SortSources, true );
	Add( L"Downloads", L"SourcesWanted", &Downloads.SourcesWanted, 500, 1, 50, 5000 );
	Add( L"Downloads", L"SparseThreshold", &Downloads.SparseThreshold, 8*Kilo, Kilo, 0, 256, L" MB" );
	Add( L"Downloads", L"StaggardStart", &Downloads.StaggardStart, false );
	Add( L"Downloads", L"StarveGiveUp", &Downloads.StarveGiveUp, 3, 1, 3, 120, L" h" );
	Add( L"Downloads", L"StarveTimeout", &Downloads.StarveTimeout, 45*60*1000, 60*1000, 45, 24*60, L" m" );
	Add( L"Downloads", L"TorrentPath", &Downloads.TorrentPath );
	Add( L"Downloads", L"VerifyED2K", &Downloads.VerifyED2K, true );
	Add( L"Downloads", L"VerifyFiles", &Downloads.VerifyFiles, true );
	Add( L"Downloads", L"VerifyTiger", &Downloads.VerifyTiger, true );
	Add( L"Downloads", L"VerifyTorrent", &Downloads.VerifyTorrent, true );
	Add( L"Downloads", L"WebHookEnable", &Downloads.WebHookEnable, false );
	Add( L"Downloads", L"WebHookExtensions", &Downloads.WebHookExtensions, L"|zip|7z|gz|rar|r0|tgz|ace|z|tar|arj|lzh|sit|hqx|fml|grs|mp3|iso|msi|exe|bin|" );

	Add( L"Uploads", L"AllowBackwards", &Uploads.AllowBackwards, true );
	Add( L"Uploads", L"AutoClear", &Uploads.AutoClear, false );
	Add( L"Uploads", L"BlockAgents", &Uploads.BlockAgents, L"|Mozilla|Foxy|Fake Shareaza|" );
	Add( L"Uploads", L"ClampdownFactor", &Uploads.ClampdownFactor, 20, 1, 0, 100, L"%" );
	Add( L"Uploads", L"ClampdownFloor", &Uploads.ClampdownFloor, 8*128, 128, 0, 4096, L" Kb/s" );
	Add( L"Uploads", L"ClearDelay", &Uploads.ClearDelay, 30*1000, 1000, 1, 1800, L" s" );
	Add( L"Uploads", L"FilterMask", &Uploads.FilterMask, 0xFFFFFFFD );
	Add( L"Uploads", L"FreeBandwidthFactor", &Uploads.FreeBandwidthFactor, 15, 1, 0, 100, L"%" );
	Add( L"Uploads", L"FreeBandwidthValue", &Uploads.FreeBandwidthValue, 20*128, 128, 0, 4096, L" Kb/s" );
	Add( L"Uploads", L"HubUnshare", &Uploads.HubUnshare, true );
	Add( L"Uploads", L"MaxPerHost", &Uploads.MaxPerHost, 2, 1, 1, 64 );
	Add( L"Uploads", L"QueuePollMax", &Uploads.QueuePollMax, 120*1000, 1000, 30, 180, L" s" );
	Add( L"Uploads", L"QueuePollMin", &Uploads.QueuePollMin, 45*1000, 1000, 0, 60, L" s" );
	Add( L"Uploads", L"RewardQueuePercentage", &Uploads.RewardQueuePercentage, 10, 1, 0, 99, L"%" );
	Add( L"Uploads", L"RotateChunkLimit", &Uploads.RotateChunkLimit, Mega, Kilo, 0, 10*Kilo, L" KB" );
	Add( L"Uploads", L"ShareHashset", &Uploads.ShareHashset, true );
	Add( L"Uploads", L"ShareMetadata", &Uploads.ShareMetadata, true );
	Add( L"Uploads", L"SharePartials", &Uploads.SharePartials, true );
	Add( L"Uploads", L"ShareTiger", &Uploads.ShareTiger, true );
	Add( L"Uploads", L"ThrottleMode", &Uploads.ThrottleMode, true );

	Add( L"Remote", L"Enable", &Remote.Enable, false );
	Add( L"Remote", L"Password", &Remote.Password );
	Add( L"Remote", L"Username", &Remote.Username );

	Add( L"Experimental", L"EnableDIPPSupport", &Experimental.EnableDIPPSupport, false );
	Add( L"Experimental", L"TestBTPartials", &Experimental.TestBTPartials, false );

	Add( L"WINE", L"MenuFix", &WINE.MenuFix, true );

	Add( L"IRC", L"Colors[0]", (uint32_t*)&IRC.Colors[0], (uint32_t)RGB(244,0,0) );
	Add( L"IRC", L"Colors[1]", (uint32_t*)&IRC.Colors[1], (uint32_t)RGB(0,0,0) );
	Add( L"IRC", L"Colors[2]", (uint32_t*)&IRC.Colors[2], (uint32_t)RGB(0,0,244) );
	Add( L"IRC", L"Colors[3]", (uint32_t*)&IRC.Colors[3], (uint32_t)RGB(200,100,120) );
	Add( L"IRC", L"Colors[4]", (uint32_t*)&IRC.Colors[4], (uint32_t)RGB(0,144,0) );
	Add( L"IRC", L"Colors[5]", (uint32_t*)&IRC.Colors[5], (uint32_t)RGB(244,0,0) );
	Add( L"IRC", L"Colors[6]", (uint32_t*)&IRC.Colors[6], (uint32_t)RGB(230,230,230) );
	Add( L"IRC", L"Colors[7]", (uint32_t*)&IRC.Colors[7], (uint32_t)RGB(0xF8,0xF8,0xF8) );
	Add( L"IRC", L"Colors[8]", (uint32_t*)&IRC.Colors[8], (uint32_t)RGB(0,0,0) );
	Add( L"IRC", L"Colors[9]", (uint32_t*)&IRC.Colors[9], (uint32_t)RGB(200,30,30) );
	Add( L"IRC", L"Colors[10]", (uint32_t*)&IRC.Colors[10], (uint32_t)RGB(200,130,230) );
	Add( L"IRC", L"Show", &IRC.Show, true );
	Add( L"IRC", L"FloodEnable", &IRC.FloodEnable, true );
	Add( L"IRC", L"Nick", &IRC.Nick );
	Add( L"IRC", L"Alternate", &IRC.Alternate );
	Add( L"IRC", L"ServerName", &IRC.ServerName, L"shareaza.p2pchat.net" );
	Add( L"IRC", L"ServerPort", &IRC.ServerPort, L"6667" );
	Add( L"IRC", L"FloodLimit", &IRC.FloodLimit, L"24" );
	Add( L"IRC", L"Timestamp", &IRC.Timestamp, true );
	Add( L"IRC", L"UserName", &IRC.UserName, L"razaIRC" );
	Add( L"IRC", L"RealName", &IRC.RealName, L"razaIRC" );
	Add( L"IRC", L"ScreenFont", &IRC.ScreenFont, NULL, false, setFont );

	// Load settings
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		Item* pItem = m_pItems.GetNext( pos );
		pItem->Load();
		std::wstring strPath;
		if ( *pItem->m_szSection )
			strPath = std::format( L"{}.{}", pItem->m_szSection, pItem->m_szName );
		else
			strPath = std::format( L"General.{}", pItem->m_szName );
		m_pSettingsTable.insert( CSettingsMap::value_type( strPath, pItem ) );
	}

	if ( Library.ScanMSI )
	{
		// Check if Windows installer library is present
		HINSTANCE hMSI = LoadLibrary( L"Msi.dll" );
		if ( ! hMSI )
			Library.ScanMSI = false;
		else
			FreeLibrary( hMSI );
	}

	// 程序只使用项目 AppData 目录作为唯一数据根目录（忽略注册表/历史路径设置）
	std::wstring strAppData = GetShareazaAppDataPath();
	CreateDirectory( strAppData.c_str(), NULL );
	CreateDirectory( ( strAppData + L"\\Data" ).c_str(), NULL );
	CreateDirectory( ( strAppData + L"\\Complete" ).c_str(), NULL );
	CreateDirectory( ( strAppData + L"\\Incomplete" ).c_str(), NULL );
	CreateDirectory( ( strAppData + L"\\Torrents" ).c_str(), NULL );
	CreateDirectory( ( strAppData + L"\\Collections" ).c_str(), NULL );

	General.Path = strAppData;
	General.UserPath = strAppData;
	Downloads.IncompletePath = strAppData + L"\\Incomplete";
	Downloads.CompletePath = strAppData + L"\\Complete";
	Downloads.TorrentPath = strAppData + L"\\Torrents";

	std::wstring sTorrent;
	GetFullPathName( BitTorrent.TorrentCreatorPath.c_str(), MAX_PATH, ( sTorrent.resize( (std::max)( size_t( MAX_PATH ), sTorrent.size() ) ), &sTorrent[0] ), NULL );
	sTorrent.resize( wcslen( sTorrent.c_str() ) );
	BitTorrent.TorrentCreatorPath = sTorrent;
	if ( BitTorrent.TorrentCreatorPath.empty() || ! PathFileExists( BitTorrent.TorrentCreatorPath.c_str() ) )
	{
		BitTorrent.TorrentCreatorPath = General.Path + L"\\TorrentWizard.exe";
	}
	if ( ! ( StartsWith( BitTorrent.DefaultTracker, _PT("http://") ) ||
			 StartsWith( BitTorrent.DefaultTracker, _PT("udp://") ) ) )
	{
		SetDefault( &BitTorrent.DefaultTracker );
	}

	Live.FirstRun = General.FirstRun;
	General.FirstRun = false;

	SmartUpgrade();

	//if ( General.Running )
	// TODO: Shareaza is restarted after a crash

	// Set current networks
	Gnutella1.EnableToday		= Gnutella1.EnableAlways;
	Gnutella2.EnableToday		= Gnutella2.EnableAlways;
	eDonkey.EnableToday			= eDonkey.EnableAlways;
	BitTorrent.EnableToday		= BitTorrent.EnableAlways;
	DC.EnableToday				= DC.EnableAlways;

	if ( General.Upgrade )
	{
		General.Upgrade = false;

		// Copy installer to complete folder
		std::wstring strInstaller = CRegistry::GetString( L"", L"Installer" );
		if ( PathFileExists( strInstaller.c_str() ) )
		{
			// Delete old Shareaza installers（原 CFileFind 枚举 → Win32 FindFirstFile）
			std::wstring strPattern = Downloads.CompletePath + L"\\" MOD_CLIENT_NAME_T L"_*.exe";
			WIN32_FIND_DATA wfd;
			HANDLE hFind = ::FindFirstFile( strPattern.c_str(), &wfd );
			if ( hFind != INVALID_HANDLE_VALUE )
			{
				do
				{
					if ( ! ( wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) )
					{
						std::wstring strPath = Downloads.CompletePath + L"\\" + wfd.cFileName;
						if ( _wcsicmp( strPath.c_str(), strInstaller.c_str() ) != 0 )	// Keep ourself
							DeleteFile( strPath.c_str() );
					}
				}
				while ( ::FindNextFile( hFind, &wfd ) );
				::FindClose( hFind );
			}

			std::wstring strNewPath = Downloads.CompletePath + L"\\" + PathFindFileName( strInstaller.c_str() );
			if ( _wcsicmp( strNewPath.c_str(), strInstaller.c_str() ) != 0 )	// Keep ourself
				CopyFile( strInstaller.c_str(), strNewPath.c_str(), FALSE );
		}
	}

	// Set interface
	Interface.LowResMode		= ! ( GetSystemMetrics( SM_CYSCREEN ) > 600 );
	if ( Live.FirstRun )
	{
		Search.AdvancedPanel = ! Interface.LowResMode;

		if ( IsDefault( &General.Language ) )
		{
			std::wstring strDefaultLanguage = CRegistry::GetString( NULL, L"DefaultLanguage" );
			if ( ! strDefaultLanguage.empty() )
			{
				General.Language = strDefaultLanguage;
				General.LanguageRTL = CRegistry::GetDword( NULL, L"DefaultLanguageRTL" ) != 0;
			}
		}
	}

	// Reset certain network variables if bandwidth is too low
	// Set ed2k and G1
	if ( GetOutgoingBandwidth() < 2 )
	{
		Gnutella1.EnableToday = Gnutella1.EnableAlways = false;
		eDonkey.EnableToday = eDonkey.EnableAlways = false;
		BitTorrent.EnableToday = BitTorrent.EnableAlways = false;
		DC.EnableToday = DC.EnableAlways = false;
	}
	// Set number of torrents
	BitTorrent.DownloadTorrents = min( BitTorrent.DownloadTorrents, ( GetOutgoingBandwidth() / 2u + 2u ) );

	// Enforce a few sensible values to avoid being banned/dropped/etc (in case of registry fiddling)
	Downloads.ConnectThrottle	= max( Downloads.ConnectThrottle, Connection.ConnectThrottle + 50u );

	// Make sure download/incomplete folders aren't the same
	if ( _wcsicmp( Downloads.IncompletePath.c_str(), Downloads.CompletePath.c_str() ) == 0 )
	{
		std::wstring strMessage;
		LoadString( strMessage, IDS_SETTINGS_FILEPATH_NOT_SAME );
		MsgBox( strMessage.c_str(), MB_ICONEXCLAMATION );
		// Downloads.IncompletePath = General.Path + _T("\\Incomplete");
	}

	// Temporary until G1 ultrapeer has been updated
	Gnutella1.ClientMode = MODE_LEAF;

	// UPnP will setup a random port, so we need to reset values after it sets Connection.InPort
	if ( Connection.RandomPort )
		Connection.InPort = 0;
	else if ( Connection.InPort == 0 )
		Connection.RandomPort = true;

#ifdef LAN_MODE
	Connection.IgnoreLocalIP = false;
	Gnutella1.EnableToday = Gnutella1.EnableAlways = false;
	Gnutella2.EnableToday = Gnutella2.EnableAlways = true;
	eDonkey.EnableToday = eDonkey.EnableAlways = false;
	BitTorrent.EnableToday = BitTorrent.EnableAlways = false;
	DC.EnableToday = DC.EnableAlways = false;
	Gnutella.MaxHits = 0;
#endif // LAN_MODE

	if ( Live.FirstRun )
		OnChangeConnectionSpeed();	// This helps if the QuickStart Wizard is skipped.
}

void CSettings::Save(BOOL bShutdown)
{
	General.Running = ! bShutdown;

	CRegistry::BeginBatch();
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		Item* pItem = m_pItems.GetNext( pos );
		pItem->Save();
	}
	CRegistry::EndBatch();
}

void CSettings::Normalize(LPVOID pSetting)
{
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		Item* pItem = m_pItems.GetNext( pos );
		if ( *pItem == pSetting )
		{
			pItem->Normalize();
			break;
		}
	}
}

bool CSettings::IsDefault(LPVOID pSetting) const
{
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		Item* pItem = m_pItems.GetNext( pos );
		if ( *pItem == pSetting )
		{
			return pItem->IsDefault();
		}
	}
	return false;
}

void CSettings::SetDefault(LPVOID pSetting)
{
	for ( POSITION pos = m_pItems.GetHeadPosition() ; pos ; )
	{
		Item* pItem = m_pItems.GetNext( pos );
		if ( *pItem == pSetting )
		{
			pItem->SetDefault();
			break;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CSettings smart upgrade

void CSettings::SmartUpgrade()
{
	// This function resets certain values when upgrading, depending on version.
	if ( General.SmartVersion > SMART_VERSION )
		General.SmartVersion = 1;

	if ( General.SmartVersion < SMART_VERSION )
	{
		Uploads.SharePartials = true;

		// 'SmartUpgrade' settings updates- change any settings that were mis-set in previous versions
		if ( General.SmartVersion < 20 )
		{
			Gnutella2.UdpOutResend			= 6000;
			Gnutella2.UdpOutExpire			= 26000;
			Library.TigerHeight				= 9;

			Downloads.AutoExpand			= false;

			Uploads.MaxPerHost				= 2;
			Uploads.ShareTiger				= true;

			Library.PrivateTypes.erase( L"nfo" );

			// Remove dots
			string_set tmp;
			for ( string_set::const_iterator i = Library.SafeExecute.begin() ;
				i != Library.SafeExecute.end(); ++i )
			{
				tmp.insert( ( (*i)[  0  ] == L'.' ) ? (*i).substr(  1  ) : (*i) );
			}
			Library.SafeExecute = tmp;
		}

		if ( General.SmartVersion < 21 )
		{
			Library.ThumbSize				= 128;
			Library.SourceExpire			= 86400;

			Gnutella1.TranslateTTL			= 2;
		}

		if ( General.SmartVersion < 24 )
		{
			General.CloseMode				= 0;

			Connection.TimeoutConnect		= 16000;
			Connection.TimeoutHandshake		= 45000;

			Downloads.RetryDelay			= 10*60000;

			Uploads.FilterMask				= 0xFFFFFFFD;
		}

		if ( General.SmartVersion < 25 )
		{
			Connection.TimeoutTraffic		= 140000;

			Gnutella2.NumPeers				= 6;
		}

		if ( General.SmartVersion < 28 )
		{
			BitTorrent.Endgame		= true;		// Endgame on
		}

		if ( General.SmartVersion < 29 )
		{
			Downloads.MinSources	= 1;		// Lower Max value- should reset it in case

			Gnutella2.RequeryDelay	= 4*3600;	// Longer delay between sending same search to G2 hub
		}

		if ( General.SmartVersion < 30 )
		{
			BitTorrent.RequestSize	= 16384;	// Other BT clients have changed this value (undocumented)
		}

		if ( General.SmartVersion < 31 )
		{
			Downloads.SearchPeriod			= 120000;

			Gnutella1.MaximumTTL			= 10;

			Gnutella2.QueryGlobalThrottle	= 125;

			Uploads.QueuePollMin	= 45000;	// Lower values for re-ask times- a dynamic multiplier
			Uploads.QueuePollMax	= 120000;	//  Is now applied based on Q# (from 1x to 5x)
			eDonkey.PacketThrottle	= 500;		// Second throttle added for finer control
		}

		if ( General.SmartVersion < 32 )
		{
			theApp.WriteProfileString( L"Interface", L"SchemaColumns.audio", L"(EMPTY)" );
		}

		if ( General.SmartVersion < 34 )
			BitTorrent.LinkPing				= 120 * 1000;

		if ( General.SmartVersion < 35 )
		{
			Gnutella1.QuerySearchUTF8 = true;
			Gnutella1.QueryHitUTF8 = true;
		}

		if ( General.SmartVersion < 36 )
		{
			//Library.VirtualFiles	= true;		// Virtual files (stripping) on
			Library.VirtualFiles = false;
		}

		if ( General.SmartVersion < 37 )
		{
			Downloads.RequestHash = true;
			Gnutella.SpecifyProtocol = true;
			Search.FilterMask = Search.FilterMask | 0x140; // Turn on DRM and Suspicious filters
		}

		if ( General.SmartVersion < 39 )
		{
			General.RatesInBytes = true;
		}

		if ( General.SmartVersion < 40 )
		{
			eDonkey.ForceHighID = true;
			eDonkey.FastConnect = false;
		}

		if ( General.SmartVersion < 41 )
		{
			eDonkey.ExtendedRequest = 2;
		}

		if ( General.SmartVersion < 42 )
		{
			Gnutella2.NumHubs = 2;
			General.ItWasLimited = true;
		}

		if ( General.SmartVersion < 44 )
		{
			BitTorrent.AutoSeed = true;
		}

		if ( General.SmartVersion < 45 )
		{
			Library.PrivateTypes.erase( L"dat" );

			// FlashGet
			if ( ! IsIn( Library.PrivateTypes, L"jc!" ) )
				Library.PrivateTypes.insert( L"jc!" );
			// FlashGet torrent
			if ( ! IsIn( Library.PrivateTypes, L"fb!" ) )
				Library.PrivateTypes.insert( L"fb!" );
			// BitComet
			if ( ! IsIn( Library.PrivateTypes, L"bc!" ) )
				Library.PrivateTypes.insert( L"bc!" );
		}

		if ( General.SmartVersion < 46 )
		{
			// ReGet
			if ( ! IsIn( Library.PrivateTypes, L"reget" ) )
				Library.PrivateTypes.insert( L"reget" );
		}

		if ( General.SmartVersion < 47 )
		{
			// Changed from minutes to seconds
			Gnutella1.QueryThrottle = 30u;

			Gnutella.MaxResults = 150;
		}

		if ( General.SmartVersion < 49 )
		{
			eDonkey.SendPortServer = false;
		}

		if ( General.SmartVersion < 51 )
		{
			Library.HashWindow = true;
			Gnutella1.PingRate = 30000u;
		}

		if ( General.SmartVersion < 52 )
		{
			WINE.MenuFix = true;
			OnChangeConnectionSpeed();
		}

		if ( General.SmartVersion < 53 )
		{
			Gnutella1.NumLeafs = 50;
			if ( ! IsIn( Library.SafeExecute, L"co" ) )
				Library.SafeExecute.insert( L"co" );
			if ( ! IsIn( Library.SafeExecute, L"collection" ) )
				Library.SafeExecute.insert( L"collection" );
			if ( ! IsIn( Library.SafeExecute, L"lit" ) )
				Library.SafeExecute.insert( L"lit" );
		}

		if ( General.SmartVersion < 54 )
		{
			// uTorrent
			if ( ! IsIn( Library.PrivateTypes, L"!ut" ) )
				Library.PrivateTypes.insert( L"!ut" );
		}

		if ( General.SmartVersion < 57 )
		{
			// Delete old values
			CRegistry::DeleteValue( L"Toolbars", L"CRemoteWnd" );
		}

		if ( General.SmartVersion < 58 )
		{
			eDonkey.LargeFileSupport = true;
		}

		if ( General.SmartVersion < 59 )
		{
			Fonts.DefaultFont.clear();
			Fonts.SystemLogFont.clear();
			Fonts.FontSize = 11;
		}

		if ( General.SmartVersion < 60 )
		{
			SetDefault( &eDonkey.ServerListURL );
		}

		if ( General.SmartVersion < 61 )
		{
			// DownThemAll for Firefox
			if ( ! IsIn( Library.PrivateTypes, L"dtapart" ) )
				Library.PrivateTypes.insert( L"dtapart" );
			// KeePass database
			if ( ! IsIn( Library.PrivateTypes, L"kdbx" ) )
				Library.PrivateTypes.insert( L"kdbx" );
			// Windows PowerShell script
			if ( ! IsIn( Library.PrivateTypes, L"ps1" ) )
				Library.PrivateTypes.insert( L"ps1" );
			if ( ! IsIn( Library.PrivateTypes, L"ps1xml" ) )
				Library.PrivateTypes.insert( L"ps1xml" );
			if ( ! IsIn( Library.PrivateTypes, L"ps2" ) )
				Library.PrivateTypes.insert( L"ps2" );
			if ( ! IsIn( Library.PrivateTypes, L"ps2xml" ) )
				Library.PrivateTypes.insert( L"ps2xml" );
			if ( ! IsIn( Library.PrivateTypes, L"psc1" ) )
				Library.PrivateTypes.insert( L"psc1" );
			if ( ! IsIn( Library.PrivateTypes, L"psc2" ) )
				Library.PrivateTypes.insert( L"psc2" );
			// Windows Script
			if ( ! IsIn( Library.PrivateTypes, L"ws" ) )
				Library.PrivateTypes.insert( L"ws" );
			if ( ! IsIn( Library.PrivateTypes, L"wsf" ) )
				Library.PrivateTypes.insert( L"wsf" );
			if ( ! IsIn( Library.PrivateTypes, L"wsc" ) )
				Library.PrivateTypes.insert( L"wsc" );
			if ( ! IsIn( Library.PrivateTypes, L"wsh" ) )
				Library.PrivateTypes.insert( L"wsh" );
			// Windows Explorer command file
			if ( ! IsIn( Library.PrivateTypes, L"scf" ) )
				Library.PrivateTypes.insert( L"scf" );
			// VBScript
			if ( ! IsIn( Library.PrivateTypes, L"vb" ) )
				Library.PrivateTypes.insert( L"vb" );
			if ( ! IsIn( Library.PrivateTypes, L"vbs" ) )
				Library.PrivateTypes.insert( L"vbs" );
			if ( ! IsIn( Library.PrivateTypes, L"vbe" ) )
				Library.PrivateTypes.insert( L"vbe" );
			// JavaScript
			if ( ! IsIn( Library.PrivateTypes, L"js" ) )
				Library.PrivateTypes.insert( L"js" );
			if ( ! IsIn( Library.PrivateTypes, L"jse" ) )
				Library.PrivateTypes.insert( L"jse" );
			// HTML application
			if ( ! IsIn( Library.PrivateTypes, L"hta" ) )
				Library.PrivateTypes.insert( L"hta" );
			// Windows screen saver
			if ( ! IsIn( Library.PrivateTypes, L"scr" ) )
				Library.PrivateTypes.insert( L"scr" );
			// ClickOnce application
			if ( ! IsIn( Library.PrivateTypes, L"application" ) )
				Library.PrivateTypes.insert( L"application" );
		}
	}

	General.SmartVersion = SMART_VERSION;
}

void CSettings::OnChangeConnectionSpeed()
{
	bool bLimited = theApp.m_bLimitedConnections && !General.IgnoreXPsp2;

	if ( Connection.InSpeed <= 80 )
	{	// NT Modem users / Win9x Modem users
		Downloads.MaxFiles				= 8;
		Downloads.MaxTransfers			= 24;
		Downloads.MaxFileTransfers		= 4;
		Downloads.MaxConnectingSources	= 16;
		Downloads.MaxFileSearches		= 0;
		Downloads.SourcesWanted			= 200;	// Don't bother requesting so many sources
		Search.GeneralThrottle			= 300;	// Slow searches a little so we don't get flooded

		Gnutella2.NumLeafs				= 50;
		BitTorrent.DownloadTorrents		= 1;	// Best not to try too many torrents
	}
	else if ( Connection.InSpeed <= 256 )
	{	// IDSN, Dual modems, etc
		Downloads.MaxFiles				= 14;
		Downloads.MaxTransfers			= 32;
		Downloads.MaxFileTransfers		= 6;
		Downloads.MaxConnectingSources	= 20;
		Downloads.MaxFileSearches		= 1;
		Downloads.SourcesWanted			= 500;
		Search.GeneralThrottle			= 250;	// Slow searches a little so we don't get flooded

		Gnutella2.NumLeafs				= 200;
		BitTorrent.DownloadTorrents		= 3;
	}
	else if ( Connection.InSpeed <= 768 )
	{	// Slower broadband
		Downloads.MaxFiles				= 20;
		Downloads.MaxTransfers			= 64;
		Downloads.MaxFileTransfers		= 8;
		Downloads.MaxConnectingSources	= 24;
		Downloads.MaxFileSearches		= 1;
		Downloads.SourcesWanted			= 500;
		Search.GeneralThrottle			= 250;

		Gnutella2.NumLeafs				= 300;
		BitTorrent.DownloadTorrents		= 3;
	}
	else if ( Connection.InSpeed <= 2500 || bLimited )
	{	// Fast broadband
		Downloads.MaxFiles				= 26;
		Downloads.MaxTransfers			= 100;
		Downloads.MaxFileTransfers		= 10;
		Downloads.MaxConnectingSources	= 28;
		Downloads.MaxFileSearches		= 2;
		Downloads.SourcesWanted			= 500;
		Search.GeneralThrottle			= 200;

		Gnutella2.NumLeafs				= 300;
		BitTorrent.DownloadTorrents		= 4;
	}
	else if ( Connection.InSpeed <= 5000 )
	{	// Very high capacity connection
		Downloads.MaxFiles				= 32;
		Downloads.MaxTransfers			= 200;
		Downloads.MaxFileTransfers		= 32;
		Downloads.MaxConnectingSources	= 32;
		Downloads.MaxFileSearches		= 3;
		Downloads.SourcesWanted			= 500;
		Search.GeneralThrottle			= 200;

		Gnutella2.NumLeafs				= 400;	// Can probably support more leaves
		BitTorrent.DownloadTorrents		= 5;	// Should be able to handle several torrents
	}
	else
	{
		Downloads.MaxFiles				= 50;
		Downloads.MaxTransfers			= 250;
		Downloads.MaxFileTransfers		= 40;
		Downloads.MaxConnectingSources	= 40;
		Downloads.MaxFileSearches		= 5;
		Downloads.SourcesWanted			= 500;
		Search.GeneralThrottle			= 200;

		if ( Connection.InSpeed <= 10000 )
		{
			Gnutella2.NumLeafs			= 450;	// Can probably support more leaves
			BitTorrent.DownloadTorrents	= 7;	// Should be able to handle several torrents
		}
		else
		{
			Gnutella2.NumLeafs			= 500;	// Can probably support more leaves
			BitTorrent.DownloadTorrents	= 10;	// Should be able to handle several torrents
		}
	}

	if( bLimited )
	{	// Window XP Service Pack 2
		Connection.ConnectThrottle		= max( Connection.ConnectThrottle, 250ul );
		Downloads.ConnectThrottle		= max( Downloads.ConnectThrottle, 800ul );
		Gnutella.ConnectFactor			= min( Gnutella.ConnectFactor, 3ul );
		Connection.SlowConnect			= true;
		Connection.RequireForTransfers	= true;
		Downloads.MaxConnectingSources	= 8;
		Gnutella1.EnableAlways			= false;
		Gnutella1.EnableToday			= false;

		General.ItWasLimited			= true;
	}
	else if( General.ItWasLimited )	// We change the settings back if the user path the half-open connection limit
	{
		SetDefault( &Connection.ConnectThrottle );
		SetDefault( &Downloads.ConnectThrottle );
		SetDefault( &Gnutella.ConnectFactor );
		SetDefault( &Connection.SlowConnect );

		General.ItWasLimited			= false;
	}
}

//////////////////////////////////////////////////////////////////////
// CSettings startup

BOOL CSettings::CheckStartup()
{
	return ! CRegistry::GetString( NULL, CLIENT_NAME_T, L"",
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Run" ).empty();
}

void CSettings::SetStartup(BOOL bStartup)
{
	if ( bStartup )
	{
		std::wstring strCommand;
		strCommand = std::format( L"\"{}\" -tray",  theApp.m_strBinaryPath.c_str()  );
		CRegistry::SetString( NULL, CLIENT_NAME_T, strCommand.c_str(),
			L"Software\\Microsoft\\Windows\\CurrentVersion\\Run" );
	}
	else
	{
		CRegistry::DeleteValue( NULL, CLIENT_NAME_T,
			L"Software\\Microsoft\\Windows\\CurrentVersion\\Run" );
	}
}

void CSettings::ClearSearches()
{
	for ( int32_t i = 0; ; i++ )
	{
		std::wstring strEntry;
		strEntry = std::format( L"Search.{:02}",  i + 1  );
		std::wstring strValue( theApp.GetProfileString( L"Search", strEntry.c_str() ) );
		if ( strValue.empty() )
			break;
		theApp.WriteProfileString( L"Search", strEntry.c_str(), NULL );
	}
}

//////////////////////////////////////////////////////////////////////
// CSettings speed
//
//	Returns a nicely formatted string displaying a given transfer speed

const std::wstring CSettings::SmartSpeed(QWORD nVolume, int32_t nVolumeUnits, bool bTruncate) const
{
	std::wstring strVolume;
	std::wstring strUnit( L"b/s" );
	int32_t nUnits = bits;

	// Convert to bits or bytes
	nVolume *= nVolumeUnits;
	if ( General.RatesInBytes )
	{
		strUnit = L"B/s";
		nVolume /= Bytes;
		nUnits = Bytes;
	}

	switch ( General.RatesUnit )
	{
	// smart units
	case 0:
		return SmartVolume( nVolume, nUnits, bTruncate ) + L"/s";

	// bits - Bytes
	case 1:
		strVolume = std::format( L"{} {}",  nVolume,  strUnit.c_str()  );
		break;

	// Kilobits - KiloBytes
	case 2:
		strVolume = std::format( L"{:.2f} K{}",  nVolume / fKilo,  strUnit.c_str()  );
		break;

	// Megabits - MegaBytes
	case 3:
		strVolume = std::format( L"{:.2f} M{}",  nVolume / fMega,  strUnit.c_str()  );
		break;

	default:
		TRACE( L"Unknown RatesUnit - %i", General.RatesUnit );
		break;
	}

	// Add Unicode RTL marker if required
	return Settings.General.LanguageRTL ? L"\x200E" + strVolume : strVolume;
}

//////////////////////////////////////////////////////////////////////
// CSettings volume
//
//	Returns a nicely formatted string displaying a given volume

const std::wstring CSettings::SmartVolume(QWORD nVolume, int32_t nVolumeUnits, bool bTruncate) const
{
	const wchar_t* szUnit = ( ! General.RatesInBytes && nVolumeUnits == bits ) ? L"b" : L"B";
	std::wstring strVolume;
	auto FormatVolume = [ bTruncate, szUnit ]( wchar_t chPrefix, double fValue ) -> std::wstring
	{
		if ( bTruncate )
			return std::format( L"{:.0f} {}{}", fValue, chPrefix, szUnit );
		return std::format( L"{:.2f} {}{}", fValue, chPrefix, szUnit );
	};

	switch ( nVolumeUnits )
	{
	// nVolume is in bits - Bytes
	case bits:
	case Bytes:
		if ( nVolume < Kilo )						// bits - Bytes
		{
			strVolume = std::format( L"{} {}",  nVolume,  szUnit  );
			break;
		}
		else if ( nVolume < 10 * Kilo )				// 10 Kilobits - KiloBytes
		{
			strVolume = FormatVolume( L'K', (double)nVolume / fKilo );
			break;
		}

		// Convert to KiloBytes and drop through to next case
		nVolume /= Kilo;

	// nVolume is in Kilobits - Kilobytes
	case Kilobits:
	case KiloBytes:
		if ( nVolume < Kilo )			// Kilo
		{
			strVolume = std::format( L"{} K{}",  nVolume,  szUnit  );
		}
		else if ( nVolume < Mega )		// Mega
		{
			strVolume = FormatVolume( L'M', (double)nVolume / fKilo );
		}
		else
		{
			if ( nVolume < Giga )		// Giga
				strVolume = FormatVolume( L'G', (double)nVolume / fMega );
			else if ( nVolume < Tera )	// Tera
				strVolume = FormatVolume( L'T', (double)nVolume / fGiga );
			else if ( nVolume < Peta )	// Peta
				strVolume = FormatVolume( L'P', (double)nVolume / fTera );
			else						// Exa
				strVolume = FormatVolume( L'E', (double)nVolume / fPeta );
		}
	}

	// Add Unicode RTL marker if required
	return Settings.General.LanguageRTL ? L"\x200E" + strVolume : strVolume;
}

QWORD CSettings::ParseVolume(const std::wstring& strVolume, int32_t nReturnUnits) const
{
	double val = 0;
	std::wstring strSize( strVolume );

	// Skip Unicode RTL marker if it's present
	if ( strSize.substr( 0,  1  ) == L"\x200E" ) strSize = strSize.substr( (std::min)( size_t(  1  ), strSize.size() ) );

	// Return early if there is no number in the string
	if ( _stscanf( strSize.c_str(), L"%lf", &val ) != 1 ) return 0ul;

	// Return early if the number is negative
	if ( val < 0 ) return 0ul;

	if ( wcsstr( strSize.c_str(), L"B" ) )
		// Convert to bits if Bytes were passed in
		val *= 8.0f;
	else if ( !wcsstr( strSize.c_str(), L"b" ) )
		// If bits or Bytes are not indicated return 0
		return 0ul;

	// Work out what units are represented in the string
	if ( wcsstr( strSize.c_str(), L"K" ) || wcsstr( strSize.c_str(), L"k" ) )		// Kilo
		val *= fKilo;
	else if ( wcsstr( strSize.c_str(), L"M" ) || wcsstr( strSize.c_str(), L"m" ) )	// Mega
		val *= fMega;
	else if ( wcsstr( strSize.c_str(), L"G" ) || wcsstr( strSize.c_str(), L"g" ) )	// Giga
		val *= fGiga;
	else if ( wcsstr( strSize.c_str(), L"T" ) || wcsstr( strSize.c_str(), L"t" ) )	// Tera
		val *= fTera;
	else if ( wcsstr( strSize.c_str(), L"P" ) || wcsstr( strSize.c_str(), L"p" ) )	// Peta
		val *= fPeta;
	else if ( wcsstr( strSize.c_str(), L"E" ) || wcsstr( strSize.c_str(), L"e" ) )	// Exa
		val *= fExa;

	// Convert to required Units
	val /= nReturnUnits;

	// Convert double to DWORD and return
	return static_cast< QWORD >( val );
}

//////////////////////////////////////////////////////////////////////
// CSettings::CheckBandwidth

uint32_t CSettings::GetOutgoingBandwidth() const
{	// This returns the available (Affected by limit) outgoing bandwidth in KB/s
	if ( Settings.Bandwidth.Uploads == 0 )
		return ( Settings.Connection.OutSpeed / 8 );

	return ( min( ( Settings.Connection.OutSpeed / 8 ), ( Settings.Bandwidth.Uploads / Kilo ) ) );
}

//////////////////////////////////////////////////////////////////////
// CSettings::Item construction and operations

void CSettings::Item::Load()
{
	if ( m_pBool )
	{
		assert( ! m_pDword && ! m_pFloat && ! m_pString && ! m_pSet );
		assert( m_nScale == 1 && m_nMin == 0 && m_nMax == 1 );
		*m_pBool = CRegistry::GetBool( m_szSection, m_szName, m_BoolDefault );
	}
	else if ( m_pDword )
	{
		assert( ! m_pFloat && ! m_pString && ! m_pSet );
		assert( ( m_nScale == 0 && m_nMin == 0 && m_nMax == 0 ) \
			|| ( m_nScale && m_nMin < m_nMax ) );
		*m_pDword = CRegistry::GetDword( m_szSection, m_szName, m_DwordDefault );
		if ( ! Settings.General.UnlimitedSettings && m_nScale && m_nMin < m_nMax )
		{
			assert( ( m_DwordDefault >= m_nMin * m_nScale ) \
				&& ( m_DwordDefault <= m_nMax * m_nScale ) );
			*m_pDword = max( min( *m_pDword, m_nMax * m_nScale ), m_nMin * m_nScale );
		}
	}
	else if ( m_pFloat )
	{
		assert( ! m_pString && ! m_pSet );
		assert( m_nScale == 0 && m_nMin == 0 && m_nMax == 0 );
		*m_pFloat = CRegistry::GetFloat( m_szSection, m_szName, m_FloatDefault );
	}
	else if ( m_pString )
	{
		assert( ! m_pSet );
		assert( m_nScale == 0 && m_nMin == 0 && m_nMax == 0 );
		*m_pString = CRegistry::GetString( m_szSection, m_szName, m_StringDefault );
	}
	else
	{
		assert( m_pSet );
		assert( m_nScale == 0 && m_nMin == 0 && m_nMax == 0 );
		std::wstring tmp( CRegistry::GetString( m_szSection, m_szName ) );
		LoadSet( m_pSet, tmp.empty() ? m_StringDefault : tmp.c_str() );
	}
}

void CSettings::Item::Save() const
{
	if ( m_pBool )
	{
		CRegistry::SetBool( m_szSection, m_szName, *m_pBool );
	}
	else if ( m_pDword )
	{
		CRegistry::SetDword( m_szSection, m_szName, *m_pDword );
	}
	else if ( m_pFloat )
	{
		CRegistry::SetFloat( m_szSection, m_szName, *m_pFloat );
	}
	else if ( m_pString )
	{
		CRegistry::SetString( m_szSection, m_szName, m_pString->c_str() );
	}
	else
	{
		CRegistry::SetString( m_szSection, m_szName, SaveSet( m_pSet ).c_str() );
	}
}

void CSettings::LoadSet(string_set* pSet, const wchar_t* pszString)
{
	pSet->clear();
	for( const wchar_t* start = pszString; start && *start; start++ )
	{
		const wchar_t* c = _tcschr( start, L'|' );
		int32_t len = c ? (int32_t) ( c - start ) : (int32_t) _tcslen( start );
		if ( len > 0 )
		{
			std::wstring tmp;
			tmp.append( start, start + len );
			pSet->insert( tmp );
		}
		if ( ! c )
			break;
		start = c;
	}
}

std::wstring CSettings::SaveSet(const string_set* pSet)
{
	if ( pSet->begin() == pSet->end() )
		return std::wstring();

	std::wstring tmp( L"|" );
	for( string_set::const_iterator i = pSet->begin(); i != pSet->end(); ++i )
	{
		tmp += *i;
		tmp += L'|';
	}
	return tmp;
}

void CSettings::Item::Normalize()
{
	if ( ! Settings.General.UnlimitedSettings && m_pDword && m_nScale && m_nMin < m_nMax )
	{
		*m_pDword = max( min( *m_pDword, m_nMax * m_nScale ), m_nMin * m_nScale );
	}
}

bool CSettings::Item::IsDefault() const
{
	if ( m_pDword )
		return ( m_DwordDefault == *m_pDword );
	else if ( m_pBool )
		return ( m_BoolDefault == *m_pBool );
	else if ( m_pFloat )
		return ( m_FloatDefault == *m_pFloat );
	else if ( m_pString )
		return ( m_StringDefault == *m_pString );
	else
		return ( _wcsicmp( SaveSet( m_pSet ).c_str(), m_StringDefault ) == 0 );
}

void CSettings::Item::SetDefault()
{
	if ( m_pDword )
		*m_pDword = m_DwordDefault;
	else if ( m_pBool )
		*m_pBool = m_BoolDefault;
	else if ( m_pFloat )
		*m_pFloat = m_FloatDefault;
	else if ( m_pString )
		*m_pString = m_StringDefault;
	else
		LoadSet( m_pSet, m_StringDefault );
}
