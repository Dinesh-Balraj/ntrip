#ifndef _NTRIP_HTTP_H_
#define _NTRIP_HTTP_H_
#include "fibo_opencpu.h"
#define RTCM_RING_SIZE 4096
#define RTCM_SEND_CHUNK 512


typedef enum
{
    HTTP_DEFAULT_STA        =  0xff,    //初始化状态
    HTTP_DOWLOAD_SUCCESS    =  0,       //文件下载成功
    HTTP_DOWLOAD_FAIL       = -1,       //文件下载失败
    HTTP_POST_FAIL          = -2,       // post 连接返回失败
    HTTP_FIND_FILE          = -3,       //找到文件路径
    HTTP_NO_FIND_FILE       = -4,       //未找到文件路径
}HTTP_STATUS_TYPE_;

void http_sem_signal(void);
void ntrip_server_send(void);
void ntrip_client_receive(void);

#endif /* _NTRIP_HTTP_H_*/