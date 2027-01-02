#pragma once

#include "QuerySearch.h"

class CNeighbour;
class CLibraryFile;
class CLibraryFolder;
class CXMLElement;
class CBuffer;
class CDownload;
class CPacket;
class CG1Packet;
class CG2Packet;
class CDCPacket;


class CLocalSearch
{
// Construction
public:
	CLocalSearch(CQuerySearch* pSearch, const CNeighbour* pNeighbour);
	CLocalSearch(CQuerySearch* pSearch, PROTOCOLID nProtocol);
	CLocalSearch(CBuffer* pBuffer, PROTOCOLID nProtocol);

	sockaddr_in		m_pEndpoint;	// Endpoint or neighbour address
	sockaddr_in6	m_pEndpointIPv6;// Endpoint or neighbour address
	bool			m_bUDP;			// Send packets via UDP or TCP

	// Search library and downloads (-1 - use default limit, 0 - no limit)
	bool		Execute(intptr_t nMaximum = -1, bool bPartial = true, bool bShared = true);
	const CQuerySearch* GetSearch() const { return m_pSearch; }

protected:
	CQuerySearchPtr	m_pSearch;
	CBuffer*		m_pBuffer;		// Save packets to this buffer
	Hashes::Guid	m_oGUID;
	PROTOCOLID		m_nProtocol;
	// Phase 3: CMap<CSchemaPtr, CXMLElement*> → std::map（智能指针有 operator<）
	typedef std::map< CSchemaPtr, CXMLElement* > CSchemaMap;

	bool		ExecuteSharedFiles(intptr_t nMaximum, intptr_t& nHits);
	bool		ExecutePartialFiles(intptr_t nMaximum, intptr_t& nHits);
	void SendLibraryHits(const std::list< CLibraryFile* >& oFiles);
	void SendDownloadHits(const std::list< CDownload* >& oFiles);
	void AddLibraryHit(CPacket* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex);
	void AddDownloadHit(CPacket* pPacket, CSchemaMap& pSchemas, CDownload* pDownload, int32_t nIndex);
	void		AddHitG1(CG1Packet* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex);
	void		AddHitG2(CG2Packet* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex);
	void		AddHitDC(CDCPacket* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex);
	void		AddHitG1(CG1Packet* pPacket, CSchemaMap& pSchemas, CDownload* pDownload, int32_t nIndex);
	void		AddHitG2(CG2Packet* pPacket, CSchemaMap& pSchemas, CDownload* pDownload, int32_t nIndex);
	void		AddHitDC(CDCPacket* pPacket, CSchemaMap& pSchemas, CDownload* pDownload, int32_t nIndex);
	bool IsHitPacketFull(CPacket* pPacket, uint8_t nHits) const;
	bool IsValidForLibraryHit(const CLibraryFile* pFile) const;
	bool IsValidForDownloadHit(const CDownload* pDownload) const;

	CPacket*	CreatePacket();
	CG1Packet*	CreatePacketG1();
	CG2Packet*	CreatePacketG2();
	CDCPacket*	CreatePacketDC();
	void		WriteTrailer(CPacket* pPacket, CSchemaMap& pSchemas, uint8_t nHits);
	void		WriteTrailerG1(CG1Packet* pPacket, CSchemaMap& pSchemas, uint8_t nHits);
	void		WriteTrailerG2(CG2Packet* pPacket, CSchemaMap& pSchemas, uint8_t nHits);
	void		WriteTrailerDC(CDCPacket* pPacket, CSchemaMap& pSchemas, uint8_t nHits);
	void		DispatchPacket(CPacket* pPacket);
	CG2Packet*	FoldersToPacket();
	CG2Packet*	FolderToPacket(CLibraryFolder* pFolder);

private:
	// Limit query answer packet size since Gnutella 1/2 drops packets
	// large than Settings.Gnutella.MaximumPacket
	static const uint32_t	MAX_QUERY_PACKET_SIZE		= 16384; // (bytes)
};
