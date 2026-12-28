#include "account.h"

#include "bip39.h"
#include "memzero.h"
#include "wallet.h"

#include <stdlib.h>
#include <string.h>

/* trezor-crypto consteq() calls this if a fault check fails. */
void tc_fault_handler(const char *msg) {
    (void)msg;
    abort();
}

int account_new_wallet_allowed(void) {
    return 0; /* entropy unverified: creation stays disabled */
}

static void wipe_words(account_t *a) {
    memzero(a->words, sizeof a->words);
    word_entry_clear(&a->entry);
    a->word_index = 0;
    a->review_page = 0;
    a->review_seen = 0;
    a->review_opens_account = 0;
}

void account_wipe(account_t *a) {
    wipe_words(a);
    memzero(a->addr, sizeof a->addr);
    a->account_open = 0;
    a->account_cursor = 0;
    a->fail_cursor = 0;
    a->idle_armed = 0;
    a->screen = ACC_SCR_HOME;
    a->info_return = ACC_SCR_HOME;
}

void account_init(account_t *a) {
    memset(a, 0, sizeof(*a));
    word_entry_clear(&a->entry);
    a->screen = ACC_SCR_HOME;
    a->info_return = ACC_SCR_HOME;
}

int account_words_accessible(const account_t *a) {
    if (a->account_open) return 0;
    return a->screen == ACC_SCR_WORD ||
           a->screen == ACC_SCR_BAD_CHECKSUM ||
           a->screen == ACC_SCR_REVIEW;
}

int account_is_open(const account_t *a) {
    return a->account_open;
}

const uint8_t *account_address(const account_t *a) {
    return a->account_open ? a->addr : 0;
}

int account_build_mnemonic(const account_t *a, char *out, size_t out_len) {
    size_t pos = 0;
    if (!out || out_len == 0) return -1;
    out[0] = 0;
    for (int i = 0; i < ACCOUNT_WORD_COUNT; i++) {
        size_t n = strlen(a->words[i]);
        if (n == 0 || n > BIP39_MAX_WORD_LEN) return -1;
        if (pos + n + (i ? 1u : 0u) + 1u > out_len) return -1;
        if (i) out[pos++] = ' ';
        memcpy(out + pos, a->words[i], n);
        pos += n;
        out[pos] = 0;
    }
    return 0;
}

static int derive_from_mnemonic(account_t *a, const char *mnemonic) {
    uint8_t seed[64];
    uint8_t priv[32];
    uint8_t pub65[65];
    uint8_t addr[20];
    int rc;

    if (!mnemonic_check(mnemonic)) return -1;
    wallet_seed_from_mnemonic(mnemonic, "", seed);
    rc = wallet_derive_eth(seed, 0, priv, pub65, addr);
    memzero(seed, sizeof seed);
    memzero(priv, sizeof priv);
    memzero(pub65, sizeof pub65);
    if (rc != 0) {
        memzero(addr, sizeof addr);
        return -1;
    }
    memcpy(a->addr, addr, 20);
    memzero(addr, sizeof addr);
    return 0;
}

static int open_from_words(account_t *a) {
    char mnemonic[BIP39_MAX_MNEMONIC_LEN + 1];
    int rc;

    if (account_build_mnemonic(a, mnemonic, sizeof mnemonic) != 0) {
        memzero(mnemonic, sizeof mnemonic);
        return -1;
    }
    rc = derive_from_mnemonic(a, mnemonic);
    memzero(mnemonic, sizeof mnemonic);
    if (rc != 0) return -1;
    wipe_words(a);
    a->account_open = 1;
    a->account_cursor = 0;
    a->screen = ACC_SCR_ACCOUNT;
    a->idle_armed = 1;
    return 0;
}

int account_import_mnemonic(account_t *a, const char *mnemonic) {
    if (!mnemonic || !mnemonic_check(mnemonic)) return -1;
    account_wipe(a);
    if (derive_from_mnemonic(a, mnemonic) != 0) {
        account_wipe(a);
        return -1;
    }
    a->account_open = 1;
    a->screen = ACC_SCR_ACCOUNT;
    a->idle_armed = 1;
    return 0;
}

