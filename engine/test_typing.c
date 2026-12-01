#include "rasmkey.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void expect_text(const char *actual, const char *expected, const char *field, int line) {
    if ((!actual && !expected) || (actual && expected && strcmp(actual, expected) == 0)) return;
    fprintf(stderr, "%s:%d: %s expected [%s], got [%s]\n",
            __FILE__, line, field, expected ? expected : "NULL", actual ? actual : "NULL");
    exit(EXIT_FAILURE);
}

static void expect(RasmKeyReply *reply, RasmKeyEdit expected, int line) {
    CHECK(reply);
    RasmKeyEdit edit = rasmkey_reply_view(reply);
    if (edit.handled != expected.handled) {
        fprintf(stderr, "%s:%d: handled expected %d, got %d\n", __FILE__, line, expected.handled, edit.handled);
        exit(EXIT_FAILURE);
    }
    expect_text(edit.commit, expected.commit, "commit", line);
    expect_text(edit.original, expected.original, "original", line);
    expect_text(edit.preedit, expected.preedit, "preedit", line);
    expect_text(edit.candidates, expected.candidates, "candidates", line);
    rasmkey_reply_free(reply);
}

#define EXPECT(reply, ...) expect((reply), (RasmKeyEdit){__VA_ARGS__}, __LINE__)

static RasmKeySession *start(void) {
    RasmKeySession *session = rasmkey_session_new();
    CHECK(session);
    return session;
}

static RasmKeyReply *key(RasmKeySession *session, char key_value, uint32_t layer) {
    return rasmkey_handle(session, RASMKEY_KEY, (uint32_t)(unsigned char)key_value, layer);
}

static RasmKeyReply *event(RasmKeySession *session, uint32_t kind) {
    return rasmkey_handle(session, kind, 0, RASMKEY_BASE);
}

static RasmKeyReply *type_word(RasmKeySession *session, const char *keys) {
    RasmKeyReply *reply = NULL;
    for (; *keys; ++keys) {
        rasmkey_reply_free(reply);
        uint32_t layer = *keys >= 'A' && *keys <= 'Z' ? RASMKEY_SHIFT : RASMKEY_BASE;
        reply = key(session, *keys, layer);
        CHECK(reply && rasmkey_reply_view(reply).preedit);
    }
    return reply;
}

static void test_layout(void) {
    RasmKeySession *session = start();
    const char *base = "ابصدإفغهئجكلمنةطقرستؤعوءيز";
    char repertoire[2 * 2 * 26 + 1] = "";
    size_t length = 0;
    for (uint32_t layer = RASMKEY_BASE; layer <= RASMKEY_SHIFT; ++layer) {
        for (char value = 'a'; value <= 'z'; ++value) {
            RasmKeyReply *reply = key(session, value, layer);
            CHECK(reply);
            RasmKeyEdit edit = rasmkey_reply_view(reply);
            CHECK(edit.handled && !edit.commit);
            if (layer == RASMKEY_BASE) {
                char expected[] = {base[2 * (value - 'a')], base[2 * (value - 'a') + 1], '\0'};
                expect_text(edit.preedit, expected, "base key", __LINE__);
            }
            if (edit.preedit) {
                CHECK(strlen(edit.preedit) == 2);
                memcpy(repertoire + length, edit.preedit, 2);
                length += 2;
                repertoire[length] = '\0';
            }
            rasmkey_reply_free(reply);
            rasmkey_reply_free(event(session, RASMKEY_CANCEL));
        }
    }
    const char *letters = "ابتثجحخدذرزسشصضطظعغفقكلمنهوي";
    for (size_t offset = 0; letters[offset]; offset += 2) {
        char letter[] = {letters[offset], letters[offset + 1], '\0'};
        CHECK(strstr(repertoire, letter));
    }

    const struct { char value; uint32_t layer; const char *text; } punctuation[] = {
        {',', RASMKEY_BASE, "سلام،"},
        {';', RASMKEY_BASE, "سلام؛"},
        {'/', RASMKEY_SHIFT, "سلام؟"},
        {'?', RASMKEY_SHIFT, "سلام؟"},
    };
    for (size_t i = 0; i < LENGTH(punctuation); ++i) {
        EXPECT(type_word(session, "slam"), .handled = true, .preedit = "سلام");
        EXPECT(key(session, punctuation[i].value, punctuation[i].layer),
               .handled = true, .commit = punctuation[i].text);
    }
    EXPECT(type_word(session, "sual"), .handled = true, .preedit = "سؤال");
    EXPECT(key(session, '1', RASMKEY_BASE), .commit = "سؤال");
    EXPECT(key(session, 'x', RASMKEY_ALTERNATE), .handled = true, .preedit = "آ");
    rasmkey_session_free(session);
}

static void test_marks(void) {
    RasmKeySession *session = start();
    const struct { char first; char second; const char *remaining; } orders[] = {
        {'e', 'a', "بّ"}, {'a', 'e', "بَ"},
    };
    for (size_t i = 0; i < LENGTH(orders); ++i) {
        EXPECT(type_word(session, "b"), .handled = true, .preedit = "ب");
        rasmkey_reply_free(key(session, orders[i].first, RASMKEY_SHIFT));
        for (int press = 0; press < 2; ++press) {
            EXPECT(key(session, orders[i].second, RASMKEY_SHIFT), .handled = true, .preedit = "بَّ");
        }
        EXPECT(event(session, RASMKEY_BACKSPACE), .handled = true, .preedit = orders[i].remaining);
        EXPECT(event(session, RASMKEY_BACKSPACE), .handled = true, .preedit = "ب");
        EXPECT(event(session, RASMKEY_BACKSPACE), .handled = true, .preedit = "");
        EXPECT(event(session, RASMKEY_BACKSPACE), 0);
    }

    EXPECT(type_word(session, "bEA"), .handled = true, .preedit = "بَّ");
    const struct { char value; uint32_t layer; const char *text; } marks[] = {
        {'i', RASMKEY_SHIFT, "بِّ"},
        {'o', RASMKEY_SHIFT, "بّْ"},
        {'a', RASMKEY_ALTERNATE, "بًّ"},
        {'i', RASMKEY_ALTERNATE, "بٍّ"},
        {'u', RASMKEY_ALTERNATE, "بٌّ"},
    };
    for (size_t i = 0; i < LENGTH(marks); ++i) {
        EXPECT(key(session, marks[i].value, marks[i].layer), .handled = true, .preedit = marks[i].text);
    }
    rasmkey_session_free(session);
}

