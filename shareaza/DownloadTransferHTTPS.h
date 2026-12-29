#pragma once

#include "DownloadTransferHTTPBase.h"

class CDownloadTransferHTTPS : public CDownloadTransferHTTPBase
{
public:
	CDownloadTransferHTTPS(CDownloadSource* pSource);
};
