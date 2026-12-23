#pragma once

#include "Shareaza.h"


enum
{
	bits = 1, Bytes = 8, Kilobits = 1024, KiloBytes = 8192
};


class CSettings
{
// Construction
public:
	CSettings();

// Attributes
public:

	struct sGeneral
	{
		std::wstring		Path;						// Installation path for Shareaza
		std::wstring		UserPath;					// Path for user data. (May be the same as above for single user installs)
		uint32_t		MinTransfersRest;			// For how long at least to suspend Transfers each round
		bool		HashIntegrity;
		std::wstring		Language;
		bool		IgnoreXPsp2;				// Ignore the presence of Windows XPsp2 limits
		bool		DebugBTSources;				// Display received sources for BT download when seeding
		bool		ItWasLimited;				// If the user path the half-open connection limit we change the settings back to gain full speed
		bool		UnlimitedSettings;			// Disable min/max for settings
	} General;


	struct sLibrary
	{
		bool		WatchFolders;
		uint32_t		WatchFoldersTimeout;
		bool		VirtualFiles;
		bool		SourceMesh;
		uint32_t		SourceExpire;
		uint32_t		TigerHeight;
		uint32_t		QueryRouteSize;
		uint32_t		HistoryTotal;
		uint32_t		HistoryDays;
		string_set	SafeExecute;
		string_set	PrivateTypes;
		bool		HighPriorityHash;			// Use high priority hashing
		bool		CreateGhosts;				// Default action in the delete file dialog
		uint32_t		GhostLimit;					// Maximum amount of ghost files
		uint32_t		HighPriorityHashing;		// desired speed in MB/s when hashing with hi priority
		uint32_t		LowPriorityHashing;			// desired speed in MB/s when hashing with low priority
		bool		UseFolderGUID;				// Save/Load folder GUID using NTFS stream
		bool		MarkFileAsDownload;			// Mark downloaded file using NTFS stream as Internet Explorer
		bool		UseCustomFolders;			// Use desktop.ini
		bool		ScanAPE;					// Enable .ape,.mac,.apl metadata extraction by internals
		bool		ScanASF;					// Enable .asf,.wma,.wmv metadata extraction by internals
		bool		ScanAVI;					// Enable .avi metadata extraction by internals
		bool		ScanCHM;					// Enable .chm metadata extraction by internals
		bool		ScanEXE;					// Enable .exe,.dll metadata extraction by internals
		bool		ScanFLV;					// Enable .flv metadata extraction by internals
		bool		ScanMP3;					// Enable .mp3 metadata extraction by internals
		bool		ScanMPEG;					// Enable .mpeg,.mpg metadata extraction by internals
		bool		ScanMSI;					// Enable .msi metadata extraction by internals
		bool		ScanOGG;					// Enable .ogg metadata extraction by internals
		bool		ScanPDF;					// Enable .pdf metadata extraction by internals
	} Library;

	struct sSearch
	{
		bool		ExpandMatches;
		bool		SchemaTypes;
		uint32_t		FilterMask;
		bool		AdultFilter;
		uint32_t		SpamFilterThreshold;		// Percentage of spam hits which triggers file sources to be treated as a spam
		uint32_t		GeneralThrottle;			// A general throttle for how often each individual search may run. Low values may cause source finding to get overlooked.
		uint32_t		LowestPriorityThrottle;
		uint32_t		MediumPriorityThrottle;
	} Search;