static void test_spelling(void) {
    RasmKeySession *session = start();
    const struct { const char *keys; const char *draft; const char *commit; const char *undo; } words[] = {
        {"bxr", "بءر", "بئر ", "بءر "},
        {"sxal", "سءال", "سؤال ", "سءال "},
        {"sual", "سؤال", "سؤال ", NULL},
        {"bxb", "بءب", "بءب ", NULL},
        {"mOxUd", "مْءُد", "مْؤُد ", "مْءُد "},
    };
    for (size_t i = 0; i < LENGTH(words); ++i) {
        EXPECT(type_word(session, words[i].keys), .handled = true, .preedit = words[i].draft);
        EXPECT(event(session, RASMKEY_SPACE), .handled = true, .commit = words[i].commit, .original = words[i].undo);
    }

    const struct { const char *keys; const char *commit; const char *undo; } endings[] = {
        {"ktab", "كتابًا ", "كتابً "},
        {"rHmo", "رحمةً ", NULL},
        {"smax", "سماءً ", NULL},
        {"ktaba", "كتاباً ", NULL},
    };
    for (size_t i = 0; i < LENGTH(endings); ++i) {
        rasmkey_reply_free(type_word(session, endings[i].keys));
        rasmkey_reply_free(key(session, 'a', RASMKEY_ALTERNATE));
        EXPECT(event(session, RASMKEY_SPACE), .handled = true, .commit = endings[i].commit, .original = endings[i].undo);
    }
    rasmkey_session_free(session);
}

static void test_candidates(void) {
    RasmKeySession *session = start();
    const char *choices = "سأل\nسئل";
    const struct {
        uint32_t kind;
        uint32_t value;
        RasmKeyEdit result;
    } resolution[] = {
        {RASMKEY_SELECT_CANDIDATE, 1, {.handled = true, .commit = "سئل "}},
        {RASMKEY_CANCEL, 0, {.handled = true, .commit = "سءل "}},
        {RASMKEY_KEY, 'b', {.handled = true, .commit = "سءل ", .preedit = "ب"}},
        {RASMKEY_KEY, ',', {.handled = true, .commit = "سءل ،"}},
        {RASMKEY_SPACE, 0, {.handled = true, .commit = "سءل "}},
        {RASMKEY_FINISH, 0, {.commit = "سءل "}},
        {RASMKEY_BACKSPACE, 0, {.handled = true, .preedit = "سءل"}},
    };
    for (size_t i = 0; i < LENGTH(resolution); ++i) {
        EXPECT(type_word(session, "sxl"), .handled = true, .preedit = "سءل");
        EXPECT(event(session, RASMKEY_SPACE), .handled = true, .candidates = choices);
        EXPECT(rasmkey_handle(session, RASMKEY_SELECT_CANDIDATE, 99, RASMKEY_BASE), .candidates = choices);
        expect(rasmkey_handle(session, resolution[i].kind, resolution[i].value, RASMKEY_BASE),
               resolution[i].result, __LINE__);
        rasmkey_reply_free(event(session, RASMKEY_CANCEL));
    }
    rasmkey_session_free(session);
}

static void test_reply_lifetime_and_word_growth(void) {
    RasmKeySession *session = start();
    RasmKeyReply *first = key(session, 'b', RASMKEY_BASE);
    CHECK(first);
    CHECK(!rasmkey_handle(session, 42, 0, RASMKEY_BASE));
    CHECK(!rasmkey_handle(session, RASMKEY_KEY, 0xD800, RASMKEY_BASE));
    CHECK(!rasmkey_handle(session, RASMKEY_KEY, 'b', 42));
    for (size_t i = 1; i < 257; ++i) {
        RasmKeyReply *reply = key(session, 'b', RASMKEY_BASE);
        CHECK(reply);
        RasmKeyEdit edit = rasmkey_reply_view(reply);
        CHECK(edit.handled && edit.preedit && strlen(edit.preedit) == 2 * (i + 1));
        rasmkey_reply_free(reply);
    }
    RasmKeyReply *finish = event(session, RASMKEY_FINISH);
    CHECK(finish);
    RasmKeyEdit edit = rasmkey_reply_view(finish);
    CHECK(!edit.handled && edit.commit && strlen(edit.commit) == 514);
    rasmkey_reply_free(finish);
    rasmkey_session_free(session);
    EXPECT(first, .handled = true, .preedit = "ب");
}

int main(void) {
    test_layout();
    test_marks();
    test_spelling();
    test_candidates();
    test_reply_lifetime_and_word_growth();
    RasmKeyEdit empty = rasmkey_reply_view(NULL);
    CHECK(!empty.handled && !empty.commit && !empty.original && !empty.preedit && !empty.candidates);
    return EXIT_SUCCESS;
}
