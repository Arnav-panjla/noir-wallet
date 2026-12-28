#include "hid_proto.h"

#include <string.h>

static uint8_t  q_report[HID_PROTO_REPORT_LEN];
static uint16_t q_len;
static int      q_full;
static int      q_overflow;

static uint8_t  reply[HID_PROTO_REPORT_LEN];
static int      reply_ready;

static int      account_open;
static uint8_t  addr[HID_PROTO_ADDR_LEN];
static uint8_t  generation;

static int      pending;
static uint16_t pending_id;
static uint32_t pending_since;
static int      center_held;
static int      ignore_held;
static int      armed;

static void wipe_addr(void) {
    memset(addr, 0, sizeof addr);
}

static void fill_header(uint8_t *out, uint8_t cmd, uint16_t req_id,
                        uint8_t status, uint8_t plen) {
    memset(out, 0, HID_PROTO_REPORT_LEN);
    out[0] = HID_PROTO_VERSION;
    out[1] = cmd;
    out[2] = (uint8_t)(req_id & 0xFFu);
    out[3] = (uint8_t)((req_id >> 8) & 0xFFu);
    out[4] = status;
    out[5] = plen;
}

static void queue_reply(uint8_t cmd, uint16_t req_id, uint8_t status,
                        const uint8_t *payload, uint8_t plen) {
    fill_header(reply, cmd, req_id, status, plen);
    if (payload && plen) {
        memcpy(reply + 6, payload, plen);
    }
    reply_ready = 1;
}

static void queue_error(uint16_t req_id, uint8_t status) {
    queue_reply(HID_CMD_ERROR, req_id, status, 0, 0);
}

static uint8_t session_status(void) {
    if (pending) return HID_ST_PENDING;
    if (account_open) return HID_ST_READY;
    return HID_ST_NO_ACCOUNT;
}

static void clear_pending(void) {
    pending = 0;
    pending_id = 0;
    pending_since = 0;
    ignore_held = 0;
    armed = 0;
}

static void start_pending(uint16_t req_id, uint32_t now_ms) {
    pending = 1;
    pending_id = req_id;
    pending_since = now_ms;
    ignore_held = center_held ? 1 : 0;
    armed = 0;
}

static int request_expired(uint32_t now_ms) {
    return pending && (uint32_t)(now_ms - pending_since) >= HID_PROTO_TIMEOUT_MS;
}

static void expire_pending(uint8_t status) {
    uint16_t id = pending_id;
    clear_pending();
    queue_error(id, status);
}

/* Timeout and a missing account beat an unsent Status reply. */
static void expire_if_needed(uint32_t now_ms) {
    if (pending && !account_open) {
        expire_pending(HID_ST_CANCELLED);
        return;
    }
    if (request_expired(now_ms)) {
        expire_pending(HID_ST_TIMEOUT);
    }
}

static int unused_nonzero(const uint8_t *r, uint8_t plen) {
    for (int i = 6 + plen; i < HID_PROTO_REPORT_LEN; i++) {
        if (r[i] != 0) return 1;
    }
    return 0;
}

static void handle_report(uint32_t now_ms) {
    const uint8_t *r = q_report;
    uint16_t req_id;
    uint8_t cmd;
    uint8_t plen;

    if (q_len != HID_PROTO_REPORT_LEN) {
        queue_error(0, HID_ST_MALFORMED_BUSY);
        return;
    }

    req_id = (uint16_t)r[2] | ((uint16_t)r[3] << 8);
    cmd = r[1];
    plen = r[5];

    if (r[0] != HID_PROTO_VERSION || plen > HID_PROTO_PAYLOAD_MAX ||
        unused_nonzero(r, plen)) {
        queue_error(req_id, HID_ST_MALFORMED_BUSY);
        return;
    }

    if (cmd != HID_CMD_STATUS && cmd != HID_CMD_REQUEST_ADDR &&
        cmd != HID_CMD_CANCEL) {
        queue_error(req_id, HID_ST_MALFORMED_BUSY);
        return;
    }

    /* Status / Request / Cancel carry no payload. */
    if (plen != 0) {
        queue_error(req_id, HID_ST_MALFORMED_BUSY);
        return;
    }

    if (cmd == HID_CMD_STATUS) {
        uint8_t gen = generation;
        queue_reply(HID_CMD_STATUS_RSP, req_id, session_status(), &gen, 1);
        return;
    }

    if (cmd == HID_CMD_CANCEL) {
        if (!pending) {
            queue_error(req_id, HID_ST_NO_PENDING);
            return;
        }
        clear_pending();
        queue_error(req_id, HID_ST_CANCELLED);
        return;
    }

    /* Request address */
    if (pending) {
        queue_error(req_id, HID_ST_MALFORMED_BUSY);
        return;
    }
    if (!account_open) {
        queue_error(req_id, HID_ST_NO_ACCOUNT);
        return;
    }
    start_pending(req_id, now_ms);
}