	struct sConnection
	{
		uint32_t		FirewallState;
		std::wstring		OutHost;
		std::wstring		InHost;
		uint32_t		InPort;
		bool		InBind;
		bool		RandomPort;
		uint32_t		InSpeed;					// Inbound internet connection speed in Kilobits/seconds
		uint32_t		OutSpeed;					// Outbound internet connection speed in Kilobits/seconds
		bool		IgnoreLocalIP;				// Ingnore all 'local' (LAN) IPs
		bool		IgnoreOwnIP;				// Do not accept any ports on your external IP as a source
		bool		IgnoreOwnUDP;				// Do not accept any ports on your external IP as a source of UDP
		uint32_t		TimeoutConnect;
		uint32_t		TimeoutHandshake;
		uint32_t		TimeoutTraffic;
		uint32_t		SendBuffer;
		bool		RequireForTransfers;		// Only upload/download to connected networks
		bool		Reuse;						// Give socket to another HTTP source with same ip:port
		uint32_t		ConnectThrottle;			// Delay between connection attempts to neighbors (milliseconds)
		uint32_t		FailurePenalty;				// Delay after connection failure (seconds, default = 300) (Neighbour connections)
		uint32_t		FailureLimit;				// Max allowed connection failures (default = 3) (Neighbour connections)
		bool		ForceConnectedState;		// Force WinINet into a connected state on startup. (Put IE into online mode)
		bool		SlowConnect;				// Connect to one network at a time. Don't download while connecting. (XPsp2)
		bool		EnableUPnP;					// UPnP: Enable forwarded ports on startup
		bool		DeleteUPnPPorts;			// UPnP: Delete forwarded ports on shutdown
		uint32_t		UPnPRefreshTime;			// UPnP: Refresh time of port mappings (millisecond)
		uint32_t		UPnPTimeout;				// UPnP: The maximum time for waiting any device response (millisecond)
		uint32_t		ZLibCompressionLevel;		// ZLib compression level: 0(none/fastest)..9(best/slowest)
		bool		EnableMulticast;			// Send and accept multi-cast packets (default = true)
		bool		MulticastLoop;				// Use multi-cast loopback (for debugging, default = false)
		uint32_t		MulticastTTL;				// TTL for multi-cast packets (default = 1)
		bool		EnableBroadcast;			// Send and accept broadcast packets (for LAN, default = false)
	} Connection;

	struct sBandwidth
	{
		uint32_t		Request;
		uint32_t		HubIn;
		uint32_t		HubOut;
		uint32_t		LeafIn;
		uint32_t		LeafOut;
		uint32_t		PeerIn;
		uint32_t		PeerOut;
		uint32_t		UdpOut;
		uint32_t		Downloads;					// Inbound speed limit in Bytes/seconds
		uint32_t		Uploads;					// Outbound speed limit in Bytes/seconds
	} Bandwidth;

	struct sCommunity
	{
		bool		ServeProfile;
		bool		ServeFiles;
	} Community;

	struct sDiscovery
	{
		uint32_t		Lowpoint;
		uint32_t		FailureLimit;
		uint32_t		AccessPeriod;
		uint32_t		DefaultUpdate;
		uint32_t		BootstrapCount;
		uint32_t		CacheCount;					// Limit ability to learn new caches
	} Discovery;

	struct sGnutella
	{
		uint32_t		ConnectFactor;				// Number of hosts we simultaneously try when connecting to single hub
		bool		DeflateHub2Hub;
		bool		DeflateLeaf2Hub;
		bool		DeflateHub2Leaf;
		uint32_t		MaxResults;					// Maximum new results we want on single Search button press
		uint32_t		MaximumPacket;				// Drop packets large than specified (32...256 KB)
		uint32_t		MaxHits;					// Maximum file hits in search result (divided to packets by HitsPerPacket)
		uint32_t		HitsPerPacket;				// Maximum file hits in single search result packet
		uint32_t		RouteCache;					// Life time of node route (seconds)
		uint32_t		HostCacheSize;				// Number of hosts of each type in Host cache
		uint32_t		ConnectThrottle;			// Delay between connection attempts for same host (sec)
		bool		SpecifyProtocol;			// Specify G1 or G2 when initiating a connection
	} Gnutella;

