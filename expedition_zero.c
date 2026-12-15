#include <furi.h>
#include <gui/gui.h>
#include <gui/view_port.h>
#include <input/input.h>
#include <storage/storage.h>
#include "battle.h"

#define PREF_DIR EXT_PATH("apps_data/expedition_zero")
#define PREF_FILE PREF_DIR "/language"

static FuriMessageQueue* keys;
static FuriMutex* screen;

static void language_file(int writing) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    // Stored as a single byte. Missing or unknown preferences use English.
    uint8_t value = e0_language();
    if(writing) {
        storage_simply_mkdir(storage, EXT_PATH("apps_data"));
        storage_simply_mkdir(storage, PREF_DIR);
        if(storage_file_open(file, PREF_FILE, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
            storage_file_write(file, &value, 1);
        }
    } else {
        if(storage_file_open(file, PREF_FILE, FSAM_READ, FSOM_OPEN_EXISTING)) {
            if(storage_file_read(file, &value, 1) == 1) e0_set_language(value);
        }
    }
    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
}

static void expedition_draw(Canvas* canvas, void* ctx) {
    UNUSED(ctx);
    furi_mutex_acquire(screen, FuriWaitForever);
    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);
    canvas_draw_xbm(canvas, 0, 0, 128, 64, e0_pixels);
    furi_mutex_release(screen);
}

static void expedition_input(InputEvent* event, void* ctx) {
    UNUSED(ctx);
    if(event->type != InputTypePress) return;
    int key = E0_NONE;
    if(event->key == InputKeyLeft) key = E0_LEFT;
    if(event->key == InputKeyRight) key = E0_RIGHT;
    if(event->key == InputKeyUp) key = E0_UP;
    if(event->key == InputKeyDown) key = E0_DOWN;
    if(event->key == InputKeyOk) key = E0_OK;
    if(event->key == InputKeyBack) key = E0_BACK;
    if(key) furi_message_queue_put(keys, &key, 0);
}

int32_t expedition_zero_app(void* args) {
    UNUSED(args);
    keys = furi_message_queue_alloc(8, sizeof(int));
    screen = furi_mutex_alloc(FuriMutexTypeNormal);
    Gui* gui = furi_record_open(RECORD_GUI);
    ViewPort* viewport = view_port_alloc();
    language_file(0);
    e0_reset();
    view_port_draw_callback_set(viewport, expedition_draw, NULL);
    view_port_input_callback_set(viewport, expedition_input, NULL);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);

    uint32_t previous = furi_get_tick();
    const uint32_t frequency = furi_kernel_get_tick_frequency();
    while(!e0_exit_requested()) {
        int key = E0_NONE;
        uint32_t wait = furi_ms_to_ticks(e0_active() ? 22 : 75);
        if(furi_message_queue_get(keys, &key, wait) != FuriStatusOk) key = E0_NONE;
        uint32_t now = furi_get_tick();
        uint32_t delta = now - previous;
        previous = now;
        int previous_language = e0_language();
        furi_mutex_acquire(screen, FuriWaitForever);
        e0_step((int)((delta * 1000U) / frequency), key);
        furi_mutex_release(screen);
        view_port_update(viewport);
        if(previous_language != e0_language()) language_file(1);
    }
    view_port_enabled_set(viewport, false);
    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    furi_mutex_free(screen);
    furi_message_queue_free(keys);
    return 0;
}
