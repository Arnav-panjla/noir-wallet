/* NOIR wallet — TinyUSB HID class callbacks.
 *
 * One 64-byte report per message. TinyUSB 0.17 delivers host->device OUT
 * reports through tud_hid_set_report_cb(HID_REPORT_TYPE_OUTPUT); device->host
 * sends go out via tud_hid_n_report() when tud_hid_n_ready().
 *
 * The callback only copies the report into the HAL-free protocol queue.
 */

#include "tusb.h"
#include "usb_descriptors.h"
#include "hid_proto.h"

/* Host requested a report via control transfer — unused. */
uint16_t tud_hid_get_report_cb(uint8_t itf, uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen) {
    (void)itf; (void)report_id; (void)report_type; (void)buffer; (void)reqlen;
    return 0;
}

/* Host -> device: copy one interrupt OUT report into the protocol queue. */
void tud_hid_set_report_cb(uint8_t itf, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize) {
    (void)itf; (void)report_id;
    if (report_type != HID_REPORT_TYPE_OUTPUT) return;
    hid_proto_enqueue(buffer, bufsize);
}
