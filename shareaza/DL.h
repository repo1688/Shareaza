//
// Created by weiqk on 2026/12/19.
//

#ifndef SHAREAZA_DL_H
#define SHAREAZA_DL_H

typedef struct{
    char * dest;
} DLOption;
typedef struct{
    char * dest;
} DLHadle;

typedef struct{
    char * dest;
} DLTask;

typedef struct{
    char * dest;
} DLSession;
/********
 *任务 任务列表
 * 开始 暂停 停止 删除
 *
 ********/


class DL
{
    void init(DLHadle * dh);
    void AddDownload(DLHadle * dh, const char* URL, DLOption* opt, DLSession * sess);
    DL() = default;
    ~DL() = default;
    void AddTorrent(DLHadle * dh, const char* torrent, DLOption* opt, DLSession * sess);
    void free(DLHadle * dh);
};


#endif //SHAREAZA_DL_H