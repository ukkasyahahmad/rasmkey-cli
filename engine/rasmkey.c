#include "rasmkey.h"

#include <stdlib.h>
#include <string.h>

#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef uint_least16_t Character;

enum Mark {
    FATHATAIN = 0x064B,
    DAMMATAIN = 0x064C,
    KASRATAIN = 0x064D,
    FATHAH = 0x064E,
    DAMMAH = 0x064F,
    KASRAH = 0x0650,
    SHADDA = 0x0651,
    SUKUN = 0x0652,
};

enum MarkSlot { NO_MARK, VOWEL_SLOT, SHADDA_SLOT };

typedef struct {
    Character base;
    Character vowel;
    bool shadda;
    enum MarkSlot last_mark;
} Letter;

typedef struct {
    const Letter *letters;
    size_t length;
} Word;

static const Character *const lexicon[] = {u"بئر", u"سؤال", u"سأل", u"سئل", u"شيء", u"قراءة"};

struct RasmKeySession {
    Letter *letters;
    size_t length;
    size_t capacity;
    const Character *candidates[LENGTH(lexicon)];
    size_t candidate_count;
};

struct RasmKeyReply {
    bool handled;
    char *commit;
    char *original;
    char *preedit;
    char *candidates;
};

enum KeyKind { UNMAPPED, LETTER_KEY, MARK_KEY, LITERAL_KEY };

typedef struct {
    enum KeyKind kind;
    Character symbol;
} MappedKey;

static MappedKey map_key(uint32_t key, uint32_t layer) {
    static const Character base[] = u"ابصدإفغهئجكلمنةطقرستؤعوءيز";
    static const MappedKey shift[26] = {
        ['a' - 'a'] = {MARK_KEY, FATHAH},
        ['c' - 'a'] = {LETTER_KEY, u'ض'},
        ['d' - 'a'] = {LETTER_KEY, u'ذ'},
        ['e' - 'a'] = {MARK_KEY, SHADDA},
        ['h' - 'a'] = {LETTER_KEY, u'ح'},
        ['i' - 'a'] = {MARK_KEY, KASRAH},
        ['k' - 'a'] = {LETTER_KEY, u'خ'},
        ['o' - 'a'] = {MARK_KEY, SUKUN},
        ['p' - 'a'] = {LETTER_KEY, u'ظ'},
        ['s' - 'a'] = {LETTER_KEY, u'ش'},
        ['t' - 'a'] = {LETTER_KEY, u'ث'},
        ['u' - 'a'] = {MARK_KEY, DAMMAH},
        ['x' - 'a'] = {LETTER_KEY, u'أ'},
        ['y' - 'a'] = {LETTER_KEY, u'ى'},
    };
    static const MappedKey alternate[26] = {
        ['a' - 'a'] = {MARK_KEY, FATHATAIN},
        ['i' - 'a'] = {MARK_KEY, KASRATAIN},
        ['u' - 'a'] = {MARK_KEY, DAMMATAIN},
        ['x' - 'a'] = {LETTER_KEY, u'آ'},
    };

    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    if (key >= 'a' && key <= 'z') {
        size_t index = key - 'a';
        if (layer == RASMKEY_ALTERNATE) return alternate[index];
        if (layer == RASMKEY_SHIFT && shift[index].kind != UNMAPPED) return shift[index];
        return (MappedKey){LETTER_KEY, base[index]};
    }
    if ((key == '?' && layer != RASMKEY_ALTERNATE) || (key == '/' && layer == RASMKEY_SHIFT)) {
        return (MappedKey){LITERAL_KEY, u'؟'};
    }
    if (layer == RASMKEY_BASE) {
        if (key == ',') return (MappedKey){LITERAL_KEY, u'،'};
        if (key == ';') return (MappedKey){LITERAL_KEY, u'؛'};
    }
    return (MappedKey){UNMAPPED, 0};
}

static void apply_mark(Letter *letter, Character mark) {
    if (mark == SHADDA) {
        if (!letter->shadda) {
            letter->shadda = true;
            letter->last_mark = SHADDA_SLOT;
        }
    } else if (letter->vowel != mark) {
        letter->vowel = mark;
        letter->last_mark = VOWEL_SLOT;
    }
}

