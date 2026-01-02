/* Copyright (C) 2022 FIBOCOM Technologies Limited and/or its affiliates("FIBOCOM").
 * All rights reserved.
 *
 * This software is supplied "AS IS" without any warranties.
 * FIBOCOM assumes no responsibility or liability for the use of the software,
 * conveys no license or title under any patent, copyright, or mask work
 * right to the product. FIBOCOM reserves the right to make changes in the
 * software without notification.  FIBOCOM also make no representation or
 * warranty that such application will be suitable for the specified use
 * without further testing or modification.
 */


#define OSI_LOG_TAG OSI_MAKE_LOG_TAG('M', 'Y', 'A', 'P')
#include "fibo_opencpu.h"

#include "osi_log.h"
#include "osi_api.h"
#include "oc_gnss.h"
#include "ntrip_http.h"


static void prvInvokeGlobalCtors(void)
{
    extern void (*__init_array_start[])();
    extern void (*__init_array_end[])();

    size_t count = __init_array_end - __init_array_start;
    for (size_t i = 0; i < count; ++i)
        __init_array_start[i]();
}

void user_signal_process(GAPP_SIGNAL_ID_T sig, va_list arg)
{

    switch (sig)
    {
    case GAPP_SIG_HTTP_REQUEST_END:
    {
        http_sem_signal();
        fibo_textTrace("ntrip_task: request finish sig: %d",sig);
    }
        break;

    case GAPP_SIG_HTTP_REQUEST_ERROR:
    {
        http_sem_signal();
        fibo_textTrace("ntrip_task request error sig: %d",sig);
    }
        break;

    case GAPP_SIG_HTTP_REQUEST_CONNECT:
        fibo_textTrace("ntrip_task request connect sig: %d",sig);
        break;

    case GAPP_SIG_HTTP_REQUEST_RES:
        fibo_textTrace("ntrip_task request res sig: %d",sig);
        break;

    default:
        break;
    }
    fibo_taskSleep(100);
}

static void at_res_callback(UINT8 *buf, UINT16 len)
{

    OSI_PRINTFI("FIBO <--%xs", buf);

}

static FIBO_CALLBACK_T user_callback =
    {
        .at_resp = at_res_callback,
        .fibo_signal = user_signal_process};

static void ntrip_thread_entry(void *param)
{
    fibo_textTrace("ntrip_task: application thread enter, param 0x%x", param);

    reg_info_t reg_info;
    fibo_pdp_profile_t pdp_profile;

    memset(&pdp_profile, 0, sizeof(fibo_pdp_profile_t));
    pdp_profile.cid = 1;
    memcpy(pdp_profile.nPdpType, "IP", strlen("IP"));
    fibo_textTrace("Check: befor network check loop method");
    while(1)
    {
        fibo_reg_info_get(&reg_info, 0);
        fibo_taskSleep(1000);
        fibo_textTrace("ntrip_task1: [%s-%d]", __FUNCTION__, __LINE__);
        if (reg_info.nStatus == 1)
        {
            //ipv4
            fibo_pdp_active(1, &pdp_profile, 0);
            fibo_taskSleep(3000);
            break;
        }
    }

    //ntrip_server_send();
    // fibo_taskSleep(2000);
    // ntrip_client_receive();


    fibo_textTrace("Check: befor ntrip task method");
    ntrip_task();   
    fibo_textTrace("Check: after ntrip task method");

    
    while(1)
    {
        fibo_taskSleep(1000);
    }

    fibo_thread_delete();
}

void *appimg_enter(void *param)
{
    fibo_textTrace("ntrip_task: application image enter, param 0x%x", param);
    prvInvokeGlobalCtors();
    fibo_thread_create(ntrip_thread_entry, "mythread", 409600, NULL, OSI_PRIORITY_NORMAL);
    return (void *)&user_callback;
}

void appimg_exit(void)
{
    fibo_textTrace("application image exit");
}


