#include "fibo_opencpu.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "zed_f9p.h"

int port = 2;

void uart_recv(hal_uart_port_t uart_port, UINT8 *data, UINT16 len, void *arg)
{
    fibo_textTrace("uartapi recv uart_port=%d len=%d, data=%s", uart_port, len, (char *)data);
}

int uart_write(const uint8_t *data, int len)
{
    int port = 2; // Assuming UART2 is used for GNSS
    return fibo_hal_uart_put(port, (UINT8 *)data, (UINT32)len);
}

int init_uart_com(void)
{
    int ret=-1;
    hal_uart_config_t drvcfg = {0};
    drvcfg.baud = 115200;
    drvcfg.parity = HAL_UART_NO_PARITY;
    drvcfg.data_bits = HAL_UART_DATA_BITS_8;
    drvcfg.stop_bits = HAL_UART_STOP_BITS_1;
    drvcfg.rx_buf_size = UART_RX_BUF_SIZE;
    drvcfg.tx_buf_size = UART_TX_BUF_SIZE;

    fibo_gpio_mode_set(50, 1); 
    fibo_gpio_mode_set(51, 1);

    ret = fibo_hal_uart_init(port, &drvcfg, uart_recv, NULL);
    if(ret != 0)
    {
        fibo_textTrace("uart init failed");
    }

    return ret;
}

// --------------------------------------------
// Helper: Calculate UBX checksum
// --------------------------------------------
static void ublox_calc_checksum(ubx_packet_t *pkt)
{
    uint8_t ckA = 0, ckB = 0;
    ckA += pkt->cls;
    ckB += ckA;
    ckA += pkt->id;
    ckB += ckA;
    ckA += (pkt->len & 0xFF);
    ckB += ckA;
    ckA += (pkt->len >> 8);
    ckB += ckA;
    for (int i = 0; i < pkt->len; i++) {
        ckA += pkt->payload[i];
        ckB += ckA;
    }
    pkt->ckA = ckA;
    pkt->ckB = ckB;
}
// --------------------------------------------
// Initialize GNSS communication
// --------------------------------------------
bool ublox_begin(void)
{
    // On MC661, ensure UART is opened/configured elsewhere.
    // This just clears the buffer if necessary.
    uint8_t dummy[64];
    while (uart_read(dummy, sizeof(dummy), 10) > 0);
    return true;
}

// --------------------------------------------
// Send UBX packet over UART
// --------------------------------------------
static void ublox_send_serial_command(ubx_packet_t *pkt)
{
    uint8_t header[6];
    header[0] = UBX_SYNC_CHAR1;
    header[1] = UBX_SYNC_CHAR2;
    header[2] = pkt->cls;
    header[3] = pkt->id;
    header[4] = pkt->len & 0xFF;
    header[5] = pkt->len >> 8;

    uart_write(header, 6);
    uart_write(pkt->payload, pkt->len);
    uart_write(&pkt->ckA, 1);
    uart_write(&pkt->ckB, 1);
}

// --------------------------------------------
// Wait for ACK/response (simplified UBX polling)
// --------------------------------------------
static ubx_status_t ublox_wait_for_ack(uint8_t cls_id, uint8_t msg_id, uint16_t timeout_ms)
{
    uint8_t buffer[64];
    int len = uart_read(buffer, sizeof(buffer), timeout_ms);
    if (len <= 0)
        return UBX_STATUS_TIMEOUT;

    // Look for ACK/NACK structure
    for (int i = 0; i < len - 9; i++) {
        if (buffer[i] == UBX_SYNC_CHAR1 && buffer[i + 1] == UBX_SYNC_CHAR2) {
            uint8_t msgClass = buffer[i + 2];
            uint8_t msgId = buffer[i + 3];
            if (msgClass == 0x05) { // ACK class
                if (buffer[i + 4] == 2 && buffer[i + 5] == 0) { // len = 2
                    uint8_t ackedCls = buffer[i + 6];
                    uint8_t ackedId = buffer[i + 7];
                    if (msgId == 0x01 && ackedCls == cls_id && ackedId == msg_id)
                        return UBX_STATUS_SUCCESS;
                    if (msgId == 0x00 && ackedCls == cls_id && ackedId == msg_id)
                        return UBX_STATUS_NACK;
                }
            }
        }
    }

    return UBX_STATUS_FAIL;
}

// --------------------------------------------
// Send UBX command (UART only)
// --------------------------------------------
ubx_status_t ublox_send_command(ubx_packet_t *pkt, uint16_t timeout_ms)
{
    ublox_calc_checksum(pkt);
    ublox_send_serial_command(pkt);
    return ublox_wait_for_ack(pkt->cls, pkt->id, timeout_ms);
}

// --------------------------------------------
// Poll CFG-PRT (UART port settings)
// --------------------------------------------
bool ublox_get_port_settings(uint8_t port_id, uint16_t timeout_ms)
{
    ubx_packet_t pkt;
    memset(&pkt, 0, sizeof(pkt));

    pkt.cls = UBX_CLASS_CFG;
    pkt.id  = UBX_CFG_PRT;
    pkt.len = 1;
    pkt.payload[0] = port_id;

    ubx_status_t result = ublox_send_command(&pkt, timeout_ms);
    return (result == UBX_STATUS_SUCCESS);
}

// --------------------------------------------
// Check module connectivity
// --------------------------------------------
bool ublox_is_connected(uint16_t timeout_ms)
{
    return ublox_get_port_settings(UBX_PORT_UART1, timeout_ms);
}