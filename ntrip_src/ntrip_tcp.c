#include "fibo_opencpu.h"
#include "osi_log.h"
#include "string.h"
#include "stdlib.h"
#include "stdio.h"
#include "ntrip_tcp.h"
#include <errno.h>


//================= CONFIG =================//
#define UART_PORT 1         // GNSS connected to UART1
#define RTCM_BUF_SIZE 512
#define MAX_RTCM_IDLE 10000 // ms

#if 1
const char casterHost[] = {"103.206.29.4"};//{"13.53.205.45"};
const uint16_t casterPort =2105; //2101;
const char *username    ="santhosh"; //"test01";
const char *password    ="cors@2022"; //"123456";
const char mountPoint[] = {"IVRS"};//{"RTCM32"}; //The mount point you want to get data from
const char ntripStr[] = {"STR;RTCM32;RTCM32;RTCM 3.2;"
      "1004(1),1005/1007(5),PBS(10);2;GPS;SGNET;CHN;"
      "31;121;1;1;SGCAN;None;B;N;0;;"};
const char kServerAgent[] = {"NTRIP NTRIPServer/@NTRIP_VERSION_MAJOR@.@NTRIP_VERSION_MINOR@.@NTRIP_VERSION_PATCH@.@GIT_HASH@"};
const char kClientAgent[] = {"NTRIP NTRIPClient/@NTRIP_VERSION_MAJOR@.@NTRIP_VERSION_MINOR@.@NTRIP_VERSION_PATCH@.@GIT_HASH@"};
#endif
/*************************RKT2GO***********************************/
//RTK2Go works well and is free
// const char casterHost[] = "rtk2go.com";
// const uint16_t casterPort = 2101;
// const char *username = "deepak@nvzen.tech"; //User must provide their own email address to use RTK2Go
// const char *password = "MyBase123";
// const char *mountPoint = "MYBASE01"; //The mount point you want to get data from


// extern uint8_t rtcm_ring[RTCM_RING_SIZE];
// extern uint16_t rtcm_wr;
// extern uint16_t rtcm_rd;
// extern UINT32 rtcm_mutex;
// extern UINT32 rtcm_sem;


uint8_t kExampleData[] = {
  0xD3, 0x00, 0x40, 0x41, 0x2E, 0x06, 0x44, 0x19, 0x1E, 0xF5, 0x00,
  0xA4, 0x00, 0x00, 0x10, 0xB6, 0x11, 0x08, 0xC2, 0xE8, 0x1D, 0x58,
  0x1A, 0x72, 0xC8, 0x46, 0xCD, 0x1A, 0x08, 0xEA, 0x81, 0x2C, 0x3E,
  0xDC, 0x1B, 0xBB, 0xD9, 0x5D, 0x90, 0x61, 0xE8, 0x05, 0x2F, 0xFB,
  0x89, 0x9A, 0x4D, 0xCC, 0xEB, 0xFE, 0x4C, 0x25, 0x28, 0xFB, 0x6C,
  0xDA, 0x7F, 0x61, 0x8E, 0x60, 0x9C, 0xBF, 0xFB, 0x6A, 0x2D, 0x30,
  0x02, 0x19, 0x8F, 0x73
};
//==========================================//

#define LOGI(fmt, ...) fibo_textTrace("[NTRIP_TASK][%s:%d] " fmt, __FUNCTION__, __LINE__, ##__VA_ARGS__)

static int tcp_connect(const char *host, int port)
{
    fibo_addrinfo_t *peer_addr = NULL;
    fibo_addrinfo_para paras = {host, port, AF_INET, NULL, NULL, &peer_addr, 10000};
    int ret = fibo_get_addrinfo(&paras);
    if (ret != 0 || peer_addr == NULL)
    {
        LOGI("DNS resolve failed for %s", host);
        return -1;
    }

    int sock = fibo_sock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0)
    {
        LOGI("Socket create failed");
        fibo_sock_freeaddrinfo(peer_addr);
        return -1;
    }

    ret = fibo_sock_connect_v2(sock, (struct sockaddr *)peer_addr->ai_addr, peer_addr->ai_addrlen);
    fibo_sock_freeaddrinfo(peer_addr);

    if (ret != 0)
    {
        LOGI("Connect failed to %s:%d", host, port);
        fibo_sock_close_v2(sock);
        return -1;
    }

    LOGI("Connected to %s:%d", host, port);
    return sock;
}

