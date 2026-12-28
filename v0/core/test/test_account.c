#include <stdio.h>
#include <string.h>
#include "account.h"
#include "word_entry.h"
#include "bip39.h"

static int failures = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("PASS  %s\n", name); \
    else { printf("FAIL  %s\n", name); failures++; } \
} while (0)

static const char *TEST_MNEMONIC =
    "test test test test test test test test test test test junk";
static const char *TEST_ADDR_HEX = "f39fd6e51aad88f6f4ce6ab8827279cfffb92266";

static int from_hex(const char *s, uint8_t *out) {
    size_t len = strlen(s) / 2;
    for (size_t i = 0; i < len; i++) {
        unsigned v;
        if (sscanf(s + 2 * i, "%2x", &v) != 1) return -1;
        out[i] = (uint8_t)v;
    }
    return (int)len;
}

static int type_word(account_t *a, const char *word) {
    word_entry_clear(&a->entry);
    for (const char *p = word; *p; p++) {
        int guard = 0;
        while (a->entry.letter != *p && guard++ < 30) {
            account_handle(a, ACC_IN_DOWN);
        }
        if (a->entry.letter != *p) return -1;
        account_handle(a, ACC_IN_RIGHT);
        if (a->entry.len == 0 || a->entry.prefix[a->entry.len - 1] != *p)
            return -1;
    }
    account_handle(a, ACC_IN_CENTER);
    return 0;
}

static int open_via_ui(account_t *a, const char *mnemonic) {
    char copy[128];
    char *words[12];
    int n = 0;
    strncpy(copy, mnemonic, sizeof copy - 1);
    copy[sizeof copy - 1] = 0;
    char *p = copy;
    while (*p && n < 12) {
        words[n++] = p;
        while (*p && *p != ' ') p++;
        if (*p) *p++ = 0;
    }
    if (n != 12) return -1;

    account_init(a);
    account_handle(a, ACC_IN_CENTER); /* Load test words */
    account_handle(a, ACC_IN_CENTER); /* confirm TEST ONLY */
    if (a->screen != ACC_SCR_WORD) return -1;
    for (int i = 0; i < 12; i++) {
        if (type_word(a, words[i]) != 0) return -1;
    }
    if (a->screen != ACC_SCR_REVIEW) return -1;
    account_handle(a, ACC_IN_RIGHT);
    account_handle(a, ACC_IN_RIGHT);
    account_handle(a, ACC_IN_RIGHT);
    account_handle(a, ACC_IN_CENTER);
    return a->account_open ? 0 : -1;
}

