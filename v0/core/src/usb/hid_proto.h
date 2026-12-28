#ifndef HID_PROTO_H
#define HID_PROTO_H

#include <stdint.h>

/* HAL-free Noir HID protocol. One 64-byte report per message.
 * HID callback only copies a report into the queue; the main loop ticks. */

#define HID_PROTO_REPORT_LEN  64
#define HID_PROTO_VERSION     2
#define HID_PROTO_TIMEOUT_MS  30000u
#define HID_PROTO_ADDR_LEN    20
#define HID_PROTO_PAYLOAD_MAX 58

#define HID_CMD_STATUS        0x01
#define HID_CMD_REQUEST_ADDR  0x02
#define HID_CMD_CANCEL        0x03
#define HID_CMD_STATUS_RSP    0x81
#define HID_CMD_ADDR_RSP      0x82
#define HID_CMD_ERROR         0x83

#define HID_ST_NO_ACCOUNT     0x00
#define HID_ST_READY          0x01
#define HID_ST_PENDING        0x02
#define HID_ST_REJECTED       0x03
#define HID_ST_CANCELLED      0x04
#define HID_ST_TIMEOUT        0x05
#define HID_ST_MALFORMED_BUSY 0x06
#define HID_ST_NO_PENDING     0x07

typedef enum {
    HID_EV_LEFT_PRESS = 1,
    HID_EV_CENTER_PRESS,
    HID_EV_CENTER_RELEASE,
    HID_EV_CENTER_LONG
} hid_proto_ev_t;

void hid_proto_init(void);

/* Copy one host report. Safe to call from the HID callback. */
void hid_proto_enqueue(const uint8_t *report, uint16_t len);

void hid_proto_set_session(int account_open, const uint8_t *addr20);
void hid_proto_set_center_held(int held);

/* Drain the queue, expire a pending request, and drop a request if the
 * account session is gone. */
void hid_proto_tick(uint32_t now_ms);

void hid_proto_on_event(hid_proto_ev_t ev, uint32_t now_ms);

/* Session end or idle timeout while USB is still up. */
void hid_proto_session_end(void);

/* USB unmount: clear pending state. Host is gone, so no reply is queued. */
void hid_proto_usb_unmount(void);

int hid_proto_pending(void);
int hid_proto_peek_reply(uint8_t out[HID_PROTO_REPORT_LEN]);
int hid_proto_take_reply(uint8_t out[HID_PROTO_REPORT_LEN]);

#endif