	struct sGnutella1
	{
		uint32_t		ClientMode;					// Desired mode of operation: MODE_AUTO, MODE_LEAF, MODE_ULTRAPEER
		bool		EnableToday;
		bool		EnableAlways;
		uint32_t		NumHubs;					// Number of ultrapeers a leaf has
		uint32_t		NumLeafs;					// Number of leafs an ultrapeer has
		uint32_t		NumPeers;					// Number of peers an ultrapeer has
		uint32_t		PacketBufferSize;			// Number of packets in packet buffer
		uint32_t		PacketBufferTime;			// Life time of packet in packet buffer before drop (milliseconds)
		uint32_t		DefaultTTL;
		uint32_t		SearchTTL;
		uint32_t		TranslateTTL;
		uint32_t		MaximumTTL;
		uint32_t		MaximumQuery;
		bool		EnableGGEP;
		bool		EnableOOB;
		bool		VendorMsg;
		uint32_t		QueryThrottle;				// Throttle for G1 neighbor searches (sec)
		uint32_t		HostCount;					// Number of hosts in X-Try-Ultrapeers
		uint32_t		HostExpire;
		uint32_t		PingFlood;
		uint32_t		PingRate;
		uint32_t		PongCache;
		uint32_t		PongCount;
		bool		QueryHitUTF8;				// Use UTF-8 encoding to read Gnutella1 QueryHit packets
		bool		QuerySearchUTF8;			// Use UTF-8 encoding to create Gnutella1 Query packets
		uint32_t		MaxHostsInPongs;			// The number of hosts included in the response of pings having SCP GGEP block
		uint32_t		MCastPingRate;				// Multicast ping rate (ticks)
		uint32_t		QueryGlobalThrottle;		// Multicast query rate (ticks)
	} Gnutella1;

	struct sGnutella2
	{
		uint32_t		ClientMode;					// Desired mode of operation: MODE_AUTO, MODE_LEAF, MODE_HUB
		bool		HubVerified;
		bool		EnableToday;
		bool		EnableAlways;
		uint32_t		NumHubs;					// Number of hubs a leaf has
		uint32_t		NumLeafs;					// Number of leafs a hub has
		uint32_t		NumPeers;					// Number of peers a hub has
		uint32_t		PingRelayLimit;				// Number of other leafs to forward a /PI/UDP to: 10 - 30
		uint32_t		UdpMTU;
		uint32_t		UdpBuffers;
		uint32_t		UdpInFrames;
		uint32_t		UdpOutFrames;
		uint32_t		UdpOutExpire;
		uint32_t		UdpOutResend;
		uint32_t		UdpInExpire;
		uint32_t		LNIPeriod;
		uint32_t		KHLPeriod;
		uint32_t		KHLHubCount;
		uint32_t		HAWPeriod;
		uint32_t		HostCurrent;
		uint32_t		HostCount;					// Number of hosts in X-Try-Hubs
		uint32_t		HostExpire;
		uint32_t		PingRate;
		uint32_t		QueryGlobalThrottle;		// Max G2 query rate (Cannot exceed 8/sec)
		uint32_t		QueryThrottle;				// Throttle for G2 neighbor searches (sec)
		uint32_t		QueryHostDeadline;
		uint32_t		RequeryDelay;				// Throttle for G2 neighbor UDP searches (sec)
		uint32_t		HubHorizonSize;
	} Gnutella2;

	struct seDonkey
	{
		bool		CloseNeighboursOnConnect;
		bool		EnableToday;
		bool		EnableAlways;
		bool		FastConnect;				// Try connecting to 2 servers to get online faster
		bool		ForceHighID;				// Reconnect if low-id
		uint32_t		NumServers;					// 1
		uint32_t		MaxLinks;					// Max ed2k client links
		uint32_t		MaxShareCount;				// Hard limit on file list sent to server
		bool		ServerWalk;					// Enable global UDP walk of servers
		uint32_t		QueryGlobalThrottle;		// Global throttle for all ed2k searches (TCP, UDP, manual and auto)
		uint32_t		StatsServerThrottle;		// Max rate at which an individual server can be asked for stats
		uint32_t		QueryThrottle;				// Throttle for ED2K neighbor searches (sec)
		uint32_t		QueryFileThrottle;			// Max rate a file can have GetSources done
		uint32_t		QueueRankThrottle;			// How frequently queue ranks are sent
		uint32_t		PacketThrottle;				// ED2K packet rate limiter
		uint32_t		SourceThrottle;				// ED2K source rate limiter
		bool		LearnNewServers;			// Get new servers from servers
		bool		LearnNewServersClient;		// Get new servers from clients
		uint32_t		RequestPipe;
		uint32_t		RequestSize;
		uint32_t		FrameSize;
		uint32_t		ReAskTime;
		uint32_t		DequeueTime;
		uint32_t		ExtendedRequest;
		bool		SendPortServer;				// Send port in tag to ed2k servers. (not needed for newer servers)
		bool		MagnetSearch;				// Search for magnets over ed2k (lower server load)
		uint32_t		MinServerFileSize;			// Minimum size a file in the library must be in order to be included in the server file list. (In KB)
		uint32_t		DefaultServerFlags;			// Default server flags (for UDP searches)
		bool		Endgame;					// Allow endgame mode when completing downloads. (Download same chunk from multiple sources)
		bool		LargeFileSupport;			// Allow 64 bit file sizes
		bool		AutoDiscovery;				// Auto query for a new server list using discovery services
	} eDonkey;