static bool remove_mark(Letter *letter) {
    switch (letter->last_mark) {
    case SHADDA_SLOT:
        letter->shadda = false;
        letter->last_mark = letter->vowel ? VOWEL_SLOT : NO_MARK;
        return true;
    case VOWEL_SLOT:
        letter->vowel = 0;
        letter->last_mark = letter->shadda ? SHADDA_SLOT : NO_MARK;
        return true;
    case NO_MARK:
        return false;
    }
    return false;
}

enum VowelStrength { NO_VOWEL, SUKUN_STRENGTH, FATHAH_STRENGTH, DAMMAH_STRENGTH, KASRAH_STRENGTH };

static enum VowelStrength vowel_strength(Character mark) {
    switch (mark) {
    case FATHAH:
    case FATHATAIN: return FATHAH_STRENGTH;
    case DAMMAH:
    case DAMMATAIN: return DAMMAH_STRENGTH;
    case KASRAH:
    case KASRATAIN: return KASRAH_STRENGTH;
    case SUKUN: return SUKUN_STRENGTH;
    default: return NO_VOWEL;
    }
}

static Character hamzah_from_marks(Word word, size_t index) {
    enum VowelStrength current = vowel_strength(word.letters[index].vowel);
    if (index == 0) {
        if (current == KASRAH_STRENGTH) return u'إ';
        if (current == FATHAH_STRENGTH || current == DAMMAH_STRENGTH) return u'أ';
        return u'ء';
    }

    Letter previous = word.letters[index - 1];
    // Long vowels and glides use exact lexicon matches until covered by rules.
    switch (previous.base) {
    case u'ا':
    case u'و':
    case u'ي':
    case u'ى':
    case u'آ': return u'ء';
    }
    enum VowelStrength strongest = vowel_strength(previous.vowel);
    if (strongest == NO_VOWEL) return u'ء';
    if (index + 1 != word.length) {
        if (current == NO_VOWEL) return u'ء';
        if (current > strongest) strongest = current;
    }
    switch (strongest) {
    case KASRAH_STRENGTH: return u'ئ';
    case DAMMAH_STRENGTH: return u'ؤ';
    case FATHAH_STRENGTH: return u'أ';
    default: return u'ء';
    }
}

static bool is_hamzah(Character base) {
    switch (base) {
    case u'ء':
    case u'أ':
    case u'إ':
    case u'ؤ':
    case u'ئ':
    case u'آ': return true;
    default: return false;
    }
}

static bool matches_lexicon(Word word, const Character *entry) {
    size_t index = 0;
    for (; index < word.length && entry[index]; ++index) {
        Character base = word.letters[index].base;
        if (base != entry[index] && (base != u'ء' || !is_hamzah(entry[index]))) return false;
    }
    return index == word.length && entry[index] == 0;
}

static bool needs_fathatain_alif(Character base) {
    switch (base) {
    case u'ا':
    case u'أ':
    case u'آ':
    case u'ى':
    case u'ة':
    case u'ء': return false;
    default: return true;
    }
}

typedef struct {
    const Character *lexicon_entry;
    bool use_marks;
    bool complete_fathatain;
} Spelling;

static const Spelling literal = {0};

static Character spelled_base(Word word, size_t index, Spelling spelling) {
    if (spelling.lexicon_entry) return spelling.lexicon_entry[index];
    Character base = word.letters[index].base;
    if (spelling.use_marks && base == u'ء') return hamzah_from_marks(word, index);
    return base;
}

static char *append_character(char *text, Character character) {
    // The engine emits only ASCII and Arabic scalars below U+0800.
    if (character < 0x80) {
        *text++ = (char)character;
    } else {
        *text++ = (char)(0xC0 | (character >> 6));
        *text++ = (char)(0x80 | (character & 0x3F));
    }
    return text;
}

static char *write_word(char *text, Word word, Spelling spelling) {
    Character base = 0;
    for (size_t index = 0; index < word.length; ++index) {
        Letter letter = word.letters[index];
        base = spelled_base(word, index, spelling);
        text = append_character(text, base);
        // Canonical order puts sukun after shadda, and the other vowels before it.
        if (letter.vowel && letter.vowel != SUKUN) text = append_character(text, letter.vowel);
        if (letter.shadda) text = append_character(text, SHADDA);
        if (letter.vowel == SUKUN) text = append_character(text, SUKUN);
    }
    if (spelling.complete_fathatain && word.length &&
        word.letters[word.length - 1].vowel == FATHATAIN && needs_fathatain_alif(base)) {
        text = append_character(text, u'ا');
    }
    return text;
}

