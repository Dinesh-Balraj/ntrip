#ifndef ZED_F9P_H
#define ZED_F9P_H


#include <stdint.h>
#include <stdbool.h>

// UBX protocol constants
#define UBX_SYNC_CHAR1 0xB5
#define UBX_SYNC_CHAR2 0x62

#define UBX_CLASS_CFG  0x06
#define UBX_CFG_PRT    0x00

#define UBX_PORT_UART1 1

#define UBX_MAX_PAYLOAD_SIZE 256

typedef struct {
    uint8_t cls;
    uint8_t id;
    uint16_t len;
    uint8_t payload[UBX_MAX_PAYLOAD_SIZE];
    uint8_t ckA;
    uint8_t ckB;
} ubx_packet_t;

// Status codes (similar to sfe_ublox_status_e)
typedef enum {
    UBX_STATUS_SUCCESS = 0,
    UBX_STATUS_TIMEOUT,
    UBX_STATUS_NACK,
    UBX_STATUS_FAIL
} ubx_status_t;

// UART abstraction for MC661
int uart_write(const uint8_t *data, int len);
int uart_read(uint8_t *data, int max_len, int timeout_ms);

bool ublox_begin(void);
bool ublox_is_connected(uint16_t timeout_ms);
ubx_status_t ublox_send_command(ubx_packet_t *pkt, uint16_t timeout_ms);
bool ublox_get_port_settings(uint8_t port_id, uint16_t timeout_ms);

#endif /* ZED_F9P_H */