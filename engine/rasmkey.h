#ifndef RASMKEY_H
#define RASMKEY_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RASMKEY_KEY 0
#define RASMKEY_SPACE 1
#define RASMKEY_BACKSPACE 2
#define RASMKEY_FINISH 3
#define RASMKEY_CANCEL 4
#define RASMKEY_SELECT_CANDIDATE 5

#define RASMKEY_BASE 0
#define RASMKEY_SHIFT 1
#define RASMKEY_ALTERNATE 2

typedef struct RasmKeySession RasmKeySession;
typedef struct RasmKeyReply RasmKeyReply;

typedef struct {
    bool handled;
    const char *commit;
    const char *original;
    const char *preedit;
    const char *candidates;
} RasmKeyEdit;

RasmKeySession *rasmkey_session_new(void);
void rasmkey_session_free(RasmKeySession *session);

// Calls for the same session must be serialized. Free each non-null reply.
// Value is a Unicode scalar for KEY and a zero-based index for SELECT_CANDIDATE.
RasmKeyReply *rasmkey_handle(RasmKeySession *session, uint32_t kind, uint32_t value, uint32_t layer);

// Text is UTF-8 and lives until reply is freed. Candidates are separated by LF.
RasmKeyEdit rasmkey_reply_view(const RasmKeyReply *reply);
void rasmkey_reply_free(RasmKeyReply *reply);

#ifdef __cplusplus
}
#endif

#endif