	struct sDC
	{
		bool		EnableToday;
		bool		EnableAlways;
		uint32_t		NumServers;					// default: 1 hub
		uint32_t		QueryThrottle;				// Throttle for DC++ neighbor searches (s), default: two minutes delay
		uint32_t		ReAskTime;					// How often Shareaza re-ask a remote client about download (ms), default: every minute
		uint32_t		DequeueTime;				// Timeout for remote client confirmation of upload queue (ms), default: 5 min
		bool		AutoDiscovery;				// Auto query for a new server list using discovery services
	} DC;

	struct sBitTorrent
	{
		bool		EnableToday;
		bool		EnableAlways;
		std::wstring		DefaultTracker;
		uint32_t		DefaultTrackerPeriod;		// Delay between tracker contact attempts if one is not specified by tracker
		uint32_t		TorrentCodePage;			// The code page to assume for a .torrent file if it isn't UTF-8
		uint32_t		LinkTimeout;
		uint32_t		LinkPing;
		uint32_t		UtPexPeriod;
		uint32_t		RequestPipe;
		uint32_t		RequestSize;
		uint32_t		RequestLimit;
		uint32_t		RandomPeriod;
		uint32_t		SourceExchangePeriod;
		uint32_t		UploadCount;				// Number of active torrent uploads allowed
		uint32_t		DownloadConnections;		// Number of active torrent connections allowed
		uint32_t		DownloadTorrents;			// Number of torrents to download at once
		bool		Endgame;					// Allow endgame mode when completing torrents. (Download same chunk from multiple sources)
		bool		AutoSeed;					// Automatically re-seed most recently completed torrent on start-up
		uint32_t		BandwidthPercentage;		// Percentage of bandwidth to use when BT active.
		bool		TrackerKey;					// Send a key (random value) to trackers
		bool		PreferenceBTSources;		// Preference downloading from BT sources where appropriate
		uint32_t		HostExpire;					// DHT hosts expiration time (seconds)
		bool		EnableDHT;					// Enable DHT protocol
		uint32_t		ConnectThrottle;			// Throttle for DHT request (sec)
		uint32_t		QueryHostDeadline;			// Time to wait for DHT reply (sec)
		std::wstring		PeerID;						// Use this peer ID for trackers in form of "CCvvvv" where "CC" - agent code ("SZ", "UT" etc,), v.v.v.v - version
		bool		EnablePromote;				// Enable regular to torrent download promotion
	} BitTorrent;

	struct sDownloads
	{
		std::wstring		IncompletePath;				// Where incomplete downloads are stored
		std::wstring		CompletePath;				// Where downloads are moved when they complete
		std::wstring		TorrentPath;				// Where .torrent files are stored
		uint32_t		SparseThreshold;			// NTFS 'sparse files' are not used on files below this size. (0 = Disable)
		uint32_t		MaxAllowedFailures;
		uint32_t		MaxFiles;					// How many files download at once
		uint32_t		MaxTransfers;				// How many total transfers take place
		uint32_t		MaxFileTransfers;			// How many transfers are allowed per file
		uint32_t		MaxFileSearches;			// Number number of files over the download limit that prepare to start. (Search, etc)
		uint32_t		MaxConnectingSources;		// The maximum number of sources that can be in the 'connecting' state. (Important for XPsp2)
		uint32_t		MinSources;					// The minimum number of sources a download has before Shareaza regards it as having a problem
		uint32_t		ConnectThrottle;			// Delay between download attempts. (Very important for routers)
		uint32_t		QueueLimit;					// Longest queue to wait in. (0 to disable. This should be >800 or 0 to get good performance from ed2k)
		uint32_t		SearchPeriod;
		uint32_t		StarveTimeout;				// How long (in ticks) Shareaza will starve without new downloaded data before its try to search for more sources
		uint32_t		StarveGiveUp;				// How long (in hours) before Shareaza will give up and try another download if it gets no data. (+ 0-9 h, depending on sources)
		uint32_t		RetryDelay;
		uint32_t		PushTimeout;
		uint32_t		MediaBuffer;
		bool		StaggardStart;
		bool		AllowBackwards;				// Permit download to run in reverse when appropriate
		bool		AllowUnlimitedFirstAttempt;	// Connect first time without host limit
		uint32_t		ChunkSize;
		uint32_t		ChunkStrap;
		bool		Metadata;
		bool		VerifyFiles;
		bool		VerifyTiger;
		bool		VerifyED2K;
		bool		VerifyTorrent;
		bool		NeverDrop;					// Do not drop bad sources (may pollute source list with many dead sources)
		bool		RenameIfExists;
		bool		RequestHash;
		bool		RequestHTTP11;
		bool		RequestURLENC;
		uint32_t		SaveInterval;
		bool		ShowSources;
		bool		AutoExpand;
		bool		ClearSourcesAfter;			// Clear sources list after download end.
		bool		CountOnlyWithSources;
		uint32_t		FilterMask;
		bool		SortSources;				// Automatically sort sources (Status, protocol, queue)
		uint32_t		SourcesWanted;				// Number of sources Shareaza 'wants'. (Will not request more than this number of sources from ed2k)
		uint32_t		MaxReviews;					// Maximum number of reviews to store per download
	} Downloads;

