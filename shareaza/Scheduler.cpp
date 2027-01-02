#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "Scheduler.h"
#include "XML.h"
#include "Network.h"

void CScheduler::Execute(const std::wstring& sTaskData)
{
	int32_t nAction, nLimitDown, nLimitUp, nDisabled, nEnabled;
	if ( std::swscanf( sTaskData.c_str(), L"%d:%d:%d:%d:%d",
		&nAction, &nLimitDown, &nLimitUp, &nDisabled, &nEnabled ) != 5 ||
		nAction < BANDWIDTH_FULLSPEED || nAction > SYSTEM_START ||
		nAction == 3 /* legacy SYSTEM_DIALUP_DC */ ||
		nLimitDown < 0 || nLimitDown > 100 ||
		nLimitUp < 0 || nLimitUp > 100 ||
		nDisabled < 0 ||
		nEnabled < 0 )
		// Invalid argument
		return;

	if ( nAction == BANDWIDTH_FULLSPEED ||
		 nAction == BANDWIDTH_REDUCEDSPEED )
	{
		if ( nEnabled & 1 )
			Settings.Gnutella1.EnableToday = true;
		else if ( nDisabled & 1 )
			Settings.Gnutella1.EnableToday = false;
		
		if ( nEnabled & 2 )
			Settings.Gnutella2.EnableToday = true;
		else if ( nDisabled & 2 )
			Settings.Gnutella2.EnableToday = false;
		
		if ( nEnabled & 4 )
			Settings.eDonkey.EnableToday = true;
		else if ( nDisabled & 4 )
			Settings.eDonkey.EnableToday = false;
		
		if ( nEnabled & 8 )
			Settings.DC.EnableToday = true;
		else if ( nDisabled & 8 )
			Settings.DC.EnableToday = false;
		
		if ( nEnabled & 16 )
			Settings.BitTorrent.EnableToday = true;
		else if ( nDisabled & 16 )
			Settings.BitTorrent.EnableToday = false;
	}
	
	switch ( nAction )
	{
	case BANDWIDTH_FULLSPEED:
		Settings.Live.BandwidthScale	= 100;
		// No Limit
		Settings.Bandwidth.Downloads	= 0;
		// Reset upload limit to 90% of capacity, trimmed down to the nearest KB.
		Settings.Bandwidth.Uploads = (uint32_t)std::min(
			( ( ( (uint64_t)Settings.Connection.OutSpeed *
				( 100 - Settings.Uploads.FreeBandwidthFactor ) ) / 100 ) / Bytes ) * Kilobits,
			(uint64_t)0xffffffffu );
		if ( ! Network.IsConnected() ) Network.Connect( true );
		break;

	case BANDWIDTH_REDUCEDSPEED:
		if ( nLimitDown == nLimitUp )
		{
			Settings.Live.BandwidthScale	= nLimitDown;
			// No Limit
			Settings.Bandwidth.Downloads	= 0;
			// Reset upload limit to 90% of capacity, trimmed down to the nearest KB.
			Settings.Bandwidth.Uploads = (uint32_t)std::min(
				( ( ( (uint64_t)Settings.Connection.OutSpeed *
					( 100 - Settings.Uploads.FreeBandwidthFactor ) ) / 100 ) / Bytes ) * Kilobits,
				(uint64_t)0xffffffffu );
		}
		else
		{
			Settings.Live.BandwidthScale	= 100;
			Settings.Bandwidth.Downloads	= (uint32_t)std::min(
				( ( (uint64_t)Settings.Connection.InSpeed * Kilobits / Bytes ) * nLimitDown ) / 100,
				(uint64_t)0xffffffffu );
			Settings.Bandwidth.Uploads		= (uint32_t)std::min(
				( ( (uint64_t)Settings.Connection.OutSpeed * Kilobits / Bytes ) * nLimitUp   ) / 100,
				(uint64_t)0xffffffffu );
		}
		if ( ! Network.IsConnected() ) Network.Connect( true );
		break;

	case BANDWIDTH_STOP:
		Settings.Live.BandwidthScale	= 0;
		Settings.Gnutella1.EnableToday	= false;
		Settings.Gnutella2.EnableToday	= false;
		Settings.eDonkey.EnableToday	= false;
		Settings.DC.EnableToday			= false;
		Settings.BitTorrent.EnableToday	= false;
		if ( Network.IsConnected() ) Network.Disconnect();
		break;

	case SYSTEM_EXIT:
		// Close self
		PostCoreEvent( CORE_SHUTDOWN );
		break;

	case SYSTEM_SHUTDOWN:
		// Begin shutdown
		if ( ShutDownComputer() )
		{
			// Close Shareaza if shutdown successfully started
			PostCoreEvent( CORE_SHUTDOWN );
		}
		break;

	case SYSTEM_START:
		// Unexpected
		break;
	}
}

bool CScheduler::ShutDownComputer()
{
	return RazaShutdownComputer();
}
