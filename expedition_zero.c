#include <furi.h>
#include <furi_hal_speaker.h>
#include <gui/gui.h>
#include <gui/view_port.h>
#include <input/input.h>
#include <storage/storage.h>
#include "battle.h"

#define PREF_DIR EXT_PATH("apps_data/expedition_zero")
#define SAVE_FILE PREF_DIR "/chapter10"
#define PREF_FILE PREF_DIR "/language"

static FuriMessageQueue* keys;

static uint8_t save_bytes[8];
static int loaded_extra;

static int state_file(int writing, int progress, int value) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    int ok = 0;
    int length = progress ? 8 : 4;
    const char* path = progress ? SAVE_FILE : PREF_FILE;
    if(writing) {
        storage_simply_mkdir(storage, EXT_PATH("apps_data"));
        storage_simply_mkdir(storage, PREF_DIR);
        if(storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
            int items = e0_extra();
            for(int i=0;i<4;i++) {
                save_bytes[i] = (value >> (i*8)) & 255;
                save_bytes[4+i] = (items >> (i*8)) & 255;
            }
            ok = storage_file_write(file,save_bytes,length) == (uint32_t)length;
        }
    } else {
        value = 0;
        if(storage_file_open(file, path, FSAM_READ, FSOM_OPEN_EXISTING)) {
            int count = storage_file_read(file,save_bytes,length);
            if(count == length || (!progress && count == 1)) {
                ok = 1;
                loaded_extra = 0;
                for(int i=0;i<4;i++) {
                    if(i < count) value |= ((uint32_t)save_bytes[i]) << (8*i);
                    if(progress) loaded_extra |= ((uint32_t)save_bytes[4+i]) << (8*i);
                }
            }
        }
    }
    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    if(writing) return ok;
    return ok ? value : 0;
}

static int playing, previous_level, acquired, retry;
static void silence(void) {
    if(acquired) {
        furi_hal_speaker_stop();
        furi_hal_speaker_release();
    }
    acquired = 0;
    playing = 0;
    previous_level = 0;
}

static void music_step(int ms) {
    e0_audio(ms);
    int hz = e0_frequency();
    int level = e0_strength();
    if(!hz) {
        if(playing) silence();
        return;
    }
    if(!acquired) {
        if(retry > 0) { retry -= ms; return; }
        if(!furi_hal_speaker_acquire(0)) { retry = 500; return; }
        acquired = 1;
    }
    if(playing != hz) {
        furi_hal_speaker_start((float)hz, (float)level / 100.0f);
        playing = hz;
    } else if(previous_level != level) {
        furi_hal_speaker_set_volume((float)level / 100.0f);
    }
    previous_level = level;
}


// The only writer of e0_pixels is the app thread. The GUI thread never
// touches that buffer. It consumes finished snapshots with a zero timeout.
static uint8_t visible_frame[E0_SIZE];
static FuriMessageQueue* frames;
static int press_sent;

static void publish_frame(void) {
    if(furi_message_queue_put(frames,e0_pixels,0) != FuriStatusOk) {
        // There is just one producer. Retire a stale snapshot if the GUI
        // was busy and keep the latest cursor and timing marker instead.
        furi_message_queue_reset(frames);
        furi_message_queue_put(frames,e0_pixels,0);
    }
}

static void expedition_draw(Canvas* canvas, void* ctx) {
    UNUSED(ctx);
    // A redraw requested by the OS can reuse the previous complete frame.
    furi_message_queue_get(frames,visible_frame,0);
    canvas_clear(canvas);
    canvas_set_color(canvas,ColorBlack);
    canvas_draw_xbm(canvas,0,0,128,64,visible_frame);
}