	struct sUploads
	{
		uint32_t		MaxPerHost;					// Max simultaneous uploads to one remote client
		uint32_t		FreeBandwidthValue;
		uint32_t		FreeBandwidthFactor;
		uint32_t		ClampdownFactor;
		uint32_t		ClampdownFloor;
		bool		ThrottleMode;
		uint32_t		QueuePollMin;
		uint32_t		QueuePollMax;
		uint32_t		RotateChunkLimit;
		bool		SharePartials;
		bool		ShareTiger;
		bool		ShareHashset;
		bool		ShareMetadata;
		bool		AllowBackwards;				// Allow data to be sent from end of range to beginning where supported
		bool		HubUnshare;
		string_set	BlockAgents;
		uint32_t		RewardQueuePercentage;		// The percentage of each reward queue reserved for uploaders
	} Uploads;

	struct sRemote
	{
		bool		Enable;
		std::wstring		Username;
		std::wstring		Password;
	} Remote;


	struct sLive
	{
		uint32_t		BandwidthScale;				// Monitor slider settings
		bool		AutoClose;
	} Live;

	struct sExperimental
	{
		bool		EnableDIPPSupport;			// Handle GDNA host cache exchange
	} Experimental;


// Attributes : Item List
public:
	class Item
	{
	public:
		inline Item(const wchar_t* szSection, const wchar_t* szName, bool* const pBool, const bool bDefault,
			const bool bHidden = false) throw() :
			m_szSection( szSection ), m_szName( szName ), m_pBool( pBool ), m_pDword( NULL ),
			m_pString( NULL ), m_pSet( NULL ), m_BoolDefault( bDefault ), m_DwordDefault( 0 ),
			m_StringDefault( NULL ), m_nScale( 1 ), m_nMin( 0 ), m_nMax( 1 ),
			m_szSuffix( NULL ), m_bHidden( bHidden )
		{
		}

		inline Item(const wchar_t* szSection, const wchar_t* szName, uint32_t* const pDword, const uint32_t nDefault,
			const uint32_t nScale = 0, const uint32_t nMin = 0, const uint32_t nMax = 0,
			const wchar_t* szSuffix = NULL, const bool bHidden = false) throw() :
			m_szSection( szSection ), m_szName( szName ), m_pBool( NULL ), m_pDword( pDword ),
			m_pString( NULL ), m_pSet( NULL ), m_BoolDefault( false ), m_DwordDefault( nDefault ),
			m_StringDefault( NULL ), m_nScale( nScale ), m_nMin( nMin ), m_nMax( nMax ),
			m_szSuffix( szSuffix ), m_bHidden( bHidden )
		{
		}

