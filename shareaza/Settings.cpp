#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "Registry.h"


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
	Live.AutoClose			= false;
	Live.BandwidthScale		= 100;
}

void CSettings::Load()
{
	// Add all settings
	Add( L"", L"DebugBTSources", &General.DebugBTSources, false );
	Add( L"", L"HashIntegrity", &General.HashIntegrity, true );
	Add( L"", L"ItWasLimited", &General.ItWasLimited, false, true );
	Add( L"", L"MinTransfersRest", &General.MinTransfersRest, 50, 1, 1, 100, L" ms" );
	Add( L"", L"Path", &General.Path );
	Add( L"General", L"UserPath", &General.UserPath );
	Add( L"", L"UnlimitedSettings", &General.UnlimitedSettings, false );

	Add( L"Settings", L"IgnoreXPsp2", &General.IgnoreXPsp2, false );
	Add( L"Settings", L"Language", &General.Language, L"en" );


	Add( L"Library", L"CreateGhosts", &Library.CreateGhosts, true );
	Add( L"Library", L"GhostLimit", &Library.GhostLimit, 1000, 1, 0, 100000, L" files" );
	Add( L"Library", L"HighPriorityHash", &Library.HighPriorityHash, false );
	Add( L"Library", L"HighPriorityHashing", &Library.HighPriorityHashing, 20, 1, 1, 100, L" MB/s" );
	Add( L"Library", L"HistoryDays", &Library.HistoryDays, 3, 1, 0, 365, L" days" );
	Add( L"Library", L"HistoryTotal", &Library.HistoryTotal, 32, 1, 0, 100, L" files" );
	Add( L"Library", L"LowPriorityHashing", &Library.LowPriorityHashing, 2, 1, 1, 100, L" MB/s" );
	Add( L"Library", L"MarkFileAsDownload", &Library.MarkFileAsDownload, true );
	Add( L"Library", L"PrivateTypes", &Library.PrivateTypes, L"|dtapart|kdbx|ps1|ps1xml|ps2|ps2xml|psc1|psc2|ws|wsf|wsc|wsh|scf|vb|vbs|vbe|js|jse|hta|scr|application|jc!|fb!|bc!|!ut|dbx|part|partial|crdownload|pst|reget|getright|pif|lnk|sd|url|wab|infodb|racestats|chk|tmp|temp|ini|inf|log|old|manifest|met|bak|$$$|---|~~~|###|__incomplete___|" );
	Add( L"Library", L"QueryRouteSize", &Library.QueryRouteSize, 20, 1, 8, 24 );
	Add( L"Library", L"SafeExecute", &Library.SafeExecute, L"" );
	Add( L"Library", L"ScanAPE", &Library.ScanAPE, true );
	Add( L"Library", L"ScanASF", &Library.ScanASF, true );
	Add( L"Library", L"ScanAVI", &Library.ScanAVI, true );
	Add( L"Library", L"ScanCHM", &Library.ScanCHM, true );
	Add( L"Library", L"ScanEXE", &Library.ScanEXE, true );
	Add( L"Library", L"ScanFLV", &Library.ScanFLV, true );
	Add( L"Library", L"ScanMP3", &Library.ScanMP3, true );
	Add( L"Library", L"ScanMPEG", &Library.ScanMPEG, true );
	Add( L"Library", L"ScanMSI", &Library.ScanMSI, true );
	Add( L"Library", L"ScanOGG", &Library.ScanOGG, true );
	Add( L"Library", L"ScanPDF", &Library.ScanPDF, true );
	Add( L"Library", L"SourceExpire", &Library.SourceExpire, 24*60*60, 60, 60, 7*24*60*60, L" m" );
	Add( L"Library", L"SourceMesh", &Library.SourceMesh, true );
	Add( L"Library", L"TigerHeight", &Library.TigerHeight, 9, 1, 1, 64 );
	Add( L"Library", L"UseCustomFolders", &Library.UseCustomFolders, true );
	Add( L"Library", L"UseFolderGUID", &Library.UseFolderGUID, true );
	Add( L"Library", L"VirtualFiles", &Library.VirtualFiles, false );
	Add( L"Library", L"WatchFolders", &Library.WatchFolders, true );
	Add( L"Library", L"WatchFoldersTimeout", &Library.WatchFoldersTimeout, 5, 1, 1, 60, L" s" );

	Add( L"Search", L"AdultFilter", &Search.AdultFilter, false );
	Add( L"Search", L"ExpandMatches", &Search.ExpandMatches, false );
	Add( L"Search", L"FilterMask", &Search.FilterMask, 0x168 );
	Add( L"Search", L"LowestPriorityThrottle", &Search.LowestPriorityThrottle, 30000, 1000, 1, 120, L" s" );
	Add( L"Search", L"MediumPriorityThrottle", &Search.MediumPriorityThrottle, 800, 1, 100, 5000, L" ms" );
	Add( L"Search", L"GeneralThrottle", &Search.GeneralThrottle, 200, 1, 200, 1000, L" ms" );
	Add( L"Search", L"SchemaTypes", &Search.SchemaTypes, true );
	Add( L"Search", L"SpamFilterThreshold", &Search.SpamFilterThreshold, 20, 1, 0, 100, L"%" );


	Add( L"Connection", L"ConnectThrottle", &Connection.ConnectThrottle, 250, 1, 0, 5000, L" ms" );
	Add( L"Connection", L"DeleteUPnPPorts", &Connection.DeleteUPnPPorts, true );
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
	Add( L"Connection", L"SlowConnect", &Connection.SlowConnect, false );
	Add( L"Connection", L"TimeoutConnect", &Connection.TimeoutConnect, 16*1000, 1000, 1, 2*60, L" s" );
	Add( L"Connection", L"TimeoutHandshake", &Connection.TimeoutHandshake, 45*1000, 1000, 1, 5*60, L" s" );
	Add( L"Connection", L"TimeoutTraffic", &Connection.TimeoutTraffic, 140*1000, 1000, 10, 60*60, L" s" );
	Add( L"Connection", L"UPnPRefreshTime", &Connection.UPnPRefreshTime, 30*60*1000, 60*1000, 5, 24*60, L" m" );
	Add( L"Connection", L"UPnPTimeout", &Connection.UPnPTimeout, 5*1000, 1, 0, 60*1000, L" ms" );
	Add( L"Connection", L"ZLibCompressionLevel", &Connection.ZLibCompressionLevel, 9, 1, 0, 9, L" level" ); 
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
	Add( L"Gnutella2", L"RequeryDelay", &Gnutella2.RequeryDelay, 4*60*60, 60*60, 1, 24, L" h" );
	Add( L"Gnutella2", L"UdpBuffers", &Gnutella2.UdpBuffers, 512, 1, 16, 2048 );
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
	Add( L"eDonkey", L"LargeFileSupport", &eDonkey.LargeFileSupport, true );
	Add( L"eDonkey", L"LearnNewServers", &eDonkey.LearnNewServers, false );
	Add( L"eDonkey", L"LearnNewServersClient", &eDonkey.LearnNewServersClient, false );
	Add( L"eDonkey", L"MagnetSearch", &eDonkey.MagnetSearch, true );
	Add( L"eDonkey", L"MaxLinks", &eDonkey.MaxLinks, 200, 1, 1, 2048 );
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
	Add( L"eDonkey", L"ServerWalk", &eDonkey.ServerWalk, true );
	Add( L"eDonkey", L"SourceThrottle", &eDonkey.SourceThrottle, 1000, 1, 250, 5000, L" ms" );
	Add( L"eDonkey", L"StatsServerThrottle", &eDonkey.StatsServerThrottle, 4*60*60, 60, 1, 7*24*60, L" m" );
	Add( L"eDonkey", L"AutoDiscovery", &eDonkey.AutoDiscovery, true );

	Add( L"DC", L"DequeueTime", &DC.DequeueTime, 5*60*1000, 1000, 2*60, 60*60, L" s" );
	Add( L"DC", L"EnableAlways", &DC.EnableAlways, false );
	Add( L"DC", L"NumServers", &DC.NumServers, 1, 1, 0, 5 );
	Add( L"DC", L"QueryThrottle", &DC.QueryThrottle, 2*60, 1, 30, 60*60, L" s" );
	Add( L"DC", L"ReAskTime", &DC.ReAskTime, 60*1000, 1000, 30, 60*60, L" s" );
	Add( L"DC", L"AutoDiscovery", &DC.AutoDiscovery, true );

	Add( L"BitTorrent", L"AutoSeed", &BitTorrent.AutoSeed, true );
	Add( L"BitTorrent", L"BandwidthPercentage", &BitTorrent.BandwidthPercentage, 80, 1, 50, 95, L" %" );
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
	Add( L"BitTorrent", L"TrackerKey", &BitTorrent.TrackerKey, true );
	Add( L"BitTorrent", L"UploadCount", &BitTorrent.UploadCount, 4, 1, 2, 16 );
	Add( L"BitTorrent", L"UtPexPeriod", &BitTorrent.UtPexPeriod, 60*1000, 1000, 10, 60*10, L" s" );

	Add( L"Downloads", L"AllowBackwards", &Downloads.AllowBackwards, true );
	Add( L"Downloads", L"AllowFirstAttempt", &Downloads.AllowUnlimitedFirstAttempt, false );
	Add( L"Downloads", L"AutoExpand", &Downloads.AutoExpand, false );
	Add( L"Downloads", L"ChunkSize", &Downloads.ChunkSize, 512*Kilo, Kilo, 0, 10*Kilo, L" KB" );
	Add( L"Downloads", L"ChunkStrap", &Downloads.ChunkStrap, 128*Kilo, Kilo, 0, 10*Kilo, L" KB" );
	Add( L"Downloads", L"ClearSourcesAfter", &Downloads.ClearSourcesAfter, true );
	Add( L"Downloads", L"CompletePath", &Downloads.CompletePath );
	Add( L"Downloads", L"ConnectThrottle", &Downloads.ConnectThrottle, 250, 1, 0, 5000, L" ms" );
	Add( L"Downloads", L"FilterMask", &Downloads.FilterMask, 0xFFFFFFFF );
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
	Add( L"Downloads", L"ShowSources", &Downloads.ShowSources, false );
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

	Add( L"Uploads", L"AllowBackwards", &Uploads.AllowBackwards, true );
	Add( L"Uploads", L"BlockAgents", &Uploads.BlockAgents, L"|Mozilla|Foxy|Fake Shareaza|" );
	Add( L"Uploads", L"ClampdownFactor", &Uploads.ClampdownFactor, 20, 1, 0, 100, L"%" );
	Add( L"Uploads", L"ClampdownFloor", &Uploads.ClampdownFloor, 8*128, 128, 0, 4096, L" Kb/s" );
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


	// Load settings
	for ( auto& pItem : m_pItems )
		pItem->Load();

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

	if ( ! ( StartsWith( BitTorrent.DefaultTracker, _PT("http://") ) ||
			 StartsWith( BitTorrent.DefaultTracker, _PT("udp://") ) ) )
	{
		BitTorrent.DefaultTracker = L"udp://tracker.openbittorrent.com:80";
	}

	// Set current networks
	Gnutella1.EnableToday		= Gnutella1.EnableAlways;
	Gnutella2.EnableToday		= Gnutella2.EnableAlways;
	eDonkey.EnableToday			= eDonkey.EnableAlways;
	BitTorrent.EnableToday		= BitTorrent.EnableAlways;
	DC.EnableToday				= DC.EnableAlways;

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
}

