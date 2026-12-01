#include <ibus.h>

static void commit_text(IBusInputContext *context, IBusText *text, GString *result) {
    (void)context;
    g_string_append(result, ibus_text_get_text(text));
}

static void send(IBusInputContext *context, guint keyval, guint keycode, guint state) {
    g_assert_true(ibus_input_context_process_key_event(context, keyval, keycode, state));
}

static void expect_commit(GString *result, const char *expected) {
    for (guint retry = 0; retry < 50 && !*result->str; ++retry) {
        while (g_main_context_iteration(NULL, FALSE)) {}
        g_usleep(20000);
    }
    g_assert_cmpstr(result->str, ==, expected);
    g_string_truncate(result, 0);
}

int main(void) {
    ibus_init();
    g_autoptr(GObject) connection = G_OBJECT(ibus_bus_new());
    IBusBus *bus = IBUS_BUS(connection);
    g_assert_true(ibus_bus_is_connected(bus));

    g_autoptr(GObject) client = G_OBJECT(ibus_bus_create_input_context(bus, "rasmkey-smoke"));
    g_assert_nonnull(client);
    IBusInputContext *context = IBUS_INPUT_CONTEXT(client);
    g_autoptr(GString) result = g_string_new("");
    g_signal_connect(context, "commit-text", G_CALLBACK(commit_text), result);
    ibus_input_context_set_capabilities(context, IBUS_CAP_FOCUS | IBUS_CAP_PREEDIT_TEXT |
        IBUS_CAP_LOOKUP_TABLE);
    ibus_input_context_focus_in(context);
    ibus_input_context_set_engine(context, "rasmkey");

    IBusEngineDesc *selected = NULL;
    for (guint retry = 0; retry < 100; ++retry) {
        selected = ibus_input_context_get_engine(context);
        if (selected && g_str_equal(ibus_engine_desc_get_name(selected), "rasmkey")) {
            break;
        }
        g_usleep(50000);
    }
    g_assert_nonnull(selected);
    g_assert_cmpstr(ibus_engine_desc_get_name(selected), ==, "rasmkey");

    send(context, IBUS_KEY_s, 31, 0);
    send(context, IBUS_KEY_l, 38, 0);
    send(context, IBUS_KEY_a, 30, 0);
    send(context, IBUS_KEY_m, 50, 0);
    send(context, IBUS_KEY_space, 57, 0);
    expect_commit(result, "سلام ");

    send(context, IBUS_KEY_b, 48, 0);
    send(context, IBUS_KEY_E, 18, IBUS_SHIFT_MASK);
    send(context, IBUS_KEY_A, 30, IBUS_SHIFT_MASK);
    send(context, IBUS_KEY_I, 23, IBUS_SHIFT_MASK);
    send(context, IBUS_KEY_space, 57, 0);
    expect_commit(result, "بِّ ");

    send(context, IBUS_KEY_b, 48, 0);
    send(context, IBUS_KEY_x, 45, 0);
    send(context, IBUS_KEY_r, 19, 0);
    send(context, IBUS_KEY_space, 57, 0);
    expect_commit(result, "بئر ");

    send(context, IBUS_KEY_s, 31, 0);
    send(context, IBUS_KEY_x, 45, 0);
    send(context, IBUS_KEY_l, 38, 0);
    send(context, IBUS_KEY_space, 57, 0);
    send(context, IBUS_KEY_2, 3, 0);
    expect_commit(result, "سئل ");
    ibus_input_context_focus_out(context);
    g_print("IBus composition, diacritics, spelling, and numbered selection passed.\n");
    return 0;
}
