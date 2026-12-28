/* NOIR wallet — OLED account lifecycle (research prototype, TEST ONLY).
 *
 * RAM-only test session. Entropy is unverified, so New test wallet is
 * disabled and Center on home never generates a mnemonic.
 *
 * Dirty-redraw: redraw ONLY on state change. Idle loop ~10ms.
 */

#include "stm32f4xx_hal.h"
#include "ssd1306_min.h"
#include "gpio_map.h"
#include "buttons.h"
#include "screens.h"
#include "atecc.h"
#include "account.h"
#include "usb_setup.h"
#include "hid_proto.h"
#include "tusb.h"
#include <string.h>
#include <stdio.h>

#define ATECC_ADDR7 0x60

I2C_HandleTypeDef hi2c1;

void SysTick_Handler(void) { HAL_IncTick(); }

void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 25;
    RCC_OscInitStruct.PLL.PLLN = 336;          /* VCO = 25/25 * 336 = 336 MHz */
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4; /* SYSCLK = 84 MHz */
    RCC_OscInitStruct.PLL.PLLQ = 7;            /* USB OTG FS = 336/7 = 48 MHz */
    HAL_RCC_OscConfig(&RCC_OscInitStruct);
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                                |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2);
}

static void MX_GPIO_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    for (int i = 0; i < BTN_COUNT; i++) {
        g.Pin = BTN_MAP[i].pin;
        HAL_GPIO_Init(BTN_MAP[i].port, &g);
    }
    g.Pin = GPIO_PIN_13;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &g);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
}

void MX_I2C1_Init(void) {
    __HAL_RCC_I2C1_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    g.Mode = GPIO_MODE_AF_OD;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    g.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &g);
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    HAL_I2C_Init(&hi2c1);
}

static account_t session;
static uint8_t  serial[9];
static uint32_t usb_snpsid;
static uint32_t usb_dctl;
static uint32_t usb_gccfg;
static int      usb_mounted;
static int      compare_visible;

static const char *home_items[ACCOUNT_HOME_ITEMS] = {
    "Load test words",
    "New test wallet",
    "Device info",
};

static const char *account_items[ACCOUNT_MENU_ITEMS] = {
    "Show address",
    "End session",
    "Device info",
};

static const char *fail_items[2] = {
    "Review words",
    "Cancel",
};

static void hexstr(const uint8_t *d, int n, char *out) {
    static const char h[] = "0123456789abcdef";
    for (int i = 0; i < n; i++) {
        out[2 * i]     = h[d[i] >> 4];
        out[2 * i + 1] = h[d[i] & 0xF];
    }
    out[2 * n] = 0;
}

static acc_input_t map_btn(int id) {
    switch (id) {
    case BTN_LEFT:   return ACC_IN_LEFT;
    case BTN_RIGHT:  return ACC_IN_RIGHT;
    case BTN_UP:     return ACC_IN_UP;
    case BTN_DOWN:   return ACC_IN_DOWN;
    default:         return ACC_IN_CENTER;
    }
}

static void render_home(void) {
    ui_menu_t m = { home_items, ACCOUNT_HOME_ITEMS, session.home_cursor };
    ui_menu_draw(&m, "NOIR V0 TEST ONLY");
}

static void render_account_menu(void) {
    ui_menu_t m = { account_items, ACCOUNT_MENU_ITEMS, session.account_cursor };
    ui_menu_draw(&m, "ACCOUNT 1 TEST");
}

static void render_fail(void) {
    ui_menu_t m = { fail_items, 2, session.fail_cursor };
    ui_menu_draw(&m, "CHECKSUM FAIL");
}

static void render_disabled(void) {
    ui_clear();
    ui_title("NEW TEST WALLET");
    ui_text(4, 16, "Creation disabled", 1);
    ui_text(4, 28, "Entropy unverified", 1);
    ui_hint("BACK", "");
    ui_render();
}

static void render_warn(void) {
    ui_clear();
    ui_title("TEST ONLY");
    ui_text(4, 16, "Lost on power off", 1);
    ui_text(4, 28, "Disposable words", 1);
    ui_hint("BACK", "OK START");
    ui_render();
}