static size_t word_capacity(Word word) {
    // Each letter can carry two marks. Allow room for alif, space, punctuation and NUL.
    return word.length <= (SIZE_MAX - 6) / 6 ? word.length * 6 + 6 : 0;
}

static char *render_word(Word word, Spelling spelling, bool space, Character punctuation) {
    size_t capacity = word_capacity(word);
    if (!capacity) return NULL;
    char *text = malloc(capacity);
    if (!text) return NULL;
    char *end = write_word(text, word, spelling);
    if (space) *end++ = ' ';
    if (punctuation) end = append_character(end, punctuation);
    *end = '\0';
    return text;
}

static char *render_candidates(Word word, const Character *const *candidates, size_t count) {
    size_t capacity = word_capacity(word);
    if (!capacity || count > SIZE_MAX / capacity) return NULL;
    char *text = malloc(count * capacity);
    if (!text) return NULL;
    char *end = text;
    for (size_t index = 0; index < count; ++index) {
        if (index) *end++ = '\n';
        end = write_word(end, word, (Spelling){.lexicon_entry = candidates[index], .complete_fathatain = true});
    }
    *end = '\0';
    return text;
}

static Word session_word(const RasmKeySession *session) {
    return (Word){session->letters, session->length};
}

static void clear_session(RasmKeySession *session) {
    session->length = 0;
    session->candidate_count = 0;
}

static bool reserve_letter(RasmKeySession *session) {
    if (session->length < session->capacity) return true;
    const size_t limit = SIZE_MAX / sizeof(Letter);
    if (session->capacity == limit) return false;
    size_t capacity = session->capacity ? session->capacity : 8;
    capacity = capacity <= limit / 2 ? capacity * 2 : limit;
    Letter *letters = realloc(session->letters, capacity * sizeof(Letter));
    if (!letters) return false;
    session->letters = letters;
    session->capacity = capacity;
    return true;
}

static bool commit_word(RasmKeySession *session, RasmKeyReply *reply, Spelling spelling,
                        bool space, Character punctuation, bool offer_undo) {
    Word word = session_word(session);
    reply->commit = render_word(word, spelling, space, punctuation);
    if (!reply->commit) return false;
    if (offer_undo) {
        reply->original = render_word(word, literal, space, punctuation);
        if (!reply->original) return false;
        if (strcmp(reply->original, reply->commit) == 0) {
            free(reply->original);
            reply->original = NULL;
        }
    }
    clear_session(session);
    reply->handled = true;
    return true;
}

static bool finish(RasmKeySession *session, RasmKeyReply *reply) {
    if (!session->length) return true;
    if (!commit_word(session, reply, literal, session->candidate_count != 0, 0, false)) return false;
    reply->handled = false;
    return true;
}

static bool type_key(RasmKeySession *session, RasmKeyReply *reply, MappedKey key) {
    const bool pending = session->candidate_count != 0;
    if (key.kind == LITERAL_KEY) {
        return commit_word(session, reply, literal, pending, key.symbol, false);
    }
    if (pending) {
        reply->commit = render_word(session_word(session), literal, true, 0);
        if (!reply->commit) return false;
    }

    if (key.kind == LETTER_KEY) {
        Letter first = {.base = key.symbol};
        if (pending) {
            reply->preedit = render_word((Word){&first, 1}, literal, false, 0);
            if (!reply->preedit) return false;
            session->letters[0] = first;
            session->length = 1;
        } else {
            if (!reserve_letter(session)) return false;
            session->letters[session->length++] = first;
            reply->preedit = render_word(session_word(session), literal, false, 0);
            if (!reply->preedit) {
                --session->length;
                return false;
            }
        }
    } else if (!pending && session->length) {
        Letter *last = &session->letters[session->length - 1];
        Letter before = *last;
        apply_mark(last, key.symbol);
        reply->preedit = render_word(session_word(session), literal, false, 0);
        if (!reply->preedit) {
            *last = before;
            return false;
        }
    } else if (pending) {
        session->length = 0;
    }

    session->candidate_count = 0;
    reply->handled = true;
    return true;
}

