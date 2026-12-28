#include "word_entry.h"

#include <string.h>

static void refresh_letter(word_entry_t *w) {
    uint32_t mask = word_entry_mask(w);
    if (mask == 0) {
        w->letter = 0;
        return;
    }
    if (w->letter >= 'a' && w->letter <= 'z' &&
        (mask & (1u << (w->letter - 'a')))) {
        return;
    }
    for (int i = 0; i < 26; i++) {
        if (mask & (1u << i)) {
            w->letter = (char)('a' + i);
            return;
        }
    }
    w->letter = 0;
}

void word_entry_clear(word_entry_t *w) {
    memset(w, 0, sizeof(*w));
    refresh_letter(w);
}

void word_entry_set_prefix(word_entry_t *w, const char *prefix) {
    word_entry_clear(w);
    if (!prefix) return;
    size_t n = strlen(prefix);
    if (n > BIP39_MAX_WORD_LEN) n = BIP39_MAX_WORD_LEN;
    memcpy(w->prefix, prefix, n);
    w->prefix[n] = 0;
    w->len = n;
    refresh_letter(w);
}

uint32_t word_entry_mask(const word_entry_t *w) {
    if (w->len == 0) {
        uint32_t res = 0;
        for (int i = 0; i < BIP39_WORD_COUNT; i++) {
            char c = BIP39_WORDLIST_ENGLISH[i][0];
            if (c >= 'a' && c <= 'z') res |= 1u << (c - 'a');
        }
        return res;
    }
    return mnemonic_word_completion_mask(w->prefix, w->len);
}

int word_entry_letter_count(const word_entry_t *w) {
    uint32_t mask = word_entry_mask(w);
    int n = 0;
    for (int i = 0; i < 26; i++) {
        if (mask & (1u << i)) n++;
    }
    return n;
}

char word_entry_letter_at(const word_entry_t *w, int index) {
    uint32_t mask = word_entry_mask(w);
    int n = 0;
    for (int i = 0; i < 26; i++) {
        if (mask & (1u << i)) {
            if (n == index) return (char)('a' + i);
            n++;
        }
    }
    return 0;
}

void word_entry_cycle(word_entry_t *w, int delta) {
    int n = word_entry_letter_count(w);
    if (n <= 0) {
        w->letter = 0;
        return;
    }
    int idx = 0;
    for (int i = 0; i < n; i++) {
        if (word_entry_letter_at(w, i) == w->letter) {
            idx = i;
            break;
        }
    }
    idx += delta;
    while (idx < 0) idx += n;
    idx %= n;
    w->letter = word_entry_letter_at(w, idx);
}

int word_entry_add_letter(word_entry_t *w) {
    if (w->len >= BIP39_MAX_WORD_LEN) return -1;
    if (w->letter < 'a' || w->letter > 'z') return -1;
    uint32_t mask = word_entry_mask(w);
    if ((mask & (1u << (w->letter - 'a'))) == 0) return -1;
    w->prefix[w->len++] = w->letter;
    w->prefix[w->len] = 0;
    w->letter = 0;
    refresh_letter(w);
    return 0;
}

int word_entry_delete_letter(word_entry_t *w) {
    if (w->len == 0) return -1;
    w->len--;
    w->prefix[w->len] = 0;
    w->letter = 0;
    refresh_letter(w);
    return 0;
}

int word_entry_prefix_is_word(const word_entry_t *w) {
    if (w->len == 0) return 0;
    char buf[BIP39_MAX_WORD_LEN + 1];
    memset(buf, 0, sizeof buf);
    memcpy(buf, w->prefix, w->len);
    found_word found = mnemonic_find_word(buf);
    return found.index >= 0 && found.length == w->len;
}

int word_entry_match_count(const word_entry_t *w) {
    int n = 0;
    if (w->len == 0) return BIP39_WORD_COUNT;
    for (int i = 0; i < BIP39_WORD_COUNT; i++) {
        if (strncmp(BIP39_WORDLIST_ENGLISH[i], w->prefix, w->len) == 0) n++;
    }
    return n;
}

const char *word_entry_candidate(const word_entry_t *w) {
    if (w->len == 0) return "";
    if (word_entry_prefix_is_word(w)) return w->prefix;
    if (word_entry_match_count(w) == 1) {
        const char *full = mnemonic_complete_word(w->prefix, w->len);
        return full ? full : "";
    }
    const char *first = mnemonic_complete_word(w->prefix, w->len);
    return first ? first : "";
}

int word_entry_accept(const word_entry_t *w, char out[BIP39_MAX_WORD_LEN + 1]) {
    memset(out, 0, BIP39_MAX_WORD_LEN + 1);
    if (word_entry_prefix_is_word(w)) {
        memcpy(out, w->prefix, w->len);
        return 0;
    }
    if (w->len > 0 && word_entry_match_count(w) == 1) {
        const char *full = mnemonic_complete_word(w->prefix, w->len);
        if (!full) return -1;
        size_t n = strlen(full);
        if (n > BIP39_MAX_WORD_LEN) return -1;
        memcpy(out, full, n);
        return 0;
    }
    return -1;
}
