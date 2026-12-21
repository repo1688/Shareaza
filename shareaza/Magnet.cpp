#include "StdAfx.h"
#include "Shareaza.h"
#include "BTInfo.h"
#include "Download.h"
#include "Downloads.h"
#include "Library.h"
#include "LibraryMaps.h"
#include "Magnet.h"
#include "Network.h"
#include "ShareazaFile.h"
#include "Strings.h"
#include "Transfers.h"


namespace
{

void MagnetResolve(CShareazaFile& pFile, std::wstring& sTracker, std::wstring& sWebSeed)
{
	// Use contents of .torrent-file instead of file itself
	CBTInfo pTorrent;
	if ( pFile.m_sPath.length() &&
		_tcsicmp( PathFindExtension( pFile.m_sName.c_str() ), L".torrent" ) == 0 &&
		pTorrent.LoadTorrentFile( ( pFile.m_sPath + L"\\" + pFile.m_sName ).c_str() ) )
	{
		pFile = pTorrent;

		// Get trackers
		for ( int32_t i = 0; i < pTorrent.GetTrackerCount(); ++i )
		{
			if ( sTracker.length() ) sTracker += L"&";
			sTracker += L"tr=" + URLEncode( pTorrent.GetTrackerAddress( i ).c_str() );
		}

		// Get Web-seeds
		for ( POSITION pos = pTorrent.m_sURLs.GetHeadPosition(); pos; )
		{
			if ( sWebSeed.length() ) sWebSeed += L"&";
			sWebSeed += L"ws=" + URLEncode( pTorrent.m_sURLs.GetNext( pos ).c_str() );
		}
	}

	if ( pFile.m_oBTH )
	{
		CQuickLock oLock( Transfers.m_pSection );

		if ( const CDownload* pDownload = Downloads.FindByBTH( pFile.m_oBTH ) )
		{
			// Refill missed hashes
			if ( ! pFile.m_oSHA1 && pDownload->m_oSHA1 )
				pFile.m_oSHA1 = pDownload->m_oSHA1;
			if ( ! pFile.m_oTiger && pDownload->m_oTiger )
				pFile.m_oTiger = pDownload->m_oTiger;
			if ( ! pFile.m_oED2K && pDownload->m_oED2K )
				pFile.m_oED2K = pDownload->m_oED2K;
			if ( ! pFile.m_oMD5 && pDownload->m_oMD5 )
				pFile.m_oMD5 = pDownload->m_oMD5;
			if ( ! pFile.m_nBitrate && pDownload->m_nBitrate )
				pFile.m_nBitrate = pDownload->m_nBitrate;

			// Get trackers
			if ( sTracker.empty() && pDownload->IsTorrent() )
			{
				for ( int32_t i = 0; i < pDownload->m_pTorrent.GetTrackerCount(); ++i )
				{
					if ( sTracker.length() ) sTracker += L"&";
					sTracker += L"tr=" + URLEncode( pDownload->m_pTorrent.GetTrackerAddress( i ).c_str() );
				}
			}
		}
	}

	if ( pFile.m_oBTH )
	{
		CQuickLock oLock( Library.m_pSection );

		if ( const CLibraryFile* pLibraryFile = LibraryMaps.LookupFileByHash( &pFile ) )
		{
			// Refill missed hashes
			if ( ! pFile.m_oSHA1 && pLibraryFile->m_oSHA1 )
				pFile.m_oSHA1 = pLibraryFile->m_oSHA1;
			if ( ! pFile.m_oTiger && pLibraryFile->m_oTiger )
				pFile.m_oTiger = pLibraryFile->m_oTiger;
			if ( ! pFile.m_oED2K && pLibraryFile->m_oED2K )
				pFile.m_oED2K = pLibraryFile->m_oED2K;
			if ( ! pFile.m_oMD5 && pLibraryFile->m_oMD5 )
				pFile.m_oMD5 = pLibraryFile->m_oMD5;
			if ( ! pFile.m_nBitrate && pLibraryFile->m_nBitrate )
				pFile.m_nBitrate = pLibraryFile->m_nBitrate;
		}
	}
}

}


std::wstring CreateMagnet(CShareazaFile& pFile)
{
	std::wstring strURN, sTracker, sWebSeed;

	MagnetResolve( pFile, sTracker, sWebSeed );

	if ( pFile.m_oTiger && pFile.m_oSHA1 )
	{
		strURN = L"xt=urn:bitprint:" + pFile.m_oSHA1.toString() + L'.' + pFile.m_oTiger.toString();
	}
	else if ( pFile.m_oSHA1 )
	{
		strURN = L"xt=" + pFile.m_oSHA1.toUrn();
	}
	else if ( pFile.m_oTiger )
	{
		strURN = L"xt=" + pFile.m_oTiger.toUrn();
	}

	if ( pFile.m_oED2K )
	{
		if ( strURN.length() ) strURN += L"&";
		strURN += L"xt=" + pFile.m_oED2K.toUrn();
	}

	if ( pFile.m_oMD5 && ! pFile.m_oTiger && ! pFile.m_oSHA1 && ! pFile.m_oED2K )
	{
		if ( strURN.length() ) strURN += L"&";
		strURN += L"xt=" + pFile.m_oMD5.toUrn();
	}

	if ( pFile.m_oBTH )
	{
		if ( strURN.length() ) strURN += L"&";
		strURN += L"xt=" + pFile.m_oBTH.toUrn();
	}

	std::wstring sMagnet = strURN;

	if ( pFile.m_nSize != 0 && pFile.m_nSize != SIZE_UNKNOWN )
	{
		if ( sMagnet.length() ) sMagnet += L"&";
		sMagnet += std::format( L"xl={}", pFile.m_nSize );
	}

	if ( pFile.m_sName.length() )
	{
		if ( sMagnet.length() ) sMagnet += L"&";
		if ( strURN.length() )
			sMagnet += L"dn=";
		else
			sMagnet += L"kt=";
		sMagnet += URLEncode( pFile.m_sName.c_str() );
	}

	if ( pFile.m_nBitrate != 0 && pFile.m_nBitrate != SIZE_UNKNOWN )
	{
		if ( sMagnet.length() ) sMagnet += L"&";
		sMagnet += std::format( L"br={}", pFile.m_nBitrate );
	}

	if ( sTracker.length() )
	{
		if ( sMagnet.length() ) sMagnet += L"&";
		sMagnet += sTracker;
	}

	if ( sWebSeed.length() )
	{
		if ( sMagnet.length() ) sMagnet += L"&";
		sMagnet += sWebSeed;
	}

	sMagnet = L"magnet:?" + sMagnet;

	return sMagnet;
}