static bool space(RasmKeySession *session, RasmKeyReply *reply) {
    if (!session->length) return true;
    if (session->candidate_count) return commit_word(session, reply, literal, true, 0, false);

    Word word = session_word(session);
    Spelling spelling = {.complete_fathatain = true};
    bool has_generic_hamzah = false;
    for (size_t index = 0; index < word.length; ++index) {
        if (word.letters[index].base == u'ء') {
            has_generic_hamzah = true;
            if (hamzah_from_marks(word, index) != u'ء') {
                spelling.use_marks = true;
                return commit_word(session, reply, spelling, true, 0, true);
            }
        }
    }

    if (has_generic_hamzah) {
        size_t count = 0;
        for (size_t index = 0; index < LENGTH(lexicon); ++index) {
            if (matches_lexicon(word, lexicon[index])) session->candidates[count++] = lexicon[index];
        }
        if (count > 1) {
            reply->candidates = render_candidates(word, session->candidates, count);
            if (!reply->candidates) return false;
            session->candidate_count = count;
            reply->handled = true;
            return true;
        }
        if (count == 1) spelling.lexicon_entry = session->candidates[0];
    }
    return commit_word(session, reply, spelling, true, 0, true);
}

static bool backspace(RasmKeySession *session, RasmKeyReply *reply) {
    if (!session->length) return true;
    size_t length = session->length;
    Letter *last = &session->letters[length - 1];
    Letter before = *last;
    if (!session->candidate_count && !remove_mark(last)) --session->length;
    reply->preedit = render_word(session_word(session), literal, false, 0);
    if (!reply->preedit) {
        session->length = length;
        *last = before;
        return false;
    }
    session->candidate_count = 0;
    reply->handled = true;
    return true;
}

static bool cancel(RasmKeySession *session, RasmKeyReply *reply) {
    if (session->candidate_count) return commit_word(session, reply, literal, true, 0, false);
    if (!session->length) return true;
    reply->preedit = render_word((Word){0}, literal, false, 0);
    if (!reply->preedit) return false;
    clear_session(session);
    reply->handled = true;
    return true;
}

static bool select_candidate(RasmKeySession *session, RasmKeyReply *reply, uint32_t index) {
    if (index < session->candidate_count) {
        Spelling spelling = {.lexicon_entry = session->candidates[index], .complete_fathatain = true};
        return commit_word(session, reply, spelling, true, 0, false);
    }
    if (!session->candidate_count) return true;
    reply->candidates = render_candidates(session_word(session), session->candidates, session->candidate_count);
    return reply->candidates != NULL;
}

RasmKeySession *rasmkey_session_new(void) {
    return calloc(1, sizeof(RasmKeySession));
}

void rasmkey_session_free(RasmKeySession *session) {
    if (session) free(session->letters);
    free(session);
}

RasmKeyReply *rasmkey_handle(RasmKeySession *session, uint32_t kind, uint32_t value, uint32_t layer) {
    if (!session || kind > RASMKEY_SELECT_CANDIDATE) return NULL;
    if (kind == RASMKEY_KEY &&
        (layer > RASMKEY_ALTERNATE || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))) {
        return NULL;
    }

    RasmKeyReply *reply = calloc(1, sizeof(RasmKeyReply));
    if (!reply) return NULL;
    bool success;
    switch (kind) {
    case RASMKEY_KEY: {
        MappedKey key = map_key(value, layer);
        success = key.kind == UNMAPPED ? finish(session, reply) : type_key(session, reply, key);
        break;
    }
    case RASMKEY_SPACE: success = space(session, reply); break;
    case RASMKEY_BACKSPACE: success = backspace(session, reply); break;
    case RASMKEY_FINISH: success = finish(session, reply); break;
    case RASMKEY_CANCEL: success = cancel(session, reply); break;
    case RASMKEY_SELECT_CANDIDATE: success = select_candidate(session, reply, value); break;
    default: success = false; break;
    }
    if (success) return reply;
    rasmkey_reply_free(reply);
    return NULL;
}

RasmKeyEdit rasmkey_reply_view(const RasmKeyReply *reply) {
    if (!reply) return (RasmKeyEdit){0};
    return (RasmKeyEdit){reply->handled, reply->commit, reply->original, reply->preedit, reply->candidates};
}

void rasmkey_reply_free(RasmKeyReply *reply) {
    if (!reply) return;
    free(reply->commit);
    free(reply->original);
    free(reply->preedit);
    free(reply->candidates);
    free(reply);
}
