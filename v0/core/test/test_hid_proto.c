#include <stdio.h>
#include <string.h>
#include "hid_proto.h"

static int failures = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("PASS  %s\n", name); \
    else { printf("FAIL  %s\n", name); failures++; } \
} while (0)

static const uint8_t TEST_ADDR[20] = {
    0xf3, 0x9f, 0xd6, 0xe5, 0x1a, 0xad, 0x88, 0xf6, 0xf4, 0xce,
    0x6a, 0xb8, 0x82, 0x72, 0x79, 0xcf, 0xff, 0xb9, 0x22, 0x66
};

static void fill_cmd(uint8_t *r, uint8_t cmd, uint16_t id) {
    memset(r, 0, HID_PROTO_REPORT_LEN);
    r[0] = HID_PROTO_VERSION;
    r[1] = cmd;
    r[2] = (uint8_t)(id & 0xFFu);
    r[3] = (uint8_t)(id >> 8);
}

static uint32_t ev_now;

static int take(uint8_t *out) {
    return hid_proto_take_reply(out);
}

static void boot_ready(void) {
    hid_proto_init();
    hid_proto_set_session(1, TEST_ADDR);
    hid_proto_set_center_held(0);
    ev_now = 0;
}

static void boot_empty(void) {
    hid_proto_init();
    hid_proto_set_session(0, 0);
    hid_proto_set_center_held(0);
    ev_now = 0;
}

static void tick_at(uint32_t now) {
    ev_now = now;
    hid_proto_tick(now);
}

static void send_and_tick(const uint8_t *r, uint16_t len, uint32_t now) {
    hid_proto_enqueue(r, len);
    tick_at(now);
}

static void on_ev(hid_proto_ev_t ev) {
    hid_proto_on_event(ev, ev_now);
}

static void on_ev_at(hid_proto_ev_t ev, uint32_t now) {
    ev_now = now;
    hid_proto_on_event(ev, now);
}