int account_finish_review(account_t *a) {
    if (a->account_open) return -1;
    if (a->screen != ACC_SCR_REVIEW) return -1;
    if (!a->review_opens_account) return -1;
    if (a->review_seen != 0x0F) return -1;
    return open_from_words(a);
}

static void start_word_entry(account_t *a) {
    wipe_words(a);
    a->word_index = 0;
    word_entry_clear(&a->entry);
    a->screen = ACC_SCR_WORD;
    a->idle_armed = 1;
}

static void accept_current_word(account_t *a) {
    char word[BIP39_MAX_WORD_LEN + 1];
    char mnemonic[BIP39_MAX_MNEMONIC_LEN + 1];

    if (word_entry_accept(&a->entry, word) != 0) return;
    memcpy(a->words[a->word_index], word, sizeof word);
    memzero(word, sizeof word);

    if (a->word_index < ACCOUNT_WORD_COUNT - 1) {
        a->word_index++;
        word_entry_clear(&a->entry);
        return;
    }

    if (account_build_mnemonic(a, mnemonic, sizeof mnemonic) != 0 ||
        !mnemonic_check(mnemonic)) {
        memzero(mnemonic, sizeof mnemonic);
        a->fail_cursor = 0;
        a->screen = ACC_SCR_BAD_CHECKSUM;
        return;
    }
    memzero(mnemonic, sizeof mnemonic);
    a->review_page = 0;
    a->review_seen = 1u; /* page 0 visible */
    a->review_opens_account = 1;
    a->screen = ACC_SCR_REVIEW;
}

static int handle_home(account_t *a, acc_input_t in) {
    if (in == ACC_IN_UP && a->home_cursor > 0) {
        a->home_cursor--;
        return 1;
    }
    if (in == ACC_IN_DOWN && a->home_cursor < ACCOUNT_HOME_ITEMS - 1) {
        a->home_cursor++;
        return 1;
    }
    if (in != ACC_IN_CENTER) return 0;

    if (a->home_cursor == 0) {
        a->screen = ACC_SCR_WARN;
        a->idle_armed = 1;
        return 1;
    }
    if (a->home_cursor == 1) {
        /* New test wallet stays disabled. Never generate. */
        a->screen = ACC_SCR_NEW_DISABLED;
        return 1;
    }
    a->info_return = ACC_SCR_HOME;
    a->screen = ACC_SCR_INFO;
    return 1;
}

static int handle_word(account_t *a, acc_input_t in) {
    if (in == ACC_IN_UP) {
        word_entry_cycle(&a->entry, -1);
        return 1;
    }
    if (in == ACC_IN_DOWN) {
        word_entry_cycle(&a->entry, 1);
        return 1;
    }
    if (in == ACC_IN_RIGHT) {
        word_entry_add_letter(&a->entry);
        return 1;
    }
    if (in == ACC_IN_LEFT) {
        if (a->entry.len > 0) {
            word_entry_delete_letter(&a->entry);
            return 1;
        }
        if (a->word_index > 0) {
            a->word_index--;
            word_entry_set_prefix(&a->entry, a->words[a->word_index]);
            memzero(a->words[a->word_index], sizeof a->words[a->word_index]);
            return 1;
        }
        wipe_words(a);
        a->screen = ACC_SCR_WARN;
        return 1;
    }
    if (in == ACC_IN_CENTER) {
        acc_screen_t before = a->screen;
        accept_current_word(a);
        return a->screen != before || a->word_index >= 0;
    }
    return 0;
}

