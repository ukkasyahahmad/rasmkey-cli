#include <ibus.h>
#include <string.h>

#include "rasmkey.h"

#define COMPONENT_NAME "org.freedesktop.IBus.RasmKey"
#define ENGINE_NAME "rasmkey"

typedef struct {
    IBusEngine parent;
    RasmKeySession *session;
    IBusKeymap *keymap;
    char *preedit;
    char *original;
    char *corrected;
    guint candidate_count;
    gboolean right_alt;
    gboolean private_input;
} RasmKeyEngine;

typedef struct {
    IBusEngineClass parent;
} RasmKeyEngineClass;

G_DEFINE_TYPE(RasmKeyEngine, rasmkey_engine, IBUS_TYPE_ENGINE)

static void forget_correction(RasmKeyEngine *self) {
    g_clear_pointer(&self->original, g_free);
    g_clear_pointer(&self->corrected, g_free);
}

static void update_preedit(RasmKeyEngine *self, const char *text, gboolean pending_space) {
    const char *preedit = text ? text : "";
    g_autofree char *visible = pending_space ? g_strconcat(preedit, " ", NULL) : g_strdup(preedit);
    ibus_engine_update_preedit_text_with_mode(
        IBUS_ENGINE(self), ibus_text_new_from_string(visible), (guint)g_utf8_strlen(visible, -1),
        *visible != '\0', IBUS_ENGINE_PREEDIT_COMMIT);
}

static gboolean apply(RasmKeyEngine *self, uint32_t kind, uint32_t value, uint32_t layer) {
    RasmKeyReply *reply = rasmkey_handle(self->session, kind, value, layer);
    if (!reply) {
        return FALSE;
    }
    RasmKeyEdit edit = rasmkey_reply_view(reply);
    if (edit.commit) {
        update_preedit(self, "", FALSE);
        ibus_engine_commit_text(IBUS_ENGINE(self), ibus_text_new_from_string(edit.commit));
        g_clear_pointer(&self->preedit, g_free);
        if (edit.original) {
            self->original = g_strdup(edit.original);
            self->corrected = g_strdup(edit.commit);
        }
    }
    if (edit.preedit) {
        g_free(self->preedit);
        self->preedit = g_strdup(edit.preedit);
        update_preedit(self, self->preedit, FALSE);
    }

    if (edit.candidates) {
        g_auto(GStrv) choices = g_strsplit(edit.candidates, "\n", -1);
        IBusLookupTable *table = ibus_lookup_table_new(9, 0, TRUE, FALSE);
        for (guint i = 0; choices[i]; ++i) {
            ibus_lookup_table_append_candidate(table, ibus_text_new_from_string(choices[i]));
        }
        self->candidate_count = g_strv_length(choices);
        update_preedit(self, self->preedit, TRUE);
        ibus_engine_update_lookup_table(IBUS_ENGINE(self), table, TRUE);
    } else if (self->candidate_count) {
        self->candidate_count = 0;
        ibus_engine_hide_lookup_table(IBUS_ENGINE(self));
    }
    rasmkey_reply_free(reply);
    return edit.handled;
}

static gboolean undo_correction(RasmKeyEngine *self) {
    if (!self->original || !(IBUS_ENGINE(self)->client_capabilities & IBUS_CAP_SURROUNDING_TEXT)) {
        return FALSE;
    }

    IBusText *surrounding = NULL;
    guint cursor = 0;
    guint anchor = 0;
    ibus_engine_get_surrounding_text(IBUS_ENGINE(self), &surrounding, &cursor, &anchor);
    const gchar *text = surrounding ? ibus_text_get_text(surrounding) : NULL;
    const glong size = g_utf8_strlen(self->corrected, -1);
    if (!text || cursor != anchor || cursor < (guint)size || cursor > (guint)g_utf8_strlen(text, -1)) {
        return FALSE;
    }
    const char *end = g_utf8_offset_to_pointer(text, cursor);
    const char *start = g_utf8_offset_to_pointer(text, cursor - (guint)size);
    if ((gsize)(end - start) != strlen(self->corrected) ||
        memcmp(start, self->corrected, (gsize)(end - start)) != 0) {
        return FALSE;
    }

    ibus_engine_delete_surrounding_text(IBUS_ENGINE(self), -(gint)size, (guint)size);
    ibus_engine_commit_text(IBUS_ENGINE(self), ibus_text_new_from_string(self->original));
    forget_correction(self);
    return TRUE;
}