int main(void) {
    uint8_t req[HID_PROTO_REPORT_LEN];
    uint8_t rsp[HID_PROTO_REPORT_LEN];

    /* Status with no account. */
    {
        boot_empty();
        fill_cmd(req, HID_CMD_STATUS, 0x0201);
        send_and_tick(req, 64, 0);
        CHECK(take(rsp) == 1, "status empty produces a reply");
        CHECK(rsp[0] == 2 && rsp[1] == HID_CMD_STATUS_RSP, "status empty command");
        CHECK(rsp[2] == 0x01 && rsp[3] == 0x02, "status empty echoes request id");
        CHECK(rsp[4] == HID_ST_NO_ACCOUNT, "status no account");
        CHECK(rsp[5] == 1, "status empty payload is generation");
        CHECK(rsp[6] == 0, "status empty generation starts at 0");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) != 0, "status empty carries no address");
    }

    /* Status with account ready. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_STATUS, 7);
        send_and_tick(req, 64, 10);
        CHECK(take(rsp) == 1, "status ready produces a reply");
        CHECK(rsp[0] == 2, "status ready version is 2");
        CHECK(rsp[1] == HID_CMD_STATUS_RSP, "status ready command");
        CHECK(rsp[4] == HID_ST_READY, "status account ready");
        CHECK(rsp[5] == 1, "status ready payload is generation");
        CHECK(rsp[6] == 1, "generation increments on account open");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) != 0, "status ready carries no address");
    }

    /* Request address does not return bytes before approval. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 9);
        send_and_tick(req, 64, 100);
        CHECK(hid_proto_pending() == 1, "request starts pending approval");
        CHECK(take(rsp) == 0, "request does not reply before approval");
        fill_cmd(req, HID_CMD_STATUS, 10);
        send_and_tick(req, 64, 110);
        CHECK(take(rsp) == 1, "status while pending replies");
        CHECK(rsp[4] == HID_ST_PENDING, "status pending approval");
        CHECK(rsp[5] == 1, "pending status payload is generation");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) != 0, "pending status has no address bytes");
        CHECK(hid_proto_pending() == 1, "status poll leaves request pending");
    }

    /* Approval returns exactly 20 bytes of the public vector. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 11);
        send_and_tick(req, 64, 200);
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(hid_proto_pending() == 0, "approval clears pending");
        CHECK(take(rsp) == 1, "approval produces a reply");
        CHECK(rsp[1] == HID_CMD_ADDR_RSP, "approval is address response");
        CHECK(rsp[2] == 11 && rsp[3] == 0, "approval echoes request id");
        CHECK(rsp[5] == 20, "approval payload length is 20");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) == 0, "approval returns public vector");
        CHECK(rsp[26] == 0, "approval unused bytes stay zero");
    }

    /* Tap never approves. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 12);
        send_and_tick(req, 64, 300);
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_RELEASE);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(hid_proto_pending() == 1, "tap does not approve");
        CHECK(take(rsp) == 0, "tap produces no address reply");
    }

    /* Held Center does not approve. */
    {
        boot_ready();
        hid_proto_set_center_held(1);
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 13);
        send_and_tick(req, 64, 400);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(hid_proto_pending() == 1, "already-held Center long-press ignored");
        CHECK(take(rsp) == 0, "held Center produces no address");
        on_ev(HID_EV_CENTER_RELEASE); /* consume release */
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 1, "fresh press then long-press approves");
        CHECK(rsp[1] == HID_CMD_ADDR_RSP, "fresh hold returns address");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) == 0, "fresh hold address matches vector");
    }

    /* Left reject. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 14);
        send_and_tick(req, 64, 500);
        on_ev(HID_EV_LEFT_PRESS);
        CHECK(hid_proto_pending() == 0, "Left reject clears pending");
        CHECK(take(rsp) == 1, "reject produces a reply");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_REJECTED, "reject status");
        CHECK(rsp[5] == 0, "reject has no address");
    }

    /* Cancel. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 15);
        send_and_tick(req, 64, 600);
        fill_cmd(req, HID_CMD_CANCEL, 16);
        send_and_tick(req, 64, 610);
        CHECK(hid_proto_pending() == 0, "cancel clears pending");
        CHECK(take(rsp) == 1, "cancel produces a reply");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_CANCELLED, "cancel status");
        CHECK(rsp[2] == 16, "cancel echoes cancel request id");
    }

    /* Cancel with no pending request. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_CANCEL, 17);
        send_and_tick(req, 64, 700);
        CHECK(take(rsp) == 1, "cancel idle produces a reply");
        CHECK(rsp[4] == HID_ST_NO_PENDING, "cancel idle is no pending request");
    }

    /* Timeout after 30 seconds. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 18);
        send_and_tick(req, 64, 1000);
        tick_at(1000 + HID_PROTO_TIMEOUT_MS - 1);
        CHECK(hid_proto_pending() == 1, "request holds before 30s");
        tick_at(1000 + HID_PROTO_TIMEOUT_MS);
        CHECK(hid_proto_pending() == 0, "request expires at 30s");
        CHECK(take(rsp) == 1, "timeout produces a reply");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_TIMEOUT, "timeout status");
        CHECK(rsp[2] == 18, "timeout echoes original request id");
    }

    /* Late reply after cancel is ignored. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 19);
        send_and_tick(req, 64, 2000);
        fill_cmd(req, HID_CMD_CANCEL, 20);
        send_and_tick(req, 64, 2010);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_CANCELLED, "cancel before late hold");
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 0, "late approval after cancel is ignored");
    }

    /* Late reply after timeout is ignored. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 21);
        send_and_tick(req, 64, 3000);
        tick_at(3000 + HID_PROTO_TIMEOUT_MS);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_TIMEOUT, "timeout before late hold");
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 0, "late approval after timeout is ignored");
    }

    /* Unplug clears pending; later approval is ignored. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 22);
        send_and_tick(req, 64, 4000);
        hid_proto_usb_unmount();
        CHECK(hid_proto_pending() == 0, "unplug clears pending");
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 0, "approval after unplug is ignored");
    }

    /* Session end clears pending. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 23);
        send_and_tick(req, 64, 5000);
        hid_proto_session_end();
        CHECK(hid_proto_pending() == 0, "session end clears pending");
        CHECK(take(rsp) == 1, "session end produces a reply");
        CHECK(rsp[4] == HID_ST_CANCELLED, "session end reports cancelled");
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 0, "approval after session end is ignored");
    }

    /* Malformed length / version / command. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_STATUS, 24);
        send_and_tick(req, 16, 6000);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_MALFORMED_BUSY, "short report rejected");

        fill_cmd(req, HID_CMD_STATUS, 25);
        req[0] = 1;
        send_and_tick(req, 64, 6010);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_MALFORMED_BUSY, "version 1 rejected");

        fill_cmd(req, 0x04, 26);
        send_and_tick(req, 64, 6020);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_MALFORMED_BUSY, "unknown command rejected");
        CHECK(hid_proto_pending() == 0, "malformed reports do not start a request");
    }

    /* Concurrent request rejected. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 27);
        send_and_tick(req, 64, 7000);
        CHECK(hid_proto_pending() == 1, "first request pending");
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 28);
        send_and_tick(req, 64, 7010);
        CHECK(take(rsp) == 1, "concurrent request replies");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_MALFORMED_BUSY,
              "concurrent request rejected as busy");
        CHECK(rsp[2] == 28, "busy reply echoes second request id");
        CHECK(hid_proto_pending() == 1, "first request stays pending");
    }

    /* Request with no account. */
    {
        boot_empty();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 29);
        send_and_tick(req, 64, 8000);
        CHECK(hid_proto_pending() == 0, "no-account request does not pend");
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_NO_ACCOUNT, "no-account request errors");
    }

    /* Hold completing at 29,999 ms may succeed. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 30);
        send_and_tick(req, 64, 10000);
        on_ev(HID_EV_CENTER_PRESS);
        tick_at(10000 + HID_PROTO_TIMEOUT_MS - 1);
        CHECK(hid_proto_pending() == 1, "request still pending at 29999 ms");
        on_ev_at(HID_EV_CENTER_LONG, 10000 + HID_PROTO_TIMEOUT_MS - 1);
        CHECK(hid_proto_pending() == 0, "hold at 29999 ms clears pending");
        CHECK(take(rsp) == 1, "hold at 29999 ms produces a reply");
        CHECK(rsp[1] == HID_CMD_ADDR_RSP, "hold at 29999 ms returns address");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) == 0, "hold at 29999 ms matches vector");
    }

    /* Hold at 30,000 ms must not succeed. Recheck even if tick is skipped. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 31);
        send_and_tick(req, 64, 11000);
        on_ev(HID_EV_CENTER_PRESS);
        on_ev_at(HID_EV_CENTER_LONG, 11000 + HID_PROTO_TIMEOUT_MS);
        CHECK(hid_proto_pending() == 0, "hold at 30000 ms expires without a prior tick");
        CHECK(take(rsp) == 1, "timeout at 30000 ms produces a reply");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_TIMEOUT,
              "hold at 30000 ms cannot release address");
        CHECK(rsp[5] == 0, "timeout at 30000 ms has no address");
    }

    /* Status traffic at 30,010 ms must not let a late hold release an address. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 32);
        send_and_tick(req, 64, 12000);
        on_ev(HID_EV_CENTER_PRESS);
        fill_cmd(req, HID_CMD_STATUS, 33);
        send_and_tick(req, 64, 12000 + HID_PROTO_TIMEOUT_MS + 10);
        CHECK(hid_proto_pending() == 0, "status at 30010 ms does not postpone expiry");
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 1, "late status path still produces a reply");
        CHECK(!(rsp[1] == HID_CMD_ADDR_RSP), "status at 30010 ms cannot release address");
        CHECK(rsp[4] == HID_ST_TIMEOUT, "status at 30010 ms yields timeout");
        CHECK(rsp[5] == 0, "late status timeout has no address");
    }

    /* Blocked/unsent reply must not postpone expiry. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 34);
        send_and_tick(req, 64, 13000);
        fill_cmd(req, HID_CMD_STATUS, 35);
        send_and_tick(req, 64, 13010);
        CHECK(hid_proto_pending() == 1, "pending survives status before deadline");
        /* Leave the status reply unsent, simulating a busy HID IN endpoint. */
        tick_at(13000 + HID_PROTO_TIMEOUT_MS);
        CHECK(hid_proto_pending() == 0, "blocked reply does not postpone expiry");
        CHECK(take(rsp) == 1, "expiry with blocked endpoint produces a reply");
        CHECK(rsp[1] == HID_CMD_ERROR && rsp[4] == HID_ST_TIMEOUT,
              "blocked endpoint timeout replaces status");
        CHECK(rsp[5] == 0, "blocked endpoint timeout has no address");
    }

    /* Unplug during approval clears pending and any reply. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 36);
        send_and_tick(req, 64, 14000);
        on_ev(HID_EV_CENTER_PRESS);
        hid_proto_usb_unmount();
        CHECK(hid_proto_pending() == 0, "unplug during approval clears pending");
        CHECK(take(rsp) == 0, "unplug during approval queues no reply");
        on_ev(HID_EV_CENTER_LONG);
        CHECK(take(rsp) == 0, "hold after unplug during approval ignored");
    }

    /* Unplug during queued address transmission drops the unsent reply. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 37);
        send_and_tick(req, 64, 15000);
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        CHECK(hid_proto_pending() == 0, "approval queues address before unplug");
        hid_proto_usb_unmount();
        CHECK(take(rsp) == 0, "unplug drops unsent address reply");
    }

    /* Reconnect after unmount shows no account and no old reply. */
    {
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 38);
        send_and_tick(req, 64, 16000);
        on_ev(HID_EV_CENTER_PRESS);
        on_ev(HID_EV_CENTER_LONG);
        hid_proto_usb_unmount();
        hid_proto_set_session(0, 0);
        fill_cmd(req, HID_CMD_STATUS, 39);
        send_and_tick(req, 64, 16100);
        CHECK(take(rsp) == 1, "status after reconnect produces a reply");
        CHECK(rsp[1] == HID_CMD_STATUS_RSP, "reconnect reply is status");
        CHECK(rsp[4] == HID_ST_NO_ACCOUNT, "reconnect status shows no account");
        CHECK(rsp[5] == 1, "reconnect status payload is generation");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) != 0, "reconnect carries no old address");
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 40);
        send_and_tick(req, 64, 16110);
        CHECK(hid_proto_pending() == 0, "reconnect request does not pend");
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_NO_ACCOUNT,
              "reconnect request errors with no account");
    }

    /* Unsigned elapsed time across tick wrap still expires at 30s. */
    {
        uint32_t start = 0xFFFFFFF0u;
        boot_ready();
        fill_cmd(req, HID_CMD_REQUEST_ADDR, 41);
        send_and_tick(req, 64, start);
        tick_at(start + HID_PROTO_TIMEOUT_MS - 1);
        CHECK(hid_proto_pending() == 1, "wrap request holds before 30s");
        tick_at(start + HID_PROTO_TIMEOUT_MS);
        CHECK(hid_proto_pending() == 0, "wrap request expires at 30s");
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_TIMEOUT, "wrap timeout status");
    }

    /* Generation increments on each opening and wraps as uint8. */
    {
        boot_empty();
        fill_cmd(req, HID_CMD_STATUS, 42);
        send_and_tick(req, 64, 17000);
        CHECK(take(rsp) == 1 && rsp[5] == 1 && rsp[6] == 0,
              "generation starts at 0 with no account");

        hid_proto_set_session(1, TEST_ADDR);
        fill_cmd(req, HID_CMD_STATUS, 43);
        send_and_tick(req, 64, 17010);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_READY && rsp[6] == 1,
              "generation increments on first account open");

        hid_proto_set_session(1, TEST_ADDR);
        fill_cmd(req, HID_CMD_STATUS, 44);
        send_and_tick(req, 64, 17020);
        CHECK(take(rsp) == 1 && rsp[6] == 1,
              "generation stays while the same account remains open");

        hid_proto_set_session(0, 0);
        fill_cmd(req, HID_CMD_STATUS, 45);
        send_and_tick(req, 64, 17030);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_NO_ACCOUNT && rsp[6] == 1,
              "generation holds across account close");

        hid_proto_set_session(1, TEST_ADDR);
        fill_cmd(req, HID_CMD_STATUS, 46);
        send_and_tick(req, 64, 17040);
        CHECK(take(rsp) == 1 && rsp[4] == HID_ST_READY && rsp[6] == 2,
              "generation increments on reopen after close");
        CHECK(memcmp(rsp + 6, TEST_ADDR, 20) != 0, "reopen status carries no address");
    }

    {
        int i;
        boot_empty();
        for (i = 0; i < 256; i++) {
            hid_proto_set_session(1, TEST_ADDR);
            hid_proto_set_session(0, 0);
        }
        hid_proto_set_session(1, TEST_ADDR);
        fill_cmd(req, HID_CMD_STATUS, 47);
        send_and_tick(req, 64, 18000);
        CHECK(take(rsp) == 1 && rsp[5] == 1, "wrapped generation still one byte");
        CHECK(rsp[6] == 1, "generation wraps uint8 then increments");
    }

    printf("\n%s (%d failures)\n", failures ? "FAILED" : "ALL PASS", failures);
    return failures ? 1 : 0;
}