int app_socket_send(int sock, const uint8_t *data, uint32_t len)
{
    int ret = 0;
    uint32_t sent = 0;
    struct timeval tm = {0};
    fd_set wset;

    const uint8_t *send_data = (const uint8_t *)data;
    while (sent < len)
    {
        ret = (int)fibo_sock_send_v2(sock, &send_data[sent], len - sent, 0);
        LOGI("fibo_sock_send_v2 ret=%d length=%u", ret, (unsigned)(len - sent));
        if (ret < 0)
        {
            int ferr = fibo_get_socket_error();
#ifdef EWOULDBLOCK
            if ((EAGAIN == ferr) || (EWOULDBLOCK == ferr))
#else
            if (EAGAIN == ferr)
#endif
            {
                LOGI("wait send buffer ava");
                FD_ZERO(&wset);
                FD_SET(sock, &wset);
                tm.tv_sec = 1;
                tm.tv_usec = 0;
                fibo_sock_select(sock + 1, NULL, &wset, NULL, &tm);
            }
            else
            {
                LOGI("send data failed:%s %d send=%d len=%u", strerror(ferr), ferr, (int)(len - sent), len);
                ret = -1;
                return ret;
            }
        }
        else
        {
            sent += (uint32_t)ret;
            LOGI("try send:send=%ld", sent);
        }
    }

    return ret;
}

int app_socket_recv(int sock, uint8_t *data, uint32_t size, uint32_t *len)
{
    int iret = fibo_sock_recv_v2(sock, data, size, 0);
    if (iret > 0)
    {
        *len = iret;
        return APP_SOCKET_RESULT_SUCC;
    }
    else if (iret == 0)
    {
        LOGI("socket close sock=%d", sock);
        return APP_SOCKET_RESULT_DISCONNECTTED;
    }
    else
    {
        int ferr = fibo_get_socket_error();
#ifdef EWOULDBLOCK
        if ((EAGAIN == ferr) || (EWOULDBLOCK == ferr))
#else
        if (EAGAIN == ferr)
#endif
        {
            return APP_SOCKET_RESULT_READ_AGAIN;
        }
        else
        {
            LOGI("socket adnormal=%d", sock);
            return APP_SOCKET_RESULT_FAILED;
        }
    }
}

int app_socket_recv_fixed(int sock, uint8_t *data, uint32_t size, uint32_t *len, int32_t timeout)
{
    int ret = 0;
    uint32_t recvlen = 0;
    uint32_t recvtotallen = 0;
    uint64_t now_tick = fibo_get_sys_tick();
    int32_t timeoutleft = timeout;
    *len = 0;

    while (recvtotallen < size)
    {
        now_tick = fibo_get_sys_tick();

        recvlen = 0;
        ret = app_socket_recv(sock, data + recvtotallen, size - recvtotallen, &recvlen);
        if (ret == APP_SOCKET_RESULT_SUCC)
        {
            recvtotallen += recvlen;
            LOGI("recv total=%lu", (unsigned long)recvtotallen);
        }
        else if (ret == APP_SOCKET_RESULT_READ_AGAIN)
        {
            struct timeval tm = {0};
            fd_set rset;
            int ferr = fibo_get_socket_error();
            LOGI("wait recv buffer ava");
            FD_ZERO(&rset);
            FD_SET(sock, &rset);
            tm.tv_sec = 1;
            tm.tv_usec = 0;
            fibo_sock_select(sock + 1, &rset, NULL, NULL, &tm);
        }
        else
        {
            LOGI("recv fail");
            *len = recvtotallen;
            return ret;
        }

        if (timeout > 0)
        {
            timeoutleft = timeoutleft - ((fibo_get_sys_tick() - now_tick) / 1000);
            if (timeoutleft < 0)
            {
                LOGI("recv timeout %d", (int)timeout);
                *len = recvtotallen;
                return APP_SOCKET_RESULT_TIMEOUT;
            }
        }
    }

    *len = recvtotallen;
    return APP_SOCKET_RESULT_SUCC;
}