static void render_word(void) {
    char title[20];
    char line[21];
    const char *cand = word_entry_candidate(&session.entry);
    snprintf(title, sizeof title, "WORD %d/12", session.word_index + 1);
    ui_clear();
    ui_title(title);
    snprintf(line, sizeof line, "Prefix: %s", session.entry.prefix);
    ui_text(4, 14, line, 1);
    if (session.entry.letter) {
        snprintf(line, sizeof line, "Next: %c", session.entry.letter);
    } else {
        snprintf(line, sizeof line, "Next: -");
    }
    ui_text(4, 26, line, 1);
    snprintf(line, sizeof line, "Cand: %s", cand);
    ui_text(4, 38, line, 1);
    ui_hint("DEL  ADD", "OK");
    ui_render();
}

static void render_review(void) {
    char title[20];
    snprintf(title, sizeof title, "REVIEW %d-%d/12",
             session.review_page * 3 + 1, session.review_page * 3 + 3);
    ui_clear();
    ui_title(title);
    for (int i = 0; i < 3; i++) {
        int idx = session.review_page * 3 + i;
        char line[20];
        snprintf(line, sizeof line, "%2d. %s", idx + 1, session.words[idx]);
        ui_text(4, 14 + i * 12, line, 1);
    }
    if (session.review_opens_account && session.review_seen == 0x0F) {
        ui_hint("BACK PG", "OK OPEN");
    } else {
        ui_hint("BACK PG", "RIGHT");
    }
    ui_render();
}

static void fill_addr_rows(char l1[15], char l2[15], char l3[15]) {
    char hex[41];
    hexstr(session.addr, 20, hex);
    memcpy(l1, "0x", 2);
    memcpy(l1 + 2, hex, 12); l1[14] = 0;
    memcpy(l2, hex + 12, 14); l2[14] = 0;
    memcpy(l3, hex + 26, 14); l3[14] = 0;
}

static void render_addr(void) {
    char l1[15];
    char l2[15];
    char l3[15];
    fill_addr_rows(l1, l2, l3);
    ui_clear();
    ui_title("ETH ADDRESS");
    ui_text(4, 16, l1, 1);
    ui_text(4, 26, l2, 1);
    ui_text(4, 36, l3, 1);
    ui_hint("BACK", "");
    ui_render();
}

static void render_share(void) {
    char l1[15];
    char l2[15];
    char l3[15];
    fill_addr_rows(l1, l2, l3);
    ui_clear();
    ui_title("SHARE ETH ADDRESS?");
    ui_text(4, 16, l1, 1);
    ui_text(4, 26, l2, 1);
    ui_text(4, 36, l3, 1);
    ui_hint("LEFT NO", "HOLD OK");
    ui_render();
}

static void render_compare(void) {
    char l1[15];
    char l2[15];
    char l3[15];
    fill_addr_rows(l1, l2, l3);
    ui_clear();
    ui_title("COMPARE ETH ADDRESS");
    ui_text(4, 16, l1, 1);
    ui_text(4, 26, l2, 1);
    ui_text(4, 36, l3, 1);
    ui_hint("LEFT BACK", "");
    ui_render();
}

static int last_reply_was_address(void) {
    uint8_t reply[HID_PROTO_REPORT_LEN];
    if (!hid_proto_peek_reply(reply)) return 0;
    return reply[0] == HID_PROTO_VERSION && reply[1] == HID_CMD_ADDR_RSP;
}

static void render_info(void) {
    char hex[19];
    char line[21];
    hexstr(serial, 9, hex);
    ui_clear();
    ui_title("DEVICE INFO");
    snprintf(line, sizeof line, "SN %s", hex);
    ui_text(4, 14, line, 1);
    if (usb_mounted) {
        snprintf(line, sizeof line, "USB enumerated");
    } else if ((usb_snpsid & 0xFFFF0000u) == 0x4F540000u) {
        snprintf(line, sizeof line, "USB idle sd%u",
                 (unsigned)(usb_dctl >> 1) & 1u);
    } else {
        snprintf(line, sizeof line, "USB CLK DEAD");
    }
    ui_text(4, 26, line, 1);
    snprintf(line, sizeof line, "GCCFG %08lx", (unsigned long)usb_gccfg);
    ui_text(4, 38, line, 1);
    ui_hint("BACK", "");
    ui_render();
}

static void render(void) {
    if (hid_proto_pending() && account_is_open(&session)) {
        render_share();
        return;
    }
    if (compare_visible && account_is_open(&session)) {
        render_compare();
        return;
    }
    switch (session.screen) {
    case ACC_SCR_HOME:         render_home();         break;
    case ACC_SCR_NEW_DISABLED: render_disabled();     break;
    case ACC_SCR_WARN:         render_warn();         break;
    case ACC_SCR_WORD:         render_word();         break;
    case ACC_SCR_BAD_CHECKSUM: render_fail();         break;
    case ACC_SCR_REVIEW:       render_review();       break;
    case ACC_SCR_ACCOUNT:      render_account_menu(); break;
    case ACC_SCR_ADDRESS:      render_addr();         break;
    case ACC_SCR_INFO:         render_info();         break;
    }
}

