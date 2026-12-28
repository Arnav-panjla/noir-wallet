#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <stdint.h>

#include "bip39.h"
#include "word_entry.h"

/* RAM-only test account session. No flash persistence. */

#define ACCOUNT_IDLE_MS     300000u
#define ACCOUNT_WORD_COUNT  12
#define ACCOUNT_HOME_ITEMS  3
#define ACCOUNT_MENU_ITEMS  3

typedef enum {
    ACC_SCR_HOME = 0,
    ACC_SCR_NEW_DISABLED,
    ACC_SCR_WARN,
    ACC_SCR_WORD,
    ACC_SCR_BAD_CHECKSUM,
    ACC_SCR_REVIEW,
    ACC_SCR_ACCOUNT,
    ACC_SCR_ADDRESS,
    ACC_SCR_INFO
} acc_screen_t;

typedef enum {
    ACC_IN_LEFT = 0,
    ACC_IN_RIGHT,
    ACC_IN_UP,
    ACC_IN_DOWN,
    ACC_IN_CENTER
} acc_input_t;

typedef struct {
    acc_screen_t screen;
    acc_screen_t info_return;
    int home_cursor;
    int account_cursor;
    int fail_cursor;
    int review_page;
    uint8_t review_seen;
    int review_opens_account;
    int word_index;
    char words[ACCOUNT_WORD_COUNT][BIP39_MAX_WORD_LEN + 1];
    word_entry_t entry;
    int account_open;
    uint8_t addr[20];
    uint32_t last_input_ms;
    int idle_armed;
} account_t;

void account_init(account_t *a);
void account_wipe(account_t *a);

int account_new_wallet_allowed(void);
int account_words_accessible(const account_t *a);
int account_is_open(const account_t *a);
const uint8_t *account_address(const account_t *a);

int account_handle(account_t *a, acc_input_t in);
void account_note_input(account_t *a, uint32_t now_ms);
int account_idle_expired(uint32_t last_ms, uint32_t now_ms);
int account_idle_check(account_t *a, uint32_t now_ms);

/* Host-test helpers. Import still requires a valid BIP-39 checksum. */
int account_build_mnemonic(const account_t *a, char *out, size_t out_len);
int account_import_mnemonic(account_t *a, const char *mnemonic);
int account_finish_review(account_t *a);

#endif