		inline Item(const wchar_t* szSection, const wchar_t* szName, std::wstring* const pString,
			const wchar_t* szDefault = NULL, const bool bHidden = false) throw() :
			m_szSection( szSection ), m_szName( szName ), m_pBool( NULL ), m_pDword( NULL ),
			m_pString( pString ), m_pSet( NULL ), m_BoolDefault( false ), m_DwordDefault( 0 ),
			m_StringDefault( szDefault ), m_nScale( 0 ), m_nMin( 0 ), m_nMax( 0 ),
			m_szSuffix( NULL ), m_bHidden( bHidden )
		{
		}

		inline Item(const wchar_t* szSection, const wchar_t* szName, string_set* const pSet,
			const wchar_t* szDefault, const bool bHidden = false) throw() :
			m_szSection( szSection ), m_szName( szName ), m_pBool( NULL ), m_pDword( NULL ),
			m_pString( NULL ), m_pSet( pSet ), m_BoolDefault( false ), m_DwordDefault( 0 ),
			m_StringDefault( szDefault ), m_nScale( 0 ), m_nMin( 0 ), m_nMax( 0 ),
			m_szSuffix( NULL ), m_bHidden( bHidden )
		{
		}

		void	Load();
		void	Save() const;

		const wchar_t*		m_szSection;
		const wchar_t*		m_szName;

		bool* const			m_pBool;
		uint32_t* const		m_pDword;
		std::wstring* const	m_pString;
		string_set* const	m_pSet;

		const bool			m_BoolDefault;
		const uint32_t		m_DwordDefault;
		const wchar_t*		m_StringDefault;

		const uint32_t		m_nScale;
		const uint32_t		m_nMin;
		const uint32_t		m_nMax;
		const wchar_t*		m_szSuffix;
		const bool			m_bHidden;
	};

protected:
	std::vector< std::unique_ptr< Item > >	m_pItems;

// Operations
public:
	void	Load();
	void	Save();
	const std::wstring	SmartSpeed(QWORD nVolume, int32_t nVolumeUnits = Bytes, bool bTruncate = false) const;
	const std::wstring	SmartVolume(QWORD nVolume, int32_t nVolumeUnits = Bytes, bool bTruncate = false) const;
	uint32_t	GetOutgoingBandwidth() const;
	void	OnChangeConnectionSpeed();
	static void LoadSet(string_set* pSet, const wchar_t* pszString);
	static std::wstring SaveSet(const string_set* pSet);

protected:
	void	SetDefault(LPVOID pSetting);
	inline void Add(const wchar_t* szSection, const wchar_t* szName, bool* const pBool, const bool bDefault, const bool bHidden = false) throw()
	{
		m_pItems.push_back( std::make_unique< Item >( szSection, szName, pBool, bDefault, bHidden ) );
	}
	inline void Add(const wchar_t* szSection, const wchar_t* szName, uint32_t* const pDword, const uint32_t nDefault,
		uint32_t nScale = 0, uint32_t nMin = 0, uint32_t nMax = 0, const wchar_t* szSuffix = NULL, const bool bHidden = false) throw()
	{
		m_pItems.push_back( std::make_unique< Item >( szSection, szName, pDword, nDefault, nScale, nMin, nMax, szSuffix, bHidden ) );
	}
	inline void Add(const wchar_t* szSection, const wchar_t* szName, std::wstring* const pString,
		const wchar_t* szDefault = NULL, const bool bHidden = false) throw()
	{
		m_pItems.push_back( std::make_unique< Item >( szSection, szName, pString, szDefault, bHidden ) );
	}
	inline void Add(const wchar_t* szSection, const wchar_t* szName, string_set* const pSet,
		const wchar_t* szDefault, const bool bHidden = false) throw()
	{
		m_pItems.push_back( std::make_unique< Item >( szSection, szName, pSet, szDefault, bHidden ) );
	}

// Inlines
public:
	inline const std::wstring& SmartAgent() const throw() { return theApp.m_sSmartAgent; }

private:
	CSettings(const CSettings&);
	CSettings& operator=(const CSettings&);
};

extern CSettings Settings;


enum
{
	MODE_AUTO, MODE_LEAF, MODE_HUB, MODE_ULTRAPEER = MODE_HUB
};

enum
{
	CONNECTION_AUTO, CONNECTION_FIREWALLED, CONNECTION_OPEN, CONNECTION_OPEN_TCPONLY, CONNECTION_OPEN_UDPONLY
};