static int send_ntrip_header(int sock)
{
    // Prepare Basic Auth string
     char auth_string[128];
     int ret = -1;

    snprintf(auth_string, sizeof(auth_string), "%s:%s", username, password);

    unsigned char encoded_buffer[256];
    size_t actual_encoded_len = 0;
    fibo_base64_encode(encoded_buffer, sizeof(encoded_buffer), &actual_encoded_len,
                       (const unsigned char *)auth_string, strlen(auth_string));
    encoded_buffer[actual_encoded_len] = '\0';

            char header[1024];
            snprintf(header, sizeof(header),
                    "POST /%s HTTP/1.1\r\n"
                    "Host: %s:%d\r\n"
                    "Ntrip-Version: Ntrip/2.0\r\n"
                    "User-Agent: %s\r\n"
                    "Authorization: Basic %s\r\n"
                    "Ntrip-STR: %s\r\n"
                    "Connection: close\r\n"
                    "Transfer-Encoding: chunked\r\n",
                    mountPoint,
                    casterHost,
                    casterPort,
                    kServerAgent,
                    encoded_buffer,
                    ntripStr);

            // char header[512];
            // snprintf(header, sizeof(header),
            //         "PUT /%s HTTP/1.1\r\n"
            //         "Host: %s:%d\r\n"
            //         "Authorization: Basic %s\r\n"
            //         "User-Agent: curl/8.16.0\r\n"
            //         "Accept: */*\r\n"
            //         "\r\n",
            //         mountPoint,
            //         casterHost,
            //         casterPort,
            //         encoded_buffer);

    size_t header_len = strlen(header);

    ret = app_socket_send(sock, (const uint8_t *)header, (uint32_t)header_len);
    if (ret < 0)
    {
        LOGI("Failed to send header");
        return -1;
    }

    LOGI("Sent NTRIP header, starting RTCM streaming (no response wait needed)");
    
    /* RTK2Go caster accepts PUT immediately; start streaming RTCM data.
     * The caster will respond with SOURCETABLE 200 OK after receiving data.
     * We proceed without waiting for explicit 200 response.
     */
    return 0;
}

//================ NTRIP CLIENT HEADER =================//
static int send_ntrip_get_header(int sock)
{
    // Prepare Basic Auth
    char auth_string[128];
    snprintf(auth_string, sizeof(auth_string), "%s:%s", username, password);

    unsigned char encoded_buffer[256];
    size_t actual_encoded_len = 0;
    fibo_base64_encode(encoded_buffer, sizeof(encoded_buffer), &actual_encoded_len,
                       (const unsigned char *)auth_string, strlen(auth_string));
    encoded_buffer[actual_encoded_len] = '\0';

    // NTRIP GET request header
    char header[512];
    snprintf(header, sizeof(header),
             "GET /%s HTTP/1.0\r\n"
             "User-Agent: NTRIP FibocomClient/1.0\r\n"
             "Authorization: Basic %s\r\n"
             "\r\n",
             mountPoint, encoded_buffer);

    size_t header_len = strlen(header);
    int ret = fibo_sock_send_v2(sock, header, header_len, 0);
    if (ret < 0)
    {
        LOGI("Failed to send NTRIP GET header");
        return -1;
    }

    LOGI("Sent NTRIP GET header:\r\n%s", header);
    return 0;
}

static int wait_for_ntrip_response(int sock)
{
    char resp[512] = {0};
    int len = fibo_sock_recv_v2(sock, (uint8_t *)resp, sizeof(resp) - 1, 0);
    fibo_textTrace("Check: enterd in to wait for ntrip response function");

    if (len <= 0)
    {
        LOGI("Failed to read response from caster");
        fibo_textTrace("Check: enterd in to len <=0 condition in wait for ntrip method");
        return -1;
    }

    resp[len] = '\0';
    LOGI("Response:\r\n%s", resp);

    if (strstr(resp, "ICY 200 OK") || strstr(resp, "HTTP/1.0 200 OK"))
    {
        LOGI("Caster accepted connection - starting RTCM stream");
        fibo_textTrace("Check: enterd wait for success condition");
        return 0;
    }
    else
    {
        LOGI("Caster rejected connection or returned sourcetable");
        fibo_textTrace("Check: enterd in to else of wait for ntrip response method");
        return -1;
    }
}

