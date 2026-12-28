#ifndef WORD_ENTRY_H
#define WORD_ENTRY_H

#include <stddef.h>
#include <stdint.h>

#include "bip39.h"

/* HAL-free BIP-39 word prefix entry. Uses the English word list. */

typedef struct {
    char prefix[BIP39_MAX_WORD_LEN + 1];
    size_t len;
    char letter; /* currently selected next letter, or 0 if none */
} word_entry_t;

void word_entry_clear(word_entry_t *w);
void word_entry_set_prefix(word_entry_t *w, const char *prefix);

uint32_t word_entry_mask(const word_entry_t *w);
int word_entry_letter_count(const word_entry_t *w);
char word_entry_letter_at(const word_entry_t *w, int index);

void word_entry_cycle(word_entry_t *w, int delta);
int word_entry_add_letter(word_entry_t *w);
int word_entry_delete_letter(word_entry_t *w);

int word_entry_prefix_is_word(const word_entry_t *w);
int word_entry_match_count(const word_entry_t *w);
/* Unique completion, complete prefix word, or first match. Empty if none. */
const char *word_entry_candidate(const word_entry_t *w);
/* Accept a complete prefix word or a unique full match. 0 = ok. */
int word_entry_accept(const word_entry_t *w, char out[BIP39_MAX_WORD_LEN + 1]);

#endif
