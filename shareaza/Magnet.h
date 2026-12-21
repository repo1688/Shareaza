#pragma once


class CShareazaFile;


// 根据文件信息生成 magnet 链接，并补齐 tracker、web-seed 等附加信息。
std::wstring CreateMagnet(CShareazaFile& pFile);
