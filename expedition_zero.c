#include <furi.h>
#include <furi_hal_vibro.h>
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

// Two independent records. Never truncate the active checkpoint.
static uint8_t save_bytes[24];
static int generation, live_slot, motor;
static int transfer(int id, int writing, int length) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    int count = -1;
    const char* path = PREF_FILE;
    if(id==1) path="/ext/apps_data/expedition_zero/slotA12";
    if(id==2) path="/ext/apps_data/expedition_zero/slotB12";
    if(id==3) path=SAVE_FILE;
    if(id==4) path="/ext/apps_data/expedition_zero/controls12";
    if(writing) {
        storage_simply_mkdir(storage, EXT_PATH("apps_data"));
        storage_simply_mkdir(storage, PREF_DIR);
        if(storage_file_open(file,path,FSAM_WRITE,FSOM_CREATE_ALWAYS)) {
            count=storage_file_write(file,save_bytes,length);
            if(!storage_file_sync(file)) count=-1;
        }
    } else if(storage_file_open(file,path,FSAM_READ,FSOM_OPEN_EXISTING)) {
        count=storage_file_read(file,save_bytes,length);
    }
    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    return count;
}

static uint32_t getword(int pos) {
    uint32_t value=0;
    for(int i=0;i<4;i++) value |= ((uint32_t)save_bytes[pos+i]) << (8*i);
    return value;
}
static void setword(int pos,uint32_t value) {
    for(int i=0;i<4;i++) save_bytes[pos+i]=(value>>(8*i))&255;
}
static uint32_t checksum(void) {
    uint32_t crc=4294967295U;
    for(int i=0;i<20;i++) {
        crc ^= save_bytes[i];
        for(int j=0;j<8;j++) {
            if(crc&1) crc=(crc>>1)^3988292384U;
            else crc=crc>>1;
        }
    }
    return ~crc;
}
// Header in little endian order: E, 0, format 1, chapter 1.
static int valid_record(void) {
    return getword(0)==0x01013045 && getword(4)>0 && getword(4)<2147483647 &&
        getword(16)<=7 && getword(20)==checksum();
}
static int read_progress(int sound) {
    int damaged=0;
    int save=0;
    int items=0;
    int trail=0;
    for(int id=1;id<=2;id++) {
        int count=transfer(id,0,24);
        if(count>=0) {
            if(count==24 && valid_record()) {
                e0_load(getword(8),getword(12),sound);
                int seq=getword(4);
                if(!e0_saved()) damaged=1;
                else if(!live_slot || (seq>generation && seq-generation<1073741824) ||
                        (seq<generation && generation-seq>1073741823)) {
                    generation=seq;
                    live_slot=id;
                    save=e0_saved();
                    items=e0_extra();
                    trail=getword(16);
                }
            } else damaged=1;
        }
    }
    if(!live_slot) {
        int count=transfer(3,0,8);
        if(count==8) {
            save=getword(0);
            items=getword(4);
        }
        if(count>=0 && count!=8) damaged=1;
    }
    e0_progress(trail);
    e0_load(save,items,sound);
    if((save || items) && !e0_saved()) damaged=1;
    if(damaged) return e0_saved() ? 1 : 2;
    return 0;
}
static int write_progress(void) {
    int slot=live_slot==1 ? 2 : 1;
    int seq=generation==2147483646 ? 1 : generation+1;
    setword(0,0x01013045);
    setword(4,seq);
    setword(8,e0_saved());
    setword(12,e0_extra());
    setword(16,e0_trail());
    setword(20,checksum());
    if(transfer(slot,1,24)!=24 || transfer(slot,0,24)!=24 || !valid_record()) return 0;
    if((int)getword(4)!=seq || (int)getword(8)!=e0_saved() ||
       (int)getword(12)!=e0_extra() || (int)getword(16)!=e0_trail()) return 0;
    generation=seq;
    live_slot=slot;
    return 1;
}
static int controls(void) {
    return 8+e0_language()+2*e0_volume()+16*e0_options();
}
static int init_game(void) {
    int prefs=12;
    if(transfer(4,0,4)==4 && getword(0)<192 && (getword(0)&8)) prefs=getword(0);
    else {
        int count=transfer(0,0,4);
        if(count==1 || count==4) {
            if(save_bytes[0]==1) prefs=13;
            if(save_bytes[0]>=8 && save_bytes[0]<16) prefs=save_bytes[0];
        }
    }
    e0_set_language(prefs&1);
    e0_config(prefs>>4);
    int status=read_progress((prefs>>1)&3);
    e0_reset();
    if(status) e0_restore_notice(status);
    return controls();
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
    int prefs=init_game();
    int save=e0_saved();
    int trail=e0_trail();
    int cooldown=0;
    int warned=0;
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
        if(motor!=e0_vibration()) {
            motor=e0_vibration();
            furi_hal_vibro_on(motor!=0);
        }
        if(cooldown>0) cooldown-=ms;
        if(cooldown<=0 || e0_exit_requested()) {
            int failed=0;
            if(prefs!=controls()) {
                setword(0,controls());
                if(transfer(4,1,4)==4) prefs=controls();
                else failed=1;
            }
            if(e0_saved() && (save!=e0_saved() || previous_items!=e0_extra() || trail!=e0_trail())) {
                if(write_progress()) {
                    save=e0_saved();
                    previous_items=e0_extra();
                    trail=e0_trail();
                } else failed=1;
            }
            if(failed) {
                cooldown=2000;
                if(!warned && !e0_exit_requested()) {
                    e0_save_failed();
                    publish_frame();
                    view_port_update(viewport);
                }
            }
            warned=failed;
        }
    }
    if(motor) furi_hal_vibro_on(0);
    silence();
    view_port_enabled_set(viewport, false);
    gui_remove_view_port(gui, viewport);
    view_port_free(viewport);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(frames);
    furi_message_queue_free(keys);
    return 0;
}