static gboolean process_key(IBusEngine *engine, guint keyval, guint keycode, guint state) {
    RasmKeyEngine *self = (RasmKeyEngine *)engine;
    if (keyval == IBUS_KEY_Alt_R || keyval == IBUS_KEY_ISO_Level3_Shift) {
        self->right_alt = !(state & IBUS_RELEASE_MASK);
        return FALSE;
    }
    if (self->private_input || (state & IBUS_RELEASE_MASK)) {
        return FALSE;
    }

    const guint shortcuts = IBUS_CONTROL_MASK | IBUS_SUPER_MASK | IBUS_META_MASK;
    const gboolean alternate = self->right_alt || (state & IBUS_MOD5_MASK);
    const guint base_keyval = self->keymap && keycode
        ? ibus_keymap_lookup_keysym(self->keymap, (guint16)keycode, 0)
        : keyval;
    const gunichar key = ibus_keyval_to_unicode(base_keyval);
    if ((state & shortcuts) == IBUS_CONTROL_MASK &&
        !(state & (IBUS_SHIFT_MASK | IBUS_MOD1_MASK)) &&
        !alternate && (key == 'z' || key == 'Z') && undo_correction(self)) {
        return TRUE;
    }
    forget_correction(self);

    if ((state & shortcuts) || ((state & IBUS_MOD1_MASK) && !alternate)) {
        return apply(self, RASMKEY_FINISH, 0, RASMKEY_BASE);
    }
    if (alternate && (state & IBUS_SHIFT_MASK)) {
        return apply(self, RASMKEY_FINISH, 0, RASMKEY_BASE);
    }
    if (!alternate) {
        if (self->candidate_count && key >= '1' && key <= '9' &&
            !(state & IBUS_SHIFT_MASK) && key - '1' < self->candidate_count) {
            return apply(self, RASMKEY_SELECT_CANDIDATE, key - '1', RASMKEY_BASE);
        }
        switch (keyval) {
        case IBUS_KEY_space: return apply(self, RASMKEY_SPACE, 0, RASMKEY_BASE);
        case IBUS_KEY_BackSpace: return apply(self, RASMKEY_BACKSPACE, 0, RASMKEY_BASE);
        case IBUS_KEY_Escape: return apply(self, RASMKEY_CANCEL, 0, RASMKEY_BASE);
        default: break;
        }
    }
    const guint layer = alternate ? RASMKEY_ALTERNATE
        : (state & IBUS_SHIFT_MASK) ? RASMKEY_SHIFT : RASMKEY_BASE;
    return apply(self, key ? RASMKEY_KEY : RASMKEY_FINISH, key, layer);
}

static void candidate_clicked(IBusEngine *engine, guint index, guint button, guint state) {
    (void)state;
    if (button == 1) {
        apply((RasmKeyEngine *)engine, RASMKEY_SELECT_CANDIDATE, index, RASMKEY_BASE);
    }
}

static void reset(IBusEngine *engine) {
    RasmKeyEngine *self = (RasmKeyEngine *)engine;
    rasmkey_session_free(self->session);
    self->session = rasmkey_session_new();
    forget_correction(self);
    g_clear_pointer(&self->preedit, g_free);
    self->right_alt = FALSE;
    self->candidate_count = 0;
    update_preedit(self, "", FALSE);
    ibus_engine_hide_lookup_table(engine);
}

static void set_content_type(IBusEngine *engine, guint purpose, guint hints) {
    (void)hints;
    RasmKeyEngine *self = (RasmKeyEngine *)engine;
    self->private_input = purpose == IBUS_INPUT_PURPOSE_PASSWORD || purpose == IBUS_INPUT_PURPOSE_PIN;
    if (self->private_input) {
        reset(engine);
    }
}

static void dispose(GObject *object) {
    RasmKeyEngine *self = (RasmKeyEngine *)object;
    g_clear_pointer(&self->session, rasmkey_session_free);
    g_clear_object(&self->keymap);
    g_clear_pointer(&self->preedit, g_free);
    forget_correction(self);
    G_OBJECT_CLASS(rasmkey_engine_parent_class)->dispose(object);
}

static void rasmkey_engine_init(RasmKeyEngine *self) {
    self->session = rasmkey_session_new();
    self->keymap = ibus_keymap_get("us");
}

static void rasmkey_engine_class_init(RasmKeyEngineClass *klass) {
    G_OBJECT_CLASS(klass)->dispose = dispose;
    IBusEngineClass *engine_class = IBUS_ENGINE_CLASS(klass);
    engine_class->process_key_event = process_key;
    engine_class->candidate_clicked = candidate_clicked;
    engine_class->reset = reset;
    engine_class->focus_out = reset;
    engine_class->disable = reset;
    engine_class->set_content_type = set_content_type;
}

static void bus_disconnected(IBusBus *bus, gpointer user_data) {
    (void)bus;
    (void)user_data;
    ibus_quit();
}

int main(int argc, char **argv) {
    if (argc == 2 && g_str_equal(argv[1], "--version")) {
        g_print("RasmKey IBus 0.1.2\n");
        return 0;
    }
    ibus_init();
    g_autoptr(GObject) bus_object = G_OBJECT(ibus_bus_new());
    IBusBus *bus = IBUS_BUS(bus_object);
    if (!ibus_bus_is_connected(bus)) {
        g_printerr("RasmKey could not connect to IBus.\n");
        return 1;
    }
    g_signal_connect(bus, "disconnected", G_CALLBACK(bus_disconnected), NULL);

    g_autoptr(GObject) factory_object = G_OBJECT(ibus_factory_new(ibus_bus_get_connection(bus)));
    ibus_factory_add_engine(IBUS_FACTORY(factory_object), ENGINE_NAME, rasmkey_engine_get_type());
    if (!ibus_bus_request_name(bus, COMPONENT_NAME, 0)) {
        g_printerr("RasmKey could not register its IBus service.\n");
        return 1;
    }
    ibus_main();
    return 0;
}