//================ RTCM READER LOOP =================//
static void receive_rtcm_loop(int sock)
{
    uint8_t buf[RTCM_BUF_SIZE];
    LOGI("Receiving RTCM data...");

    while (1)
    {
        int len = fibo_sock_recv_v2(sock, buf, sizeof(buf), 0);
        if (len > 0)
        {
            LOGI("Received %d bytes RTCM", len);

            // Forward to GNSS UART
            //fibo_uart_write(UART_PORT, buf, len);

            // Optional: print RTCM bytes in hex for debugging
            for (int i = 0; i < len; i++)
                fibo_textTrace("%02X ", buf[i]);
        }
        else if (len == 0)
        {
            LOGI("Caster closed connection");
            break;
        }
        else
        {
            int ferr = fibo_get_socket_error();
#ifdef EWOULDBLOCK
            if ((EAGAIN == ferr) || (EWOULDBLOCK == ferr))
#else
            if (EAGAIN == ferr)
#endif
            {
                fibo_taskSleep(100);
                continue;
            }
            else
            {
                LOGI("Socket recv error: %s (%d)", strerror(ferr), ferr);
                break;
            }
        }
    }
}


static void send_rtcm_loop(int sock)
{
    uint8_t buf[RTCM_BUF_SIZE];
    int rtcm_len;
    uint32_t total_sent = 0;
    uint64_t last_sent_ms;
    int count = 0;

    while (1)
    {
      //  rtcm_len = fibo_uart_read(UART_PORT, buf, sizeof(buf));
        rtcm_len = sizeof(kExampleData);
        if (rtcm_len > 0)
        {
            int ret = fibo_sock_send_v2(sock, kExampleData, sizeof(kExampleData), 0);
            LOGI("Sent %d bytes send ret=%d", rtcm_len, ret);
            fibo_textTrace(" UART: send_rtcm_loop TESTING %d",ret);
            count++;
            fibo_taskSleep(100);
        }
        else
        {
            fibo_taskSleep(50);
        }

        if(count >=10)
        {
            LOGI("Sent total %u bytes, exiting", total_sent);
            break;
        }

    }
}


// void send_rtcm_loop(int sock)
// {
//     while (1)
//     {
//         /* Wait for UART data */
//         fibo_sem_wait(uart_sem);

//         fibo_textTrace(" UART: send_rtcm_loop TESTING %d",uart_len);

//         if (uart_len > 0)
//         {
//             fibo_sock_send_v2(sock, uart_buf, uart_len, 0);
//             uart_len = 0;

//             for (int i = 0; i < uart_len; i++)
//                 fibo_textTrace(" UART: send_rtcm_loop %02X ", uart_buf[i]);
//         }
//     }
// }

void ntrip_task()
{
    LOGI("Starting NTRIP base station");

    // Init UART for GNSS input
    fibo_textTrace("Check: enterd in to ntrip_task fuctiion");
    int sock = tcp_connect(casterHost, casterPort);
    if (sock < 0)
    {
        fibo_textTrace("Check: enterd in to ntrip_task fuctiion if (sock <0) condition");
        LOGI("Socket connect failed");
    }

    if (send_ntrip_header(sock) == 0)
    {
        LOGI("NTRIP caster accepted connection");
        fibo_textTrace("Check: enterd in to ntrip_task fuctions if (send_ntrip_header) condition");

        if (wait_for_ntrip_response(sock) == 0)
        {
            fibo_textTrace("Check: enterd in to ntrip_task fuctions if (send_ntrip_header) condition and id (wait for_inrip condition)");
            send_rtcm_loop(sock);
        }

        
    }

 
    // if (send_ntrip_get_header(sock) == 0)
    // {
    //     if (wait_for_ntrip_response(sock) == 0)
    //     {
    //         receive_rtcm_loop(sock);
    //     }
    // }

    LOGI("Closing socket");

    fibo_sock_close_v2(sock);
}
