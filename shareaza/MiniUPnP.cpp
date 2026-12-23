#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Network.h"
#include "MiniUPnP.h"

// MiniUPnPc library
// Copyright (c) 2005-2015 Thomas Bernard
#include <miniupnpc/miniupnpc.h>
#include <miniupnpc/upnpcommands.h>
#if !defined(SHAREAZA_USE_VCPKG)
#pragma comment( lib, "miniupnpc" )
#endif

CMiniUPnP::CMiniUPnP()
	: m_nExternalTCPPort	( 0 )
	, m_nExternalUDPPort	( 0 )
{
}

CMiniUPnP::~CMiniUPnP()
{
	StopAsyncFind();
}

void CMiniUPnP::StartDiscovery()
{
	BeginThread( "MiniUPnP" );
}

void CMiniUPnP::StopAsyncFind()
{
	CloseThread();
}

void CMiniUPnP::DeletePorts()
{
	int32_t result;
	std::string sPort;

	if ( m_nExternalTCPPort )
	{
		sPort = std::format( "{}",  m_nExternalTCPPort  );
		result = UPNP_DeletePortMapping( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), "TCP", 0 );
		if ( result == UPNPCOMMAND_SUCCESS )
			wprintf( L"UPnP successfully unmapped TCP port %u.\n", m_nExternalTCPPort );
		else
			wprintf( L"UPnP failed to unmap TCP port %u, error %d.\n", m_nExternalTCPPort, result );
		m_nExternalTCPPort = 0;
	}

	if ( m_nExternalUDPPort )
	{
		sPort = std::format( "{}",  m_nExternalUDPPort  );
		result = UPNP_DeletePortMapping( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), "UDP", 0 );
		if ( result == UPNPCOMMAND_SUCCESS )
			wprintf( L"UPnP successfully unmapped UDP port %u.\n", m_nExternalUDPPort );
		else
			wprintf( L"UPnP failed to unmap UDP port %u, error %d.\n", m_nExternalUDPPort, result );
		m_nExternalUDPPort = 0;
	}
}

bool CMiniUPnP::IsAsyncFindRunning()
{
	return IsThreadAlive();
}

