

#define OSI_LOG_TAG OSI_MAKE_LOG_TAG('H', 'T', 'T', 'P')

#include "fibo_opencpu.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include <stdint.h>
#include "ntrip_http.h"
#include "oc_gprs.h"

	
HTTP_STATUS_TYPE_ agnss_http_download_status=HTTP_DEFAULT_STA;
static UINT32 http_sem;

static void cb_http_response_handle(void *pHttpParam, INT8 *data, INT32 len)
{
    fibo_taskSleep(1000);
    fibo_http_response_status_line((oc_http_param_t *)pHttpParam);

    fibo_textTrace("ntrip_http: @@@ HTTP response code          : %d\r\n", ((oc_http_param_t *)pHttpParam)->respCode);
    fibo_textTrace("ntrip_http: @@@ HTTP response version       : %s\r\n", ((oc_http_param_t *)pHttpParam)->respVersion);
    fibo_textTrace("ntrip_http: @@@ HTTP response reason phrase : %s\r\n", ((oc_http_param_t *)pHttpParam)->respReasonPhrase);

    fibo_textTrace("ntrip_http: @@@ HTTP Recive Data : %d %s", len, data);
}

static void cb_http_header_handle(const UINT8 *name, const UINT8 *value)
{
    fibo_textTrace("ntrip_http: http Header callback: %s : %s\r\n", name, value);
}

//post save file    有些服务器不支持此方式    建议用get

void http_sem_signal(void)
{
    fibo_sem_signal(http_sem);
}

void ntrip_server_send(void)
{
    const char *caster_url = "http://rtk2go.com:2101/MYBASE01";
    const char *username = "deepak@nvzen.tech";
    const char *password = "MyBase123";

    /* RTCM binary data from GNSS base */
    //uint8_t rtcm_data[512];
    uint8_t rtcm_data[] = {
    0xD3, 0x00, 0x13,        // RTCM message header (0xD3)
    0x43, 0x20, 0x01, 0x02,  // Message ID + payload (dummy)
    0x03, 0x04, 0x05, 0x06,
    0x07, 0x08, 0x09, 0x0A,
    0x0B, 0x0C, 0x0D, 0x0E,
    0x0F, 0x10, 0x11, 0x12,
    0x13, 0x14, 0x15, 0x16
 };

    int rtcm_len = 0;

    const char *original_string = "deepak@nvzen.tech:MyBase123";
    size_t original_len = strlen(original_string);
    fibo_textTrace("ntrip_http: original_string is %d",original_len);
    size_t encoded_len = 4 * ( (original_len + 2) / 3) + 16;
    fibo_textTrace("ntrip_http: encoded_len is %d",encoded_len);
    unsigned char encoded_buffer[encoded_len + 1];
    size_t actual_encoded_len = 0;

    // Create a semaphore for HTTP operations
       http_sem = fibo_sem_new(0);

    /* Build Authorization header */
    fibo_base64_encode(encoded_buffer, encoded_len, &actual_encoded_len, (const unsigned char *)original_string, original_len);

    char headers[512];
    snprintf(headers, sizeof(headers),
             "POST /MOUNTPOINT HTTP/1.0\r\n"
             "User-Agent: NTRIP Server/1.0\r\n"
             "Authorization: Basic %s\r\n"
             "Connection: close\r\n"
             "Content-Type: application/octet-stream\r\n"
             "\r\n",
             encoded_buffer);

    oc_http_param_t *pstHttpParam = fibo_http_new();
    pstHttpParam->timeout = 30;
    pstHttpParam->enHttpReadMethod = OC_USER_CALLBACK;
    pstHttpParam->respCode = 500;

    memset(pstHttpParam->url, 0, sizeof(pstHttpParam->url));
    strncpy((char *)pstHttpParam->url, caster_url, strlen(caster_url));

    fibo_textTrace("ntrip_http: Connecting to NTRIP caster (Server Mode)...");
    rtcm_len = sizeof(rtcm_data) / sizeof(rtcm_data[0]);

    // while (1)
    // {
        /* Read RTCM data from UART connected to GNSS base receiver */
       // rtcm_len = fibo_uart_read(1, rtcm_data, sizeof(rtcm_data));  // example UART1
        if (rtcm_len > 0)
        {
            int ret = fibo_http_post(pstHttpParam, rtcm_data, (uint8_t *)headers);
            fibo_textTrace("ntrip_http: Sent %d bytes RTCM data, ret=%d", rtcm_len, ret);
        }
        fibo_taskSleep(100);
    // }

    fibo_http_delete(pstHttpParam);
}

static void ntrip_read_body_cb(void *pHttpParam, int8_t *data, int32_t len)
{
    // This callback runs every time RTCM data arrives
   // Forward to GNSS receiver on UART2
}


void ntrip_client_receive(void)
{
    const char *caster_url = "http://rtk2go.com:2101/MYBASE01";
    const char *mountpoint  = "MYBASE01";  // must match your registered mountpoint
    const char *username    = "deepak@nvzen.tech";
    const char *password    = "MyBase123";

    // Prepare Basic Auth string
    char auth_string[128];
    snprintf(auth_string, sizeof(auth_string), "%s:%s", username, password);

    unsigned char encoded_buffer[256];
    size_t actual_encoded_len = 0;
    fibo_base64_encode(encoded_buffer, sizeof(encoded_buffer), &actual_encoded_len,
                       (const unsigned char *)auth_string, strlen(auth_string));
    encoded_buffer[actual_encoded_len] = '\0';

    // Build proper NTRIP GET header
    char headers[512];
    snprintf(headers, sizeof(headers),
        "GET /%s HTTP/1.0\r\n"
        "User-Agent: NTRIP Client/1.0\r\n"
        "Authorization: Basic %s\r\n"
        "Accept: */*\r\n"
        "Connection: close\r\n"
        "\r\n",
        mountpoint, encoded_buffer);

    fibo_http_read_body_callback(ntrip_read_body_cb);
    fibo_http_read_header_callback(cb_http_header_handle);

    oc_http_param_t *pstHttpParam = fibo_http_new();
    pstHttpParam->timeout = 120;  // longer timeout for stream
    pstHttpParam->respCode = 500;
    pstHttpParam->enHttpReadMethod = OC_USER_CALLBACK;

    strncpy((char *)pstHttpParam->url, caster_url, sizeof(pstHttpParam->url)-1);

    fibo_textTrace("ntrip_http: Connecting to %s ...", caster_url);
    int ret = fibo_http_get(pstHttpParam, (uint8_t *)headers);

    if (ret == 0)
    {
        fibo_textTrace("ntrip_http: Connected successfully, waiting for RTCM stream...");
        fibo_sem_wait(http_sem); // wait for continuous stream callback
    }
    else
    {
        fibo_textTrace("ntrip_http: Connection failed, ret=%d", ret);
    }

    fibo_http_delete(pstHttpParam);
}