int main(void) {
    uint8_t expect[20];
    from_hex(TEST_ADDR_HEX, expect);

    /* Prefix matching: "act" is a complete word and a prefix of longer words. */
    {
        word_entry_t w;
        char accepted[BIP39_MAX_WORD_LEN + 1];
        word_entry_set_prefix(&w, "act");
        CHECK(word_entry_prefix_is_word(&w) == 1, "act is a complete word");
        CHECK(word_entry_match_count(&w) > 1, "act prefixes longer words");
        CHECK(word_entry_mask(&w) != 0, "act still has next letters");
        CHECK(word_entry_accept(&w, accepted) == 0, "Center accepts short word act");
        CHECK(strcmp(accepted, "act") == 0, "accepted word is act");
        word_entry_set_prefix(&w, "acro");
        CHECK(word_entry_prefix_is_word(&w) == 0, "acro is not a complete word");
        CHECK(word_entry_match_count(&w) == 1, "acro uniquely matches across");
        CHECK(word_entry_accept(&w, accepted) == 0, "unique full match accepted");
        CHECK(strcmp(accepted, "across") == 0, "unique match expands to across");
    }

    /* Public vector address via import helper. */
    {
        account_t a;
        account_init(&a);
        CHECK(account_new_wallet_allowed() == 0, "new wallet creation disabled");
        CHECK(account_import_mnemonic(&a, TEST_MNEMONIC) == 0, "import public vector");
        CHECK(account_is_open(&a) == 1, "account open after valid import");
        CHECK(memcmp(account_address(&a), expect, 20) == 0, "public vector address");
        CHECK(account_words_accessible(&a) == 0, "words hidden after account open");
    }

    /* Identical address after re-entry of the same test words. */
    {
        account_t a;
        uint8_t first[20];
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "UI import public vector");
        memcpy(first, a.addr, 20);
        CHECK(memcmp(first, expect, 20) == 0, "UI path matches public address");
        account_handle(&a, ACC_IN_DOWN);   /* End session */
        account_handle(&a, ACC_IN_CENTER);
        CHECK(account_is_open(&a) == 0, "end session clears account");
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "re-enter same test words");
        CHECK(memcmp(a.addr, first, 20) == 0, "re-entry restores same address");
    }

    /* Invalid checksum cannot open Account 1. */
    {
        account_t a;
        const char *bad = "test test test test test test test test test test test test";
        account_init(&a);
        CHECK(account_import_mnemonic(&a, bad) != 0, "invalid checksum rejected");
        CHECK(account_is_open(&a) == 0, "invalid checksum does not open account");
        CHECK(open_via_ui(&a, bad) != 0, "UI rejects invalid checksum");
        CHECK(a.screen == ACC_SCR_BAD_CHECKSUM, "UI shows checksum failure");
        CHECK(account_is_open(&a) == 0, "failed UI import stays closed");
    }

    /* Center / New test wallet must not generate a wallet. */
    {
        account_t a;
        account_init(&a);
        account_handle(&a, ACC_IN_CENTER); /* Load is cursor 0; reset and pick New */
        account_wipe(&a);
        account_handle(&a, ACC_IN_DOWN);
        CHECK(a.home_cursor == 1, "home cursor on New test wallet");
        account_handle(&a, ACC_IN_CENTER);
        CHECK(a.screen == ACC_SCR_NEW_DISABLED, "new wallet shows disabled");
        CHECK(account_is_open(&a) == 0, "selecting new wallet does not open account");
        CHECK(a.words[0][0] == 0, "selecting new wallet writes no words");
        account_handle(&a, ACC_IN_LEFT);
        account_handle(&a, ACC_IN_UP);
        account_handle(&a, ACC_IN_CENTER); /* Load test words, not generate */
        CHECK(a.screen == ACC_SCR_WARN, "home Center starts load warning");
        CHECK(account_is_open(&a) == 0, "home Center does not generate a wallet");
    }

    /* No route back to words from Account 1. */
    {
        account_t a;
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "open account for nav test");
        CHECK(a.screen == ACC_SCR_ACCOUNT, "lands on Account 1");
        account_handle(&a, ACC_IN_LEFT);
        CHECK(a.screen == ACC_SCR_ACCOUNT, "Left on Account 1 stays put");
        CHECK(account_words_accessible(&a) == 0, "Account 1 cannot show words");
        account_handle(&a, ACC_IN_CENTER); /* Show address */
        CHECK(a.screen == ACC_SCR_ADDRESS, "Show address opens");
        account_handle(&a, ACC_IN_LEFT);
        CHECK(a.screen == ACC_SCR_ACCOUNT, "Left from address returns to Account 1");
        CHECK(a.screen != ACC_SCR_WORD && a.screen != ACC_SCR_REVIEW,
              "address Left never returns to words");
        CHECK(account_words_accessible(&a) == 0, "still no word access");
    }

    /* Idle timeout helper with a fake clock. */
    {
        CHECK(account_idle_expired(0, ACCOUNT_IDLE_MS - 1) == 0, "idle not yet expired");
        CHECK(account_idle_expired(0, ACCOUNT_IDLE_MS) == 1, "idle expires at 5 min");
        CHECK(account_idle_expired(1000, 1000 + ACCOUNT_IDLE_MS) == 1, "idle uses elapsed time");

        account_t a;
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "open account for timeout");
        account_note_input(&a, 5000);
        CHECK(account_idle_check(&a, 5000 + ACCOUNT_IDLE_MS - 1) == 0, "session holds before timeout");
        CHECK(account_is_open(&a) == 1, "account still open before timeout");
        CHECK(account_idle_check(&a, 5000 + ACCOUNT_IDLE_MS) == 1, "timeout fires");
        CHECK(account_is_open(&a) == 0, "timeout ends session");
        CHECK(a.screen == ACC_SCR_HOME, "timeout returns home");
        CHECK(a.words[0][0] == 0, "timeout clears setup words");
    }

    /* Shared cleanup: unplug/exit/idle wipe entry, address, and return Home. */
    {
        account_t a;
        account_init(&a);
        account_handle(&a, ACC_IN_CENTER);
        account_handle(&a, ACC_IN_CENTER);
        CHECK(a.screen == ACC_SCR_WORD, "word entry started for unplug test");
        CHECK(type_word(&a, "test") == 0, "typed first word before unplug");
        account_wipe(&a);
        CHECK(a.screen == ACC_SCR_HOME, "unplug during entry returns home");
        CHECK(a.words[0][0] == 0, "unplug during entry clears words");
        CHECK(a.entry.len == 0, "unplug during entry clears word entry");
        CHECK(account_is_open(&a) == 0, "unplug during entry leaves account closed");
    }

    {
        account_t a;
        uint8_t zeros[20];
        memset(zeros, 0, sizeof zeros);
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "open account for unplug wipe");
        CHECK(memcmp(a.addr, expect, 20) == 0, "address present before unplug wipe");
        account_wipe(&a);
        CHECK(account_is_open(&a) == 0, "unplug wipe closes account");
        CHECK(a.screen == ACC_SCR_HOME, "unplug wipe redraws home");
        CHECK(memcmp(a.addr, zeros, 20) == 0, "unplug wipe clears address");
        CHECK(account_address(&a) == 0, "unplug wipe hides address pointer");
    }

    /* Never-mounted offline account use still works. */
    {
        account_t a;
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "offline account opens without USB");
        CHECK(account_is_open(&a) == 1, "offline account stays open");
        account_handle(&a, ACC_IN_CENTER); /* Show address */
        CHECK(a.screen == ACC_SCR_ADDRESS, "offline Show address works");
        CHECK(memcmp(account_address(&a), expect, 20) == 0, "offline address matches vector");
        account_handle(&a, ACC_IN_LEFT);
        account_handle(&a, ACC_IN_DOWN); /* End session */
        account_handle(&a, ACC_IN_CENTER);
        CHECK(account_is_open(&a) == 0, "offline explicit exit ends session");
        CHECK(a.screen == ACC_SCR_HOME, "offline explicit exit returns home");
    }

    /* Idle timeout still ends the session after wrap-safe elapsed time. */
    {
        account_t a;
        CHECK(open_via_ui(&a, TEST_MNEMONIC) == 0, "open account for wrap idle");
        account_note_input(&a, 0xFFFFFFF0u);
        CHECK(account_idle_check(&a, 0xFFFFFFF0u + ACCOUNT_IDLE_MS - 1) == 0,
              "wrap idle holds before timeout");
        CHECK(account_idle_check(&a, 0xFFFFFFF0u + ACCOUNT_IDLE_MS) == 1,
              "wrap idle expires at 5 min");
        CHECK(account_is_open(&a) == 0, "wrap idle ends session");
        CHECK(a.screen == ACC_SCR_HOME, "wrap idle returns home");
    }

    printf("\n%s (%d failures)\n", failures ? "FAILED" : "ALL PASS", failures);
    return failures ? 1 : 0;
}