static void expedition_input(InputEvent* event, void* ctx) {
    UNUSED(ctx);
    int key = E0_NONE;
    if(event->key == InputKeyLeft) key = E0_LEFT;
    if(event->key == InputKeyRight) key = E0_RIGHT;
    if(event->key == InputKeyUp) key = E0_UP;
    if(event->key == InputKeyDown) key = E0_DOWN;
    if(event->key == InputKeyOk) key = E0_OK;
    if(event->key == InputKeyBack) key = E0_BACK;
    if(!key) return;
    int mask = 1 << key;
    if(event->type == InputTypeLong) {
        press_sent &= ~mask;
        if(key == E0_BACK) {
            key = E0_HOME;
            furi_message_queue_reset(keys);
            furi_message_queue_put(keys,&key,0);
        }
        return;
    }
    if(event->type == InputTypeShort) {
        // Some input sources deliver only a short event. Never trigger a
        // second action on release after a successfully queued press.
        int handled = press_sent & mask;
        press_sent &= ~mask;
        if(handled) return;
    } else if(event->type == InputTypePress) {
        press_sent &= ~mask;
    } else return;
    if(furi_message_queue_put(keys,&key,0) == FuriStatusOk) {
        if(event->type == InputTypePress) press_sent |= mask;
    } else if(key == E0_BACK) {
        furi_message_queue_reset(keys);
        furi_message_queue_put(keys,&key,0);
        if(event->type == InputTypePress) press_sent |= mask;
    }
}

int32_t expedition_zero_app(void* args) {
    UNUSED(args);
    keys = furi_message_queue_alloc(16, sizeof(int));
    frames = furi_message_queue_alloc(1,E0_SIZE);
    Gui* gui = furi_record_open(RECORD_GUI);
    ViewPort* viewport = view_port_alloc();
    int prefs = state_file(0,0,0);
    int save = state_file(0,1,0);
    e0_set_language(prefs == 1 || (prefs >= 8 && prefs < 16 && (prefs & 1)));
    e0_load(save, loaded_extra, prefs >= 8 && prefs < 16 ? ((prefs >> 1) & 3) : 2);
    prefs = 8 + e0_language() + 2 * e0_volume();
    e0_reset();
    int previous_items = e0_extra();
    publish_frame();
    view_port_draw_callback_set(viewport, expedition_draw, NULL);
    view_port_input_callback_set(viewport, expedition_input, NULL);
    gui_add_view_port(gui, viewport, GuiLayerFullscreen);

    uint32_t previous = furi_get_tick();
    const uint32_t frequency = furi_kernel_get_tick_frequency();
    int frame_ms = 0;
    while(!e0_exit_requested()) {
        int key = E0_NONE;
        uint32_t wait = furi_ms_to_ticks(e0_volume() ? 10 : 20);
        if(furi_message_queue_get(keys, &key, wait) != FuriStatusOk) key = E0_NONE;
        uint32_t now = furi_get_tick();
        uint32_t delta = now - previous;
        previous = now;
        int ms = (int)((delta * 1000U) / frequency);
        frame_ms += ms;
        // Keep the input queue live even when idle animation runs at 12.5 Hz.
        // Every key gets an immediate frame. Music has its own 10 ms cadence.
        if(key || frame_ms >= (e0_active() ? 20 : 80)) {
            int refresh = e0_redraw(frame_ms,key);
            e0_step(frame_ms,key);
            frame_ms = 0;
            if(refresh) {
                publish_frame();
                view_port_update(viewport);
            }
        }
        music_step(ms);
        int next_prefs = 8 + e0_language() + 2 * e0_volume();
        int next_save = e0_saved();
        int failed = 0;
        if(prefs != next_prefs) {
            prefs = next_prefs;
            if(!state_file(1,0,prefs)) failed = 1;
        }
        if(save != next_save || previous_items != e0_extra()) {
            previous_items = e0_extra();
            save = next_save;
            if(!state_file(1,1,save)) failed = 1;
        }
        if(failed) {
            e0_save_failed();
            publish_frame();
            view_port_update(viewport);
        }
    }
    silence();
    view_port_enabled_set(viewport, false);
    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(frames);
    furi_message_queue_free(keys);
    return 0;
}