static int handle_review(account_t *a, acc_input_t in) {
    if (in == ACC_IN_RIGHT && a->review_page < 3) {
        a->review_page++;
        a->review_seen |= (uint8_t)(1u << a->review_page);
        return 1;
    }
    if (in == ACC_IN_LEFT) {
        if (a->review_page > 0) {
            a->review_page--;
            a->review_seen |= (uint8_t)(1u << a->review_page);
            return 1;
        }
        if (a->review_opens_account) {
            a->word_index = ACCOUNT_WORD_COUNT - 1;
            word_entry_set_prefix(&a->entry, a->words[a->word_index]);
            a->screen = ACC_SCR_WORD;
            return 1;
        }
        a->screen = ACC_SCR_BAD_CHECKSUM;
        return 1;
    }
    if (in == ACC_IN_CENTER) {
        if (a->review_opens_account) {
            if (a->review_seen != 0x0F) return 0;
            return open_from_words(a) == 0;
        }
        a->screen = ACC_SCR_BAD_CHECKSUM;
        return 1;
    }
    return 0;
}

static int handle_account_menu(account_t *a, acc_input_t in) {
    if (in == ACC_IN_UP && a->account_cursor > 0) {
        a->account_cursor--;
        return 1;
    }
    if (in == ACC_IN_DOWN && a->account_cursor < ACCOUNT_MENU_ITEMS - 1) {
        a->account_cursor++;
        return 1;
    }
    if (in == ACC_IN_LEFT) {
        /* Account 1 never returns to mnemonic words. */
        return 0;
    }
    if (in != ACC_IN_CENTER) return 0;
    if (a->account_cursor == 0) {
        a->screen = ACC_SCR_ADDRESS;
        return 1;
    }
    if (a->account_cursor == 1) {
        account_wipe(a);
        return 1;
    }
    a->info_return = ACC_SCR_ACCOUNT;
    a->screen = ACC_SCR_INFO;
    return 1;
}

int account_handle(account_t *a, acc_input_t in) {
    switch (a->screen) {
    case ACC_SCR_HOME:
        return handle_home(a, in);
    case ACC_SCR_NEW_DISABLED:
        if (in == ACC_IN_LEFT || in == ACC_IN_CENTER) {
            a->screen = ACC_SCR_HOME;
            return 1;
        }
        return 0;
    case ACC_SCR_WARN:
        if (in == ACC_IN_LEFT) {
            a->screen = ACC_SCR_HOME;
            a->idle_armed = 0;
            return 1;
        }
        if (in == ACC_IN_CENTER) {
            start_word_entry(a);
            return 1;
        }
        return 0;
    case ACC_SCR_WORD:
        return handle_word(a, in);
    case ACC_SCR_BAD_CHECKSUM:
        if (in == ACC_IN_UP && a->fail_cursor > 0) {
            a->fail_cursor--;
            return 1;
        }
        if (in == ACC_IN_DOWN && a->fail_cursor < 1) {
            a->fail_cursor++;
            return 1;
        }
        if (in == ACC_IN_LEFT || (in == ACC_IN_CENTER && a->fail_cursor == 1)) {
            wipe_words(a);
            a->screen = ACC_SCR_HOME;
            a->idle_armed = 0;
            return 1;
        }
        if (in == ACC_IN_CENTER && a->fail_cursor == 0) {
            a->review_page = 0;
            a->review_seen = 1u;
            a->review_opens_account = 0;
            a->screen = ACC_SCR_REVIEW;
            return 1;
        }
        return 0;
    case ACC_SCR_REVIEW:
        return handle_review(a, in);
    case ACC_SCR_ACCOUNT:
        return handle_account_menu(a, in);
    case ACC_SCR_ADDRESS:
        if (in == ACC_IN_LEFT) {
            a->screen = ACC_SCR_ACCOUNT;
            return 1;
        }
        return 0;
    case ACC_SCR_INFO:
        if (in == ACC_IN_LEFT) {
            a->screen = a->info_return;
            return 1;
        }
        return 0;
    }
    return 0;
}

void account_note_input(account_t *a, uint32_t now_ms) {
    a->last_input_ms = now_ms;
}

int account_idle_expired(uint32_t last_ms, uint32_t now_ms) {
    return (uint32_t)(now_ms - last_ms) >= ACCOUNT_IDLE_MS;
}

int account_idle_check(account_t *a, uint32_t now_ms) {
    if (!a->idle_armed) return 0;
    if (!account_idle_expired(a->last_input_ms, now_ms)) return 0;
    account_wipe(a);
    return 1;
}