void hid_proto_init(void) {
    memset(q_report, 0, sizeof q_report);
    q_len = 0;
    q_full = 0;
    q_overflow = 0;
    memset(reply, 0, sizeof reply);
    reply_ready = 0;
    account_open = 0;
    wipe_addr();
    generation = 0;
    center_held = 0;
    clear_pending();
}

void hid_proto_enqueue(const uint8_t *report, uint16_t len) {
    if (q_full) {
        q_overflow = 1;
        return;
    }
    memset(q_report, 0, sizeof q_report);
    q_len = len;
    if (report && len) {
        uint16_t n = len > HID_PROTO_REPORT_LEN ? HID_PROTO_REPORT_LEN : len;
        memcpy(q_report, report, n);
        if (len > HID_PROTO_REPORT_LEN) q_len = len;
    }
    q_full = 1;
}

void hid_proto_set_session(int open, const uint8_t *addr20) {
    int now_open = (open && addr20) ? 1 : 0;
    /* Increment on each closed-to-open transition, including reopen. */
    if (now_open && !account_open) {
        generation++;
    }
    account_open = now_open;
    if (account_open) {
        memcpy(addr, addr20, HID_PROTO_ADDR_LEN);
    } else {
        wipe_addr();
    }
}

void hid_proto_set_center_held(int held) {
    center_held = held ? 1 : 0;
}

void hid_proto_tick(uint32_t now_ms) {
    /* Expire before draining the queue or honouring a busy IN endpoint.
     * Status traffic and an unsent reply must never postpone the deadline. */
    expire_if_needed(now_ms);

    /* Hold the inbound queue until the previous reply is taken so a later
     * Status poll cannot overwrite an address or error report. */
    if (reply_ready) return;

    if (q_full) {
        handle_report(now_ms);
        q_full = 0;
        q_len = 0;
        memset(q_report, 0, sizeof q_report);
    }
    if (q_overflow && !reply_ready) {
        q_overflow = 0;
        queue_error(0, HID_ST_MALFORMED_BUSY);
    }

    expire_if_needed(now_ms);
}

void hid_proto_on_event(hid_proto_ev_t ev, uint32_t now_ms) {
    expire_if_needed(now_ms);

    if (!pending) {
        if (ev == HID_EV_CENTER_PRESS) center_held = 1;
        if (ev == HID_EV_CENTER_RELEASE) center_held = 0;
        return;
    }

    switch (ev) {
    case HID_EV_LEFT_PRESS:
        expire_pending(HID_ST_REJECTED);
        break;
    case HID_EV_CENTER_PRESS:
        center_held = 1;
        if (ignore_held) return;
        armed = 1;
        break;
    case HID_EV_CENTER_RELEASE:
        center_held = 0;
        if (ignore_held) {
            ignore_held = 0;
            armed = 0;
            return;
        }
        armed = 0; /* tap never approves */
        break;
    case HID_EV_CENTER_LONG:
        if (ignore_held || !armed) return;
        if (request_expired(now_ms)) {
            expire_pending(HID_ST_TIMEOUT);
            return;
        }
        {
            uint16_t id = pending_id;
            uint8_t out_addr[HID_PROTO_ADDR_LEN];
            memcpy(out_addr, addr, HID_PROTO_ADDR_LEN);
            clear_pending();
            queue_reply(HID_CMD_ADDR_RSP, id, HID_ST_READY, out_addr,
                        HID_PROTO_ADDR_LEN);
            memset(out_addr, 0, sizeof out_addr);
        }
        break;
    }
}

void hid_proto_session_end(void) {
    int was_pending = pending;
    uint16_t id = pending_id;

    account_open = 0;
    wipe_addr();
    reply_ready = 0;
    memset(reply, 0, sizeof reply);
    clear_pending();
    if (was_pending) {
        queue_error(id, HID_ST_CANCELLED);
    }
}

void hid_proto_usb_unmount(void) {
    q_full = 0;
    q_overflow = 0;
    q_len = 0;
    memset(q_report, 0, sizeof q_report);
    reply_ready = 0;
    memset(reply, 0, sizeof reply);
    account_open = 0;
    wipe_addr();
    clear_pending();
}

int hid_proto_pending(void) {
    return pending;
}

int hid_proto_peek_reply(uint8_t out[HID_PROTO_REPORT_LEN]) {
    if (!reply_ready || !out) return 0;
    memcpy(out, reply, HID_PROTO_REPORT_LEN);
    return 1;
}

int hid_proto_take_reply(uint8_t out[HID_PROTO_REPORT_LEN]) {
    if (!hid_proto_peek_reply(out)) return 0;
    reply_ready = 0;
    memset(reply, 0, sizeof reply);
    return 1;
}
