#ifndef NTRIP_TCP_H
#define NTRIP_TCP_H

// Your code here

// #define RTCM_RING_SIZE 4096
// #define RTCM_SEND_CHUNK 512


typedef enum
{
    APP_SOCKET_TYPE_TCP = 0,
    APP_SOCKET_TYPE_UDP
}app_socket_type_t;

extern uint8_t uart_buf[1024];
extern uint16_t uart_len;
extern UINT32 uart_sem;

typedef enum 
{
    APP_SOCKET_RESULT_SUCC = 0,
    APP_SOCKET_RESULT_FAILED = -1,

    /// 缓冲区数据收完，等待新的数据
    APP_SOCKET_RESULT_READ_AGAIN = -2,

    /// 发送缓冲区满了，等待发送缓冲区发送完毕
    APP_SOCKET_RESULT_SEND_AGAIN = -3,

    /// TCP断开
    APP_SOCKET_RESULT_DISCONNECTTED = -4,

    /// 超时
    APP_SOCKET_RESULT_TIMEOUT = -5
}app_socket_result_t;


void ntrip_task(void);

#endif // NTRIP_TCP_H