/* Explicit exit, idle expiry, and USB unmount share this cleanup. */
static void close_session(int host_gone) {
    compare_visible = 0;
    account_wipe(&session);
    if (host_gone) {
        hid_proto_usb_unmount();
    } else {
        hid_proto_session_end();
    }
    render();
}

static void finish_pending_ui(void) {
    /* Approval keeps the three rows. Reject, cancel, and timeout restore
     * the screen that was showing before the share prompt. */
    if (last_reply_was_address() && account_is_open(&session)) {
        compare_visible = 1;
    }
    render();
}

/* Peek first so a declined TinyUSB write does not drop the result. */
static void try_send_reply(void) {
    uint8_t reply[HID_PROTO_REPORT_LEN];
    if (!usb_mounted || !tud_hid_ready()) return;
    if (!hid_proto_peek_reply(reply)) return;
    if (tud_hid_report(0, reply, HID_PROTO_REPORT_LEN)) {
        hid_proto_take_reply(reply);
    }
}

int main(void) {
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_I2C1_Init();
    SSD1306_Init(&hi2c1);
    buttons_init();

    atecc_read_serial(&hi2c1, ATECC_ADDR7, serial);
    usb_init();
    usb_snpsid = USB_OTG_FS->Reserved40[0];
    usb_dctl   = *(volatile uint32_t *)(USB_OTG_FS_PERIPH_BASE + 0x804UL);
    usb_gccfg  = USB_OTG_FS->GCCFG;
    usb_mounted = 0;

    account_init(&session);
    hid_proto_init();
    render();

    int center_held = 0;
    int was_pending = 0;

    while (1) {
        tud_task();

        int mounted = tud_mounted();
        if (usb_mounted && !mounted) {
            close_session(1);
        }
        usb_mounted = mounted;

        uint32_t now = HAL_GetTick();

        /* Unmount, idle expiry, and request expiry run before a queued
         * address send or any button approval. */
        if (account_idle_check(&session, now)) {
            close_session(0);
        }

        hid_proto_set_session(account_is_open(&session), account_address(&session));
        hid_proto_set_center_held(center_held);
        hid_proto_tick(now);

        try_send_reply();

        int pending = hid_proto_pending();
        if (pending != was_pending) {
            int ended = was_pending && !pending;
            was_pending = pending;
            if (ended) {
                finish_pending_ui();
            } else {
                render();
            }
        }

        btn_evt_t ev;
        if (buttons_poll(&ev)) {
            now = HAL_GetTick();
            account_note_input(&session, now);
            if (ev.id == BTN_CENTER) {
                if (ev.ev == BTN_PRESS) center_held = 1;
                if (ev.ev == BTN_RELEASE) center_held = 0;
                hid_proto_set_center_held(center_held);
            }

            hid_proto_tick(now);

            if (hid_proto_pending()) {
                if (ev.id == BTN_LEFT && ev.ev == BTN_PRESS) {
                    hid_proto_on_event(HID_EV_LEFT_PRESS, now);
                } else if (ev.id == BTN_CENTER) {
                    if (ev.ev == BTN_PRESS) hid_proto_on_event(HID_EV_CENTER_PRESS, now);
                    if (ev.ev == BTN_RELEASE) hid_proto_on_event(HID_EV_CENTER_RELEASE, now);
                    if (ev.ev == BTN_LONG_PRESS) {
                        /* Recheck the deadline after any OLED refresh. */
                        now = HAL_GetTick();
                        hid_proto_tick(now);
                        hid_proto_on_event(HID_EV_CENTER_LONG, now);
                    }
                }
                if (!hid_proto_pending()) {
                    was_pending = 0;
                    finish_pending_ui();
                }
            } else if (compare_visible && ev.ev == BTN_PRESS) {
                if (ev.id == BTN_LEFT) {
                    compare_visible = 0;
                    session.screen = ACC_SCR_ACCOUNT;
                    render();
                }
            } else if (ev.ev == BTN_PRESS) {
                int was_open = account_is_open(&session);
                if (account_handle(&session, map_btn(ev.id))) {
                    if (was_open && !account_is_open(&session)) {
                        close_session(0);
                    } else {
                        render();
                    }
                }
            }
        }

        try_send_reply();
        HAL_Delay(10);
    }
}