void CSettings::Save()
{
	CRegistry::BeginBatch();
	for ( auto& pItem : m_pItems )
		pItem->Save();
	CRegistry::EndBatch();
}

void CSettings::SetDefault(LPVOID pSetting)
{
	for ( auto& pItem : m_pItems )
	{
		if ( pItem->m_pBool == pSetting )
		{
			*pItem->m_pBool = pItem->m_BoolDefault;
			return;
		}
		if ( pItem->m_pDword == pSetting )
		{
			*pItem->m_pDword = pItem->m_DwordDefault;
			return;
		}
		if ( pItem->m_pString == pSetting )
		{
			*pItem->m_pString = pItem->m_StringDefault;
			return;
		}
		if ( pItem->m_pSet == pSetting )
		{
			LoadSet( pItem->m_pSet, pItem->m_StringDefault );
			return;
		}
	}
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

const std::wstring CSettings::SmartSpeed(QWORD nVolume, int32_t nVolumeUnits, bool bTruncate) const
{
	return SmartVolume( nVolume * nVolumeUnits / Bytes, Bytes, bTruncate ) + L"/s";
}

//////////////////////////////////////////////////////////////////////
// CSettings volume
//
//	Returns a nicely formatted string displaying a given volume

const std::wstring CSettings::SmartVolume(QWORD nVolume, int32_t nVolumeUnits, bool bTruncate) const
{
	const wchar_t* szUnit = L"B";
	std::wstring strVolume;
	auto FormatVolume = [ bTruncate, szUnit ]( wchar_t chPrefix, double fValue ) -> std::wstring
	{
		if ( bTruncate )
			return std::format( L"{:.0f} {}{}", fValue, chPrefix, szUnit );
		return std::format( L"{:.2f} {}{}", fValue, chPrefix, szUnit );
	};

	if ( nVolume < Kilo )
		return std::format( L"{} {}", nVolume, szUnit );
	else if ( nVolume < 10 * Kilo )
		return FormatVolume( L'K', (double)nVolume / fKilo );

	nVolume /= Kilo;
	if ( nVolume < Kilo )
		strVolume = std::format( L"{} K{}", nVolume, szUnit );
	else if ( nVolume < Mega )
		strVolume = FormatVolume( L'M', (double)nVolume / fKilo );
	else
	{
		if ( nVolume < Giga )
			strVolume = FormatVolume( L'G', (double)nVolume / fMega );
		else if ( nVolume < Tera )
			strVolume = FormatVolume( L'T', (double)nVolume / fGiga );
		else if ( nVolume < Peta )
			strVolume = FormatVolume( L'P', (double)nVolume / fPeta );
		else
			strVolume = FormatVolume( L'E', (double)nVolume / fExa );
	}
	return strVolume;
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
		assert( ! m_pDword && ! m_pString && ! m_pSet );
		assert( m_nScale == 1 && m_nMin == 0 && m_nMax == 1 );
		*m_pBool = CRegistry::GetBool( m_szSection, m_szName, m_BoolDefault );
	}
	else if ( m_pDword )
	{
		assert( ! m_pString && ! m_pSet );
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
		CRegistry::SetBool( m_szSection, m_szName, *m_pBool );
	else if ( m_pDword )
		CRegistry::SetDword( m_szSection, m_szName, *m_pDword );
	else if ( m_pString )
		CRegistry::SetString( m_szSection, m_szName, m_pString->c_str() );
	else
		CRegistry::SetString( m_szSection, m_szName, SaveSet( m_pSet ).c_str() );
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