void CMiniUPnP::OnRun()
{
	int32_t result;
	BOOL bSuccess = FALSE;

	int32_t error = 0;
	if ( UPNPDev* pDevList = upnpDiscover( Settings.Connection.UPnPTimeout, NULL, NULL, UPNP_LOCAL_PORT_ANY, FALSE, 2, &error ) )
	{
		for ( UPNPDev* pDevice = pDevList; ! bSuccess && pDevice && IsThreadEnabled(); pDevice = pDevice->pNext )
		{
			wprintf( L"UPnP device: %s : %s\n", AnsiDecode(pDevice->descURL).c_str(), AnsiDecode(pDevice->st).c_str() );

			UPNPUrls urls = {};
			IGDdatas data = {};
			char internalIPAddress[ 64 ] = {};
			char externalIPAddress[ 64 ] = {};
			result = UPNP_GetValidIGD( pDevice, &urls, &data, internalIPAddress, sizeof( internalIPAddress ), externalIPAddress, sizeof( externalIPAddress ) );
			if ( result )
			{
				m_sServiceType = data.first.servicetype;
				m_sControlURL = urls.controlURL;
				FreeUPNPUrls( &urls );

				switch ( result )
				{
				case 1:
					wprintf( L"UPnP IGD found (valid and connected) : %s\n", AnsiDecode(m_sControlURL.c_str()).c_str() );
					break;
				case 2:
					wprintf( L"UPnP IGD found (valid but not connected) . Trying to continue anyway... : %s\n", AnsiDecode(m_sControlURL.c_str()).c_str() );
					break;
				default:
					wprintf( L"UPnP IGD found (not valid). Trying to continue anyway... : %s\n", AnsiDecode(m_sControlURL.c_str()).c_str() );
				}

				result = UPNP_GetExternalIPAddress( m_sControlURL.c_str(), m_sServiceType.c_str(), externalIPAddress );
				m_sExternalAddress = externalIPAddress;
				if ( result == UPNPCOMMAND_SUCCESS && ! m_sExternalAddress.empty() )
				{
					uint16_t nPort = (uint16_t)Settings.Connection.InPort;
					bool bRandomPort = Settings.Connection.RandomPort;

					if ( nPort == 0 ) // random port
						nPort = Network.RandomPort();

					// Try to map both ports
					for ( int32_t i = 0; IsThreadEnabled() && i < 5; ++i )
					{
						std::string sPort;
						sPort = std::format( "{}",  nPort  );

						std::wstring strInfo;
						strInfo = std::format( L"{} at {}:{}",  CLIENT_NAME_T L" TCP",  AnsiDecode(internalIPAddress).c_str(),  nPort  );
						result = UPNP_AddPortMapping( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), sPort.c_str(), internalIPAddress, AnsiEncode(strInfo.c_str()).c_str(), "TCP", NULL, NULL );
						if ( result == UPNPCOMMAND_SUCCESS )
						{
							char sRealPort[ 6 ] = {};
							result = UPNP_GetSpecificPortMappingEntry( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), "TCP", NULL, internalIPAddress, sRealPort, NULL, NULL, NULL );
							if ( result == UPNPCOMMAND_SUCCESS )
							{
								m_nExternalTCPPort = (uint16_t)atoi( sRealPort );
								wprintf( L"UPnP successfully mapped TCP port %u.\n", m_nExternalTCPPort );

								strInfo = std::format( L"{} at {}:{}",  CLIENT_NAME_T L" UDP",  AnsiDecode(internalIPAddress).c_str(),  nPort  );
								result = UPNP_AddPortMapping( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), sPort.c_str(), internalIPAddress, AnsiEncode(strInfo.c_str()).c_str(), "UDP", NULL, NULL );
								if ( result == UPNPCOMMAND_SUCCESS )
								{
									*sRealPort = '\0';
									result = UPNP_GetSpecificPortMappingEntry( m_sControlURL.c_str(), m_sServiceType.c_str(), sPort.c_str(), "UDP", NULL, internalIPAddress, sRealPort, NULL, NULL, NULL );
									if ( result == UPNPCOMMAND_SUCCESS )
									{
										m_nExternalUDPPort = (uint16_t)atoi( sRealPort );
										wprintf( L"UPnP successfully mapped UDP port %u.\n", m_nExternalUDPPort );

										bSuccess =  ( m_nExternalTCPPort != 0 ) &&
													( m_nExternalUDPPort != 0 ) &&
													( m_nExternalTCPPort == m_nExternalUDPPort ) &&
													( m_nExternalTCPPort == nPort );									
										if ( bSuccess )
										{
											Network.AcquireLocalAddress( AnsiDecode(m_sExternalAddress.c_str()).c_str(), nPort );

											Settings.Connection.InPort = nPort;
											Settings.Connection.RandomPort = bRandomPort;
											break;
										}
									}
									else
										wprintf( L"UPnP failed to get mapped UDP port %u, error %d.\n", nPort, result );
								}
								else
									wprintf( L"UPnP failed to map UDP port %u, error %d.\n", nPort, result );

								DeletePorts();
							}
							else
								wprintf( L"UPnP failed to get mapped TCP port %u, error %d.\n", nPort, result );
						}
						else
							wprintf( L"UPnP failed to map TCP port %u, error %d.\n", nPort, result );

						Sleep( 200 );

						// Change port to random
						nPort = Network.RandomPort();
						bRandomPort = true;
					}
				}
				else
					wprintf( L"UPnP failed to get external IP address, error %d.\n", result );
			}
			else
				wprintf( L"UPnP bad device.\n" );
		}
		freeUPNPDevlist( pDevList );
	}
	else
		wprintf( L"UPnP found no devices.\n" );

	if ( bSuccess )
	{
		Network.OnMapSuccess();
	}
	else
	{
		Network.OnMapFailed();
	}
}
