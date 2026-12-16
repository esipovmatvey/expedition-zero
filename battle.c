// Expedition Zero. Integer-only simulation and 128 x 64 monochrome renderer.
// Platform code delivers elapsed milliseconds and at most one key press per step.
#include "battle.h"
#include "art.h"

#define CHOICE 0
#define ATTACK 1
#define CHARGE 2
#define IMPACT 3
#define VICTORY 4
#define DEFEAT 5
#define SECOND_PHASE 6
#define EXITING 7
#define WARNING 8
#define WARNING_MS 2000

#define BATTLE 0
#define PAUSE 1
#define ACTION_HELP 2
#define DEFENSE_HELP 3
#define CONFIRM_RESET 4
#define CONFIRM_EXIT 5
#define SKILLS 6
#define SETTINGS 7

static int language = E0_EN;
static int choice;

#define HIT 0
#define SKILL 1
#define POTION 2
#define COUNTER 3

#define CLEAVE 0
#define FLURRY 1
#define LAST_STAND 2

#define NORMAL 0
#define QUICK 1
#define DOUBLE_THRUST 2
#define CRUSH 3
#define COMBO 4
#define FURY 5
#define ROOTS 6
#define REVERSE 7
#define CHIMING 8
#define PLUNGE 9
#define GOAL 26
#define RESTORE 27

static int trail=0,checkpoint=0,scene_id,pages,after_story,restore_status;
static int options_set=0,draft_options=0,fx_id=0,fx_time=0,pulse_ms=0,perfect=0;
int e0_trail(void) { return checkpoint; }
void e0_progress(int v) { checkpoint=v&7; trail=checkpoint; }
int e0_options(void) { return options_set; }
void e0_config(int v) { options_set=v; }


#define MISSED 0
#define PARRIED 1
#define EVADED 2

uint8_t e0_pixels[E0_SIZE];
static int mode, panel, selected, menu, move_id, elapsed, anim;
static int hp, enemy_hp, ap, potions, phase, turn, strike, streak, outcome;
static int duration, rng, landed, change, error_msg, parries, dodges, counters;
static int late;
static void effect(int id,int length) {
    fx_id=id;
    fx_time=0;
    pulse_ms=length;
}
static int skill_id, skill_error, skill_damage, gain;
static int pattern, available, pattern_count, strike_count, delay_ms, strike_damage;

static int lesser(int a, int b) {
    return a < b ? a : b;
}

static int greater(int a, int b) {
    return a > b ? a : b;
}

static int divide(int a, int b) {
    return a / b;
}

static int skill_cost(int id) {
    return id == CLEAVE ? 2 : (id == FLURRY ? 3 : 5);
}

static int damage_per_hit(int id) {
    if(id == CLEAVE) return 45;
    if(id == FLURRY) return 20;
    return hp < 30 ? 120 : 90;
}

static int wave_size(int id) {
    if(id==REVERSE || id==PLUNGE) return 2;
    if(id==CHIMING) return 3;
    if(id == DOUBLE_THRUST) return 2;
    if(id == COMBO) return 4;
    if(id == FURY) return 5;
    return 1;
}

// Each run of the marker lasts exactly this long, excluding the heavy windup.
static int travel_ms(int id, int hit_number) {
    if(id==ROOTS) return 1580;
    if(id==REVERSE) return hit_number==1 ? 1340 : 1140;
    if(id==CHIMING) return hit_number==2 ? 1520 : 1080;
    if(id==PLUNGE) return hit_number==1 ? 1350 : 880;
    if(id == QUICK) return 740;
    if(id == DOUBLE_THRUST) return 1240;
    if(id == CRUSH) return 1830;
    if(id == COMBO) return 940;
    if(id == FURY) return 1300 - 150 * (hit_number - 1);
    return 1450;
}

static int rest_ms(void) {
    if(strike >= strike_count || hp == 0) return 730;
    if(pattern==CHIMING) return 370;
    if(pattern==PLUNGE) return 315;
    if(pattern == COMBO) return 255;
    if(pattern == FURY) return 420 - 40 * strike;
    return 530;
}

static int flurry_active(void) {
    return move_id == SKILL && skill_id == FLURRY;
}

static int hero_time(void) {
    if(move_id == COUNTER) return 800;
    if(flurry_active()) return 1230;
    if(move_id == SKILL && skill_id == LAST_STAND) return 1090;
    return 850;
}

static int impact_time(int index) {
    if(flurry_active()) return 260 + 310 * index;
    if(move_id == SKILL && skill_id == LAST_STAND) return 525;
    return 310;
}

static void pixel(int x, int y, int ink) {
    if(x < 0 || y < 0 || x >= 128 || y >= 64) return;
    int index = (y << 4) + (x >> 3);
    int bit = 1 << (x & 7);
    if(ink) e0_pixels[index] |= bit;
    else e0_pixels[index] &= (255 ^ bit);
}

static void box(int x, int y, int w, int h, int ink) {
    if(x == 0 && w == 128 && y >= 0 && y+h <= 64) {
        int fill = ink ? 255 : 0;
        for(int k=16*y;k<16*(y+h);k++) e0_pixels[k]=fill;
        return;
    }
    for(int j = 0; j < h; j++) {
        for(int i = 0; i < w; i++) pixel(x + i, y + j, ink);
    }
}

static void line(int x, int y, int u, int v, int ink) {
    int dx = greater(u - x, x - u);
    int dy = -greater(v - y, y - v);
    int sx = (u > x) ? 1 : -1;
    int sy = (v > y) ? 1 : -1;
    int sum = dx + dy;
    for(;;) {
        pixel(x, y, ink);
        if(x == u && y == v) break;
        int twice = 2 * sum;
        if(twice >= dy) { sum += dy; x += sx; }
        if(twice <= dx) { sum += dx; y += sy; }
    }
}

static void sprite(const uint8_t* data, int x, int y, int ink) {
    int width = data[0];
    int height = data[1];
    int stride = (width + 3) >> 2;
    for(int j = 0; j < height; j++) {
        for(int i = 0; i < width; i++) {
            int pair = (data[2 + j * stride + (i >> 2)] >> (2 * (i & 3))) & 3;
            if(pair) pixel(x + i, y + j, pair == 1 ? ink : 1 - ink);
        }
    }
}

// One 5 x 7 glyph per English or Russian character, plus a column of spacing.
static void letter(int x, int y, int code, int ink) {
    if(code < 32 || code > 129) return;
    for(int row = 0; row < 7; row++) {
        int bits = e0_font[(code - 32) * 7 + row];
        for(int i = 0; i < 5; i++) {
            if(bits & (16 >> i)) pixel(x + i, y + row, ink);
        }
    }
}

// Each entry contains an offset to the Russian text, then two glyph strings.
static int phrase(int id) {
    return id + (language == E0_RU ? e0_strings[id] : 1);
}

static int measure(int msg) {
    int length = 0;
    for(int i = phrase(msg); e0_strings[i]; i++) length += 6;
    return length - 1;
}

static void text_at(int x, int y, int msg, int ink) {
    for(int i = phrase(msg); e0_strings[i]; i++) {
        letter(x, y, e0_strings[i], ink);
        x += 6;
    }
}

static void center(int y, int msg, int ink) {
    text_at((129 - measure(msg)) >> 1, y, msg, ink);
}

static void number(int x, int y, int value, int ink) {
    if(value >= 100) {
        letter(x, y, 48 + divide(value, 100), ink);
        x += 6;
    }
    if(value >= 10) {
        letter(x, y, 48 + divide(value, 10) % 10, ink);
        x += 6;
    }
    letter(x, y, 48 + value % 10, ink);
}

// Chapter progress. Bits 0 and 1 belong to the two forest discoveries.
#define TITLE 8
#define INTRO 9
#define MAP 10
#define WOODS 11
#define PLACE 12
#define STORY 13
#define ENDING 14
#define NEW_CONFIRM 15
#define GUIDE 16
#define SAVE_WARN 17
#define HERB 1
#define PASS 2
#define LIGHT 4
#define RUIN 8
#define CAVERN 16
#define VILLAGE 32
#define SHRINE 64
#define GATE 128

static int saved = 0, volume = 0, node, target, flags = 0, forest_x, forest_y;
static int page, timer, return_to, paused_at, setting, loudness;
static int rival, max_health, entry_hp, entry_pots, reward;
static int track, note, clock_ms, pitch_hz, strength;
static int save_return;
#define FIRE 18
#define FISHING 19
int e0_vibration(void) { return pulse_ms>0 && !(options_set&1) && (panel==BATTLE || panel==FISHING); }
#define SHOP 20
#define BAG 21
#define INFO 22
#define BELLS 23
#define MERCHANT 24
#define COAST_VIEW 25
static int inspect_node;
#define CRANK 1
#define ARCHIVE 2
#define BRIDGED 4
#define SUPPER 8
#define EXTRA_BOAT 16
#define BOUGHT 64
#define CHIMES 128
static int coins, fish, weapon, quests, extra, slot_id, message;
static int catch_time, caught, pulses, tune, leaf;

static int word_at(const uint8_t* table, int id) {
    return table[2*id] + 256*table[2*id+1];
}

static int loc(int n) { return word_at(node_names,n); }

static int area_bit(int n) {
    return n==2 ? 1 : (n==9 ? 2 : (n==13 ? 4 : 0));
}

static int foe(int n) {
    if(!(trail & area_bit(n))) {
        if(n==2) return 2;
        if(n==9) return 5;
        if(n==13) return 8;
    }
    if(n == 1) return 1;
    if(n == 7) return 3;
    if(n == 8) return 4;
    if(n == 10) return 6;
    if(n == 17) return 7;
    return 0;
}

static int bit_for(int n) {
    if(n == 1) return LIGHT;
    if(n == 6) return VILLAGE;
    if(n == 7) return RUIN;
    if(n == 8) return CAVERN;
    if(n == 10) return SHRINE;
    if(n == 17) return GATE;
    return 0;
}

static int base_hit(void) { return weapon == 1 ? 32 : (weapon == 2 ? 20 : 24); }
static int counter_hit(void) { return weapon == 1 ? 32 : (weapon == 2 ? 64 : 42); }
static int gear(int i) { return i == 0 ? UI_W0 : (i == 1 ? UI_W1 : UI_W2); }
static int owns(int i) { return i == 0 || (quests & (i == 1 ? BOUGHT : CHIMES)); }

static int pack_save(void) {
    int v = flags | (node << 8) | (hp << 13) | (potions << 20);
    return v | ((1 + v % 241) << 23);
}

static int pack_extra(void) {
    int v = coins | (fish << 7) | (weapon << 11) | (quests << 13);
    return v | ((1 + (v % 971 + saved % 947) % 991) << 21);
}

static void store_progress(void) {
    checkpoint = trail;
    saved = pack_save();
    extra = pack_extra();
}

int e0_saved(void) { return saved; }
int e0_extra(void) { return extra; }
int e0_volume(void) { return volume; }

void e0_load(int value, int items, int sound) {
    volume = sound >= 0 && sound <= 3 ? sound : 2;
    saved = 0;
    extra = 0;
    flags=0;
    node=0;
    quests=0;
    weapon=0;
    coins=0;
    fish=0;
    if(value <= 0 || items <= 0) return;
    flags = value & 255;
    node = (value >> 8) & 31;
    hp = (value >> 13) & 127;
    potions = (value >> 20) & 7;
    coins = items & 127;
    fish = (items >> 7) & 15;
    weapon = (items >> 11) & 3;
    quests = (items >> 13) & 255;
    if(hp > 0 && hp <= 100 && node < 18 && layout_x[node] && potions <= 6 && coins <= 99 &&
       fish < 10 && weapon < 3 && owns(weapon) && pack_save() == value) {
        saved = value;
        if(pack_extra() == items) extra = items;
        else saved = 0;
    }
    if(!saved) {
        flags=0;
        node=0;
        quests=0;
        weapon=0;
        coins=0;
        fish=0;
    }
}

static void go_map(void) {
    panel = MAP;
    target = node;
    timer = 0;
    message = 0;
    store_progress();
}
static void main_menu(void) {
    panel = TITLE;
    menu = saved ? 0 : 1;
    mode = CHOICE;
    reward = 0;
    timer = 0;
}
static void begin_journey(void) {
    trail=0;
    scene_id=0;
    hp = 100;
    potions = 2;
    flags = 0;
    node = 0;
    target = 0;
    coins = 5;
    fish = 0;
    weapon = 0;
    quests = 0;
    panel = INTRO;
    leaf = 0;
    page = 0;
    timer = 0;
    store_progress();
}
static void rest(int camp) {
    flags &= ~(LIGHT | RUIN | CAVERN);
    hp = 100;
    potions = greater(potions,2 + ((flags & SHRINE) ? 1 : 0));
    node = camp;
    reward = UI_RESTED;
    go_map();
}
static void resume_save(void) {
    e0_load(saved,extra,volume);
    trail=checkpoint;
    reward = 0;
    if(flags & GATE) {
        panel = ENDING;
        leaf = 1;
        page = 0;
        timer = 0;
    } else go_map();
}


// First text card of each scene in tools/journal.json.
#define LANDING_SCENE 3
#define LIGHT_SCENE 8
#define WOOD_SCENE 10
#define CAVE_SCENE 11
#define RUIN_SCENE 12
#define SHRINE_SCENE 13
#define TOWN_SCENE 14
#define ARCHIVE_SCENE 17
#define BELLS_SCENE 19
#define PIER_SCENE 20
#define FIRE_SCENE 21
#define GATE_SCENE 22

static int story_id(void) {
    if(panel==INTRO) return page;
    if(panel==ENDING) return page==0 ? GATE_SCENE : GATE_SCENE+page-1;
    return scene_id+page;
}
static void tell(int first,int count,int next) {
    panel=STORY;
    scene_id=first;
    pages=count;
    after_story=next;
    leaf=1;
    page=0;
    timer=0;
}
static int book_pos(void) { return word_at(chapters,2*story_id()+language); }
static void story_step(int key) {
    if(key==E0_BACK) {
        if(panel==ENDING) main_menu();
        else if(panel==STORY && after_story!=MAP) panel=after_story;
        else go_map();
        return;
    }
    if(key==E0_LEFT) {
        if(panel==INTRO && leaf) leaf=0;
        else if(page>0) page--;
        return;
    }
    if(key!=E0_OK && key!=E0_RIGHT) return;
    timer=0;
    if(panel==INTRO) {
        if(!leaf) { leaf=1; return; }
        leaf=0;
        page++;
        if(page==3) tell(LANDING_SCENE,5,MAP);
    } else if(panel==ENDING) {
        page++;
        if(page>4) main_menu();
    } else {
        page++;
        if(page>=pages) {
            if(after_story==MAP) go_map();
            else panel=after_story;
        }
    }
}

static int enemy_name(int n) {
    if(n==2) return UI_MOTH;
    if(n==5) return UI_SCRIBE;
    if(n==8) return UI_BELLER;
    if(n == 1) return UI_SHARD;
    if(n == 3) return UI_HUSK;
    if(n == 4) return UI_CRAWLER;
    if(n == 6) return UI_ELITE;
    return UI_GATE;
}

static int enemy_size(int n) {
    if(n==2) return 125;
    if(n==5) return 160;
    if(n==8) return 205;
    if(n == 1) return 112;
    if(n == 3) return 175;
    if(n == 4) return 145;
    if(n == 6) return 260;
    return 390;
}

static void step_title(int key) {
    int min_row = saved ? 0 : 1;
    int rows = 5 - min_row;
    if(key == E0_UP || key == E0_LEFT) menu = min_row + (menu - min_row + rows - 1) % rows;
    if(key == E0_DOWN || key == E0_RIGHT) menu = min_row + (menu - min_row + 1) % rows;
    if(key == E0_BACK) { return_to = TITLE; panel = CONFIRM_EXIT; }
    if(key != E0_OK) return;
    return_to = TITLE;
    if(menu == 0) resume_save();
    else if(menu == 1) {
        if(saved) panel = NEW_CONFIRM;
        else begin_journey();
    } else if(menu == 2) {
        panel = SETTINGS;
        choice = language;
        draft_options = options_set;
        setting = 0;
        loudness = volume;
    } else if(menu == 3) panel = GUIDE;
    else panel = CONFIRM_EXIT;
}

// Four compass directions per point. Missing paths lead back to the same point.
static int neighbor(int n, int key) {
    if(key < E0_LEFT || key > E0_DOWN) return n;
    return links[4*n+key-1];
}

static int blocked(int n) {
    if(n == 17 && !(quests & BRIDGED)) return 3;
    if((n == 6 && node == 2) || (n == 2 && node == 6)) {
        if(!(flags & PASS)) return 4;
    }
    if(n != 11) return 0;
    if(!(quests & CRANK)) return 1;
    if(!(flags & VILLAGE)) return 2;
    return 0;
}
static void arrive(void) {
    timer = 0;
    page = 0;
    message = 0;
    reward = 0;
    if(blocked(target)) { panel = PLACE; return; }
    if(foe(target)) {
        if(flags & bit_for(target)) {
            node = target;
            go_map();
            reward = UI_CLEARED;
        } else panel = PLACE;
        return;
    }
    node = target;
    if(node == 0 || (node == 11 && (quests & BRIDGED))) panel = FIRE;
    else if(node == 2) {
        forest_x = 1;
        forest_y = 2;
        panel = WOODS;
    } else if(node == 3) {
        panel = FISHING;
        catch_time = 0;
        caught = 0;
        return;
    } else if(node == 4) panel = MERCHANT;
    else if(node == 6 || node == 9) {
        if(target == 6 && (flags & VILLAGE)) {
            go_map();
            return;
        }
        if(node == 6) flags |= VILLAGE;
        else quests |= ARCHIVE;
        tell(node==6 ? TOWN_SCENE : ARCHIVE_SCENE,node==6 ? 3 : 2,MAP);
    } else if(node == 13) {
        panel = BELLS;
        pulses = 0;
        tune = 0;
    } else {
        panel = INFO;

    }
    store_progress();
}
static void notice(int label) {
    timer = 0;
    message = label;
}
static void trade(void) {
    if(slot_id == 0) {
        if(coins < 5) { notice(UI_POOR); return; }
        if(potions >= 6) { notice(UI_LIMIT); return; }
        potions++;
        coins -= 5;
        notice(UI_FOUND);
    } else if(slot_id == 1) {
        if(quests & BOUGHT) { notice(UI_SOLD); return; }
        if(coins < 12) { notice(UI_POOR); return; }
        quests |= BOUGHT;
        coins -= 12;
        notice(UI_BOUGHT);
    } else {
        if(!fish) { notice(UI_NOFISH); return; }
        if(coins > 95) { notice(UI_LIMIT); return; }
        fish--;
        coins += 4;
        notice(UI_GAIN);
    }
    store_progress();
}
static void local_action(void) {
    if(node == 11) {
        quests |= BRIDGED;
        panel = FIRE;
        timer = 0;
        store_progress();
        return;
    }
    if(node == 14 && !(quests & SUPPER)) {
        if(!fish) { notice(UI_NOFISH); return; }
        fish--;
        hp = lesser(100,hp+40);
        quests |= SUPPER;
    } else if(node == 15 && !(quests & EXTRA_BOAT)) {
        if(coins < 6) { notice(UI_POOR); return; }
        coins -= 6;
        quests |= EXTRA_BOAT;
    } else { go_map(); return; }
    message = 0;
    store_progress();
}
static void fishing_step(int key) {
    if(!catch_time && key==E0_UP) { tell(PIER_SCENE,1,FISHING); return; }
    if(key == E0_BACK || key == E0_LEFT) {
        catch_time = 0;
        go_map();
        return;
    }
    if(!catch_time) {
        if(key != E0_OK) return;
        if(fish >= 9) { notice(UI_LIMIT); return; }
        catch_time = 1000+(timer+347*caught+109*fish)%1900;
        timer = 0;
        message = 0;
        caught = (caught+1)%200;
        return;
    }
    if(timer > catch_time+850) {
        catch_time = 0;
        notice(UI_MISS);
        return;
    }
    if(key != E0_OK) return;
    if(timer >= catch_time) {
        fish++;
        notice(UI_CAUGHT);
        store_progress();
    } else notice(UI_MISS);
    catch_time = 0;
}
static void bells_step(int key) {
    if(quests & CHIMES) { if(key == E0_OK) go_map(); return; }
    if(key == E0_OK) { pulses = 0; tune = 0; message = 0; return; }
    if(key != E0_LEFT && key != E0_RIGHT) return;
    if(pulses == 3) { pulses = 0; tune = 0; }
    message = 0;
    tune = 2*tune + (key == E0_RIGHT);
    pulses++;
    timer = 0;
    if(pulses == 3) {
        if(tune == 2) {
            quests |= CHIMES;
            store_progress();
        } else notice(UI_E3);
    }
}
static int present(int id) {
    if(id < 3) return owns(id);
    if(id == 3) return potions > 0;
    if(id == 4) return coins > 0;
    if(id == 5) return fish > 0;
    if(quests & BRIDGED) return 0;
    if(id == 6) return flags & VILLAGE;
    return quests & CRANK;
}
static int bag_size(void) {
    int count = 0;
    for(int id=0;id<8;id++) if(present(id)) count++;
    return count;
}
static int bag_item(int index) {
    for(int id=0;id<8;id++) {
        if(present(id)) {
            if(index == 0) return id;
            index--;
        }
    }
    return 0;
}
static void open_bag(void) {
    slot_id = 0;
    for(int id=0;id<weapon;id++) if(present(id)) slot_id++;
    message = 0;
    panel = BAG;
}
static void bag_key(int key) {
    int count=bag_size();
    message=0;
    if(key==E0_LEFT && slot_id>0) slot_id--;
    if(key==E0_RIGHT && slot_id+1<count) slot_id++;
    if(key==E0_UP && slot_id>=4) slot_id-=4;
    if(key==E0_DOWN && slot_id<4 && count>4) slot_id=lesser(count-1,slot_id+4);
    if(key!=E0_OK) return;
    int id=bag_item(slot_id);
    if(id<3) weapon=id;
    else if(id==3 && potions>0) {
        if(hp==100) { notice(UI_FULL); return; }
        hp=lesser(100,hp+40);
        potions--;
        slot_id=lesser(slot_id,bag_size()-1);
        notice(UI_USED);
    } else return;
    store_progress();
}
static void extras(int key) {
    if(panel==GOAL) { if(key==E0_BACK) panel=PAUSE; else if(key==E0_OK) panel=MAP; return; }
    if(panel==RESTORE) { if(key) main_menu(); return; }
    if(panel==FIRE && key==E0_LEFT) { tell(FIRE_SCENE,1,FIRE); return; }
    if(panel == COAST_VIEW) {
        if(key == E0_BACK || key == E0_OK) panel = PAUSE;
        else if(key) inspect_node = neighbor(inspect_node,key);
        return;
    }
    if(panel == FISHING) { fishing_step(key); return; }
    if(key == E0_BACK) {
        if(panel == BAG) { panel = PAUSE; return; }
        go_map();
        return;
    }
    if(!key) return;
    if(panel == FIRE && key == E0_OK) rest(node);
    else if(panel == INFO && key == E0_OK) local_action();
    else if(panel == MERCHANT && key == E0_OK) { slot_id = 0; panel = SHOP; }
    else if(panel == BELLS) bells_step(key);
    else if(panel == BAG) bag_key(key);
    else if(panel == SHOP) {
        message = 0;
        if(key == E0_UP) slot_id = (slot_id+2)%3;
        if(key == E0_DOWN) slot_id = (slot_id+1)%3;
        if(key == E0_OK) trade();
    }
}

static int at_herb(void) {
    return forest_x >= 2 && forest_x <= 4 && forest_y >= 2 && !(flags & HERB);
}

static int at_wall(void) {
    return forest_x >= 10 && forest_y <= 2;
}

static void step_forest(int key) {
    if(key == E0_BACK) { go_map(); reward = 0; return; }
    if(key == E0_OK) {
        if(at_herb()) {
            if(potions >= 6) { timer=0; reward=UI_LIMIT; return; }
            flags |= HERB;
            potions = lesser(6,potions+1);
            reward = UI_FOUND;
        } else if(at_wall()) {
            if(flags & PASS) { target = 6; arrive(); return; }
            flags |= PASS;
            reward = UI_PASSAGE;
        }
        timer = 0;
        store_progress();
        return;
    }
    int x = forest_x + (key == E0_RIGHT) - (key == E0_LEFT);
    int y = forest_y + (key == E0_DOWN) - (key == E0_UP);
    if(x < 0 || x > 11 || y < 0 || y > 3) return;
    if(y == 0 && x >= 4 && x <= 6) return;
    if(y == 3 && ((x >= 4 && x <= 5) || (x >= 8 && x <= 9) || x >= 11)) return;
    if(x == 11 && y < 2) return;
    forest_x = x;
    forest_y = y;
}


static void bar(int x, int n, int maximum, int reverse) {
    int count = divide(53 * n + maximum - 1, maximum);
    box(x, 9, 55, 3, 1);
    box(x + 1, 10, 53, 1, 0);
    box(x + 1 + (reverse ? 53 - count : 0), 10, count, 1, 1);
    for(int i = 1; i < 5; i++) pixel(x + 11 * i, 9, 0);
}

static void hud(void) {
    sprite(img_heart, 1, 0, 1);
    number(12, 0, hp, 1);
    sprite(img_skull, 97, 0, 1);
    number(enemy_hp >= 100 ? 109 : (enemy_hp >= 10 ? 115 : 121), 0, enemy_hp, 1);
    for(int i = 0; i < 6; i++) {
        int x = 43 + 8 * i;
        for(int j = -3; j <= 3; j++) {
            int d = 3 - greater(j, -j);
            pixel(x - d, 3 + j, 1);
            pixel(x + d, 3 + j, 1);
            if(i < ap) box(x - d, 3 + j, 2 * d + 1, 1, 1);
        }
    }
    bar(0, hp, 100, 0);
    bar(73, enemy_hp, max_health, 1);
    // One or two chevrons mark the phase, independent of the menu.
    int first = phase == 1 ? 63 : 60;
    for(int i = 0; i < phase; i++) {
        int x = first + i * 7;
        line(x - 2, 9, x, 11, 1);
        line(x, 11, x + 2, 9, 1);
    }
}

static void flash(int x, int y, int radius) {
    line(x - radius, y, x + radius, y, 1);
    line(x, y - radius, x, y + radius, 1);
    if(radius >= 3) box(x - 1, y - 1, 3, 3, 1);
}

static void horizon(void) {
    for(int y=0;y<64;y++) {
        for(int x=0;x<16;x++) e0_pixels[16*y+x]=skyline[16*y+x];
    }
    for(int i=0;i<11;i++) {
        int f=(divide(timer,115)+i*11)%24;
        box(21+(i%3)*3,42-f,1,2,0);
        box(99+i%4,44-f,1,2,0);
    }
}
static void valley(void) {
    // Keep the space between the fighters clear during lunges.

    for(int y = -4; y <= 4; y++) {
        for(int x = -4; x <= 4; x++) {
            if(x*x + y*y <= 16 && (x-2)*(x-2) + (y+2)*(y+2) > 14)
                pixel(41 + x, 18 + y, 1);
        }
    }
    flash(10, 18, 1);
    flash(119, 22, 1);
    for(int i = 0; i < 13; i++) {
        int x = (137 + i * 47 - divide(anim, 460)) % 128;
        int y = 14 + (13 * i + divide(anim, 830)) % 16;
        if(x >= 0 && (x < 15 || (x > 45 && x < 52) || x > 122)) pixel(x, y, 1);
    }
    line(0, 40, 4, 36, 1);
    line(4, 36, 9, 42, 1);
    line(43, 46, 49, 41, 1);
    line(49, 41, 53, 44, 1);
    line(53, 44, 60, 38, 1);
    line(60, 38, 65, 43, 1);
    line(65, 43, 68, 38, 1);
    line(68, 38, 71, 41, 1);
    line(123, 38, 127, 34, 1);
    line(58, 41, 57, 43, 1);
    for(int i = 0; i < 21; i++) {
        box((i * 43) % 125, 48 + (i * 17) % 3, 2 + i % 4, 1, 1);
    }
    box(11, 49, 29, 1, 1);
    box(79, 49, 33, 1, 1);
}

static int high_step(void) {
    return pattern==ROOTS || (pattern==CHIMING && strike==2) || (pattern==PLUNGE && strike==2);
}

static int backwards(void) {
    return (pattern==REVERSE && strike==2) || (pattern==CHIMING && strike==2);
}
static int target_time(void) {
    if(pattern==REVERSE && strike==2) return 660;
    if(pattern==PLUNGE && strike==2) return 735;
    if(pattern==CHIMING && strike==3) return 700;
    return 820;
}
static int guard_span(void) {
    return options_set&4 ? 92 : ((options_set&8) ? 48 : 65);
}
static void fighter(int x, int pose, int time) {
    int y = 21;
    int swing = pose == 1;
    int guard = pose == 2;
    int slumped = pose == 3;
    int high = (divide(time, 310) & 1);
    if(slumped) y += 5;
    if(mode==IMPACT && outcome==EVADED && elapsed<310) {
        int lift=divide(elapsed*(310-elapsed),2600);
        y+=high_step() ? -lift : divide(lift,2);
        if(high_step()) line(x+6,47,x+27,47,1);
        else {
            for(int j=0;j<3;j++) box(x+30+j*2,23+j*5,12-divide(elapsed,30),1,1);
        }
    }
    sprite(high ? img_scarf1 : img_scarf0, x + 1, y + 4, 1);
    sprite(img_hero, x, y, 1);
    int ax = x + 32;
    int ay = y + 14;
    int tx = ax + 16;
    int ty = ay - 8;
    if(swing) { tx = ax + 21; ty = ay + 2; }
    if(guard) { tx = ax + 8; ty = ay - 18; }
    if(slumped) { tx = ax + 14; ty = ay + 7; }
    line(ax, ay, tx, ty, 1);
    if(guard) {
        line(ax + 1, ay, tx + 1, ty, 1);
        line(ax + 2, ay, tx + 1, ty + 2, 1);
    } else {
        line(ax, ay + 1, tx, ty + 1, 1);
        line(ax + 1, ay + 2, tx - 4, ty + (swing ? 1 : 3), 1);
        pixel(tx, ty + 1, 0);
    }
    line(ax - 2, ay - 3, ax + 2, ay + 3, 1);
    line(ax - 3, ay + 2, ax, ay, 1);
    if(guard) line(ax - 3, ay - 2, ax + 3, ay, 1);
}

static void windup(int x, int y, int time) {
    // Pivot the near forearm. All six tells are drawn above the timing track.
    int beat = divide(time, 140) % 4;
    int lift = 1;
    if(pattern == QUICK) lift = 5;
    if(pattern == DOUBLE_THRUST) lift = 2 + 3 * (beat & 1);
    if(pattern == COMBO) lift = beat + 1;
    if(pattern == CRUSH) lift = lesser(10, divide(time, 140));
    if(pattern == FURY) lift = 4 + 3 * (beat & 1);
    int hand_x = x + 5;
    int hand_y = y + 23 - lift;
    box(x, y + 19, 10, 12, 0);
    for(int i = -1; i <= 2; i++) line(x + 13, y + 18 + i, hand_x, hand_y + i, 1);
    line(x + 12, y + 18, hand_x + 2, hand_y, 0);
    box(hand_x - 2, hand_y - 1, 4, 4, 1);
    for(int i = 0; i < 3; i++)
        line(hand_x - 1, hand_y + i, hand_x - 5, hand_y - 2 + i * 2, 1);
    if(pattern == NORMAL) {
        flash(hand_x, hand_y - 4, 1 + (beat & 1));
    } else if(pattern == QUICK) {
        for(int i = 0; i < 3; i++) {
            int sx = x + 37 + (i + beat) % 4;
            line(sx, y + 2 + i * 3, sx + 10, y + i * 3, 1);
        }
    } else if(pattern == DOUBLE_THRUST) {
        flash(x + 4, y + 5, 1 + (beat & 1));
        flash(x + 9, y + 3, 2 - (beat & 1));
    } else if(pattern == CRUSH) {
        // A stone gathers above the raised palm before the late blow.
        int r = lesser(4, 1 + divide(time, 450));
        for(int j = -r; j <= r; j++) {
            int width = r - greater(j, -j);
            box(hand_x - width, hand_y - 6 + j, width * 2 + 1, 1, 1);
        }
        pixel(hand_x, hand_y - 6, 0);
    } else if(pattern == COMBO) {
        for(int i = 0; i < 4; i++) {
            int dx = x + 2 + 3*i;
            line(dx, y + 6, dx + 2, y + 2, 1);
            if(i == beat) line(dx + 1, y + 6, dx + 3, y + 2, 1);
        }
    } else {
        for(int i = 0; i < 4; i++) {
            int sx = x + 3 + i * 11;
            int h = 2 + (beat + i) % 4;
            line(sx, y + 6, sx + 2, y + h, 1);
            pixel(sx + 1, y + h - 1, 1);
        }
        box(x + 19, y + 10, 11, 2, 1);
        if(beat & 1) line(x + 15, y + 11, x + 33, y + 11, 0);
    }
}

static void enemy_cut(int x, int y) {
    int end = x - 12;
    int spread = lesser(7, divide(elapsed, 32));
    if(pattern==ROOTS) {
        for(int i=0;i<7;i++) {
            int t=i*8+5;
            int rise=greater(0,18-(i+1)%3*4-divide(elapsed,24));
            line(t,48,t+4,48-rise,1);
            line(t+4,48-rise,t+6,48,1);
        }
        return;
    }
    if(pattern==CHIMING) {
        for(int i=0;i<3;i++) {
            int u=x-i*9-spread;
            int v=high_step()?42:27;
            line(u,v-6,u-4,v,1);
            line(u-4,v,u,v+5,1);
        }
        return;
    }
    if(pattern==REVERSE) {
        for(int i=0;i<7;i++) box(x-26+4*i,16+(i*11+spread)%20,3,10,1);
        return;
    }
    if(pattern==PLUNGE) {
        for(int i=0;i<3;i++) line(x+20,15+3*i,x-21,(strike==1 ? 27 : 42)+2*i,1);
        return;
    }
    if(pattern == QUICK) {
        for(int i = 0; i < 3; i++) box(end - 4 + 2*i, y + 20 + i*3, 20, 1, 1);
    } else if(pattern == CRUSH) {
        for(int i = 0; i < 3; i++) line(x + i, y + 2, end + i, 45, 1);
        line(end - 10, 48, end, 43, 1);
        line(end, 43, end + 10, 48, 1);
        flash(end, 43, 3);
    } else if(pattern == DOUBLE_THRUST) {
        int target = strike == 1 ? 28 : 42;
        line(x + 6, 36, end, target, 1);
        line(x + 6, 38, end, target, 1);
    } else if(pattern == COMBO) {
        int sign = (strike & 1) ? 1 : -1;
        line(x + 7, 33 - sign*10, end, 33 + sign*10, 1);
        line(x + 8, 33 - sign*9, end + 1, 33 + sign*10, 1);
    } else if(pattern == FURY) {
        for(int i = -1; i <= 1; i++) {
            line(x + 4, 35, end - 3, 35 + (5 + spread) * i, 1);
        }
        flash(end, 35, 3);
    } else {
        for(int k = 0; k < 3; k++) line(x + 3, y + 22 + k * 2, end, y + 17 + k * 3, 1);
    }
}

// Bilateral wing tips close as the moth dives.
static void moth(int x,int y,int time,int pose) {
    int t=divide(time,70)%10;
    if(t>5) t=10-t;
    y+=pose==2 ? 6 : 2-divide(t,2);
    for(int d=-1;d<=1;d+=2) {
        for(int i=0;i<17;i++) {
            int u=x+d*(i+2);
            int top=y-divide(i*(14-t*2),17);
            int bot=y+5-divide(i*i,31);
            if(i<11) bot+=7-divide(i,2);
            box(u,top,1,greater(1,bot-top),1);
            if(i%4==1) pixel(u,top+2,0);
        }
        line(x+d*2,y+2,x+d*16,y-6+t,0);
        box(x+d*10-1,y-2,3,3,0);
        pixel(x+d*10,y-1,1);
        line(x+d,y-2,x+d*6,y-9,1);
        line(x+d,y+4,x+d*8,y+13-t,1);
    }
    box(x-2,y-2,5,11,1);
    box(x-1,y,3,1,0);
    pixel(x,y+5,0);
}
static void scribe(int x,int y,int time) {
    int sway=divide(time,160)%4;
    for(int i=0;i<20;i++) {
        int width=4+divide(i,2);
        box(x-width,y+i,2*width,1,1);
        if(i>7) pixel(x+divide(i,3),y+i,0);
    }
    for(int j=-5;j<=5;j++) {
        int h=(j*j+sway*3+9)%11;
        box(x+2*j,y+19,2,h,1);
        pixel(x+2*j,y+19+h+2,1);
    }
    box(x-4,y+2,8,7,0);
    line(x-4,y+7,x,y+11,0);
    line(x,y+11,x+3,y+7,0);
    box(x-3,y+5,6,2,1);
    pixel(x,y+5,0);
    line(x-6,y+11,x-13,y+15,1);
    line(x-12,y+23,x-17+sway,y+1,1);
    for(int i=0;i<7;i++) line(x-17+sway,y+i,x-14+sway,y+i-3,1);
    for(int i=0;i<4;i++) box(x+10+2*i,y+(i+sway)%6,2,3,1);
}
static void bell_guard(int x,int y,int time,int pose) {
    int swing=divide(time,95)%8;
    if(swing>4) swing=8-swing;
    int u=x+swing-2;
    line(x-13,y+28,x-10,y+6,1);
    line(x+13,y+28,x+10,y+6,1);
    for(int i=0;i<3;i++) line(x-16,y+5+i,x+16,y+5+i,1);
    box(x-2,y+1,5,6,1);
    for(int i=0;i<15;i++) {
        int w=4+divide(i*i,24);
        box(u-w,y+8+i,2*w+1,1,1);
        pixel(u-w+2,y+8+i,0);
    }
    box(u-12,y+22,25,2,1);
    box(u-5,y+13,11,3,0);
    box(u-1,y+13,3,3,1);
    box(u-8,y+20,17,1,0);
    box(u-2+swing-2,y+24,5,pose==2 ? 5 : 3,1);
    for(int d=-1;d<=1;d+=2) {
        line(x+d*16,y+5,x+d*11,y,1);
        box(x+d*14-2,y+27,6,3,1);
        box(x+d*15-2,y+10+swing,5,7,1);
    }
}
static void guardian(int x, int pose, int time) {
    int y = 13 + (divide(time, 420) & 1);
    if(pose == 1) y = 13;
    if(pose == 2) y = 15;
    if(rival==2) moth(x+21,y+15,time,pose);
    else if(rival==5) scribe(x+22,y+4,time);
    else if(rival==8) bell_guard(x+21,y+2,time,pose);
    else if(rival == 1) sprite(img_shard,x+4,y+3,1);
    else if(rival == 3) sprite(img_husk,x+1,y+3,1);
    else if(rival == 4) sprite(img_crawler,x+1,y+7,1);
    else if(rival == 6) {
        sprite(img_shard,x+4,y+3,1);
        for(int i = 0; i < 3; i++) flash(x+5+i*16,y+5+(i&1),2);
        for(int i = 0; i < 7; i++) {
            line(x+15+i,y+14,x+2+i,y+28,1);
            line(x+26+i,y+14,x+39+i,y+28,1);
        }
        line(x+20,y+13,x+6,y+26,0);
        line(x+28,y+13,x+42,y+26,0);
        line(x+9,y+8,x+4,y+11,1);
        line(x+35,y+7,x+44,y+10,1);
    } else sprite(img_boss, x, y, 1);
    if(phase == 2) {
        line(x + 20, y + 10, x + 28, y + 10, 1);
        pixel(x + 23, y + 9, 1);
        flash(x + 24, y + 21, 3);
    }
    if(pose == 1 && rival != 7) flash(x+6,y+11,1+(divide(time,170)&1));
    if(pose == 1 && rival == 7) windup(x, y, elapsed + (mode == CHARGE ? WARNING_MS : 0));
    if(pose==1 && pattern==ROOTS) {
        for(int i=0;i<7;i++) line(7+i*8,46,11+i*8,46-(i+divide(time,90))%5,1);
    }
    if(pose==1 && pattern==REVERSE) {
        for(int i=0;i<5;i++) box(x-5-i*3,14+(divide(time,22)+i*13)%26,2,4,1);
    }
    if(pose == 2) enemy_cut(x, y);
}

static void scene(void) {
    int hx = 3;
    int gx = 74;
    int hpose = 0;
    int gpose = 0;
    valley();
    if(mode == ATTACK && move_id != POTION) {
        int rush = impact_time(0) - 25;
        int retreat = hero_time() - 60 - elapsed;
        int progress = lesser(divide(elapsed * 37, rush), divide(retreat * 37, 270));
        hx += greater(0, lesser(37, progress));
        int n = flurry_active() ? lesser(2, divide(elapsed + 170, 310)) : 0;
        int relative = elapsed - impact_time(n);
        if(relative >= -85 && relative < 135) hpose = 1;
        if(relative >= 0 && relative < 130) gx += 2;
        if(flurry_active() && relative < -85) hx -= 3;
        if(move_id == SKILL && skill_id == LAST_STAND && elapsed < 330) {
            hpose = 2;
            flash(hx + 40, 17, 1 + divide(elapsed, 90));
        }
    }
    if(mode == WARNING || mode == CHARGE) {
        gpose = 1;
        if(mode == WARNING) {
            if(pattern == QUICK) gx += lesser(3, divide(elapsed, 400));
            if(pattern == FURY) gx += divide(elapsed, 90) % 3;
        } else {
            int travel = greater(0, elapsed - delay_ms);
            int depth = pattern == QUICK ? 12 : 8;
            gx -= divide(depth * greater(0, travel * 100 - 57 * duration), 43 * duration);
        }
    }
    int end = lesser(475, rest_ms());
    if(mode == IMPACT && elapsed < end) {
        int depth = pattern == QUICK ? 30 : (pattern == FURY ? 22 + strike : 25);
        gx -= divide(depth * lesser(end, 2 * (end - elapsed)), end);
        gpose = 2;
        if(outcome == PARRIED) hpose = 2;
        else hx -= outcome == EVADED ? 11 : 4;
    }
    guardian(gx, gpose, anim);
    fighter(hx, hpose, anim);
    if(mode == ATTACK) {
        int hit = flurry_active() ? lesser(2, divide(elapsed + 100, 310)) : 0;
        int after = elapsed - impact_time(hit);
        if(after >= -50 && after < (flurry_active() ? 175 : 300)) {
            if(move_id == POTION) {
                for(int i = 0; i < 3; i++) flash(10 + 16 * i, 39 - divide(elapsed - 240, 22) - (i % 2)*4, 2);
            } else {
                int left = hit == 1 ? 43 : 20;
                int right = 63 - left;
                int start = 80 + 4 * hit;
                line(start, left, start + 23, right, 0);
                line(start + 1, left, start + 24, right, 0);
                line(start - 1, left, start + 22, right, 1);
                if(move_id != HIT && !flurry_active()) line(80, 42, 103, 20, 0);
                if(move_id == SKILL && skill_id == LAST_STAND) {
                    box(74, 30, 47, 3, 0);
                    line(70, 31, 123, 31, 1);
                    line(95, 14, 95, 48, 0);
                    flash(95, 31, 6);
                }
                flash(start, 30, 3);
            }
        }
    }
    if(mode == IMPACT && elapsed < 350 && outcome == PARRIED) {
        flash(44, 31, 4);
        line(39, 26, 42, 29, 1);
        line(46, 33, 50, 37, 1);
    }
    if(mode==IMPACT && elapsed<260) {
        int dist=divide(elapsed,20);
        if(outcome==PARRIED) {
            for(int i=-1;i<=1;i+=2) {
                for(int j=-1;j<=1;j+=2) {
                    line(44+i*dist,31+j*dist,44+i*(dist+4),31+j*(dist+3),1);
                    pixel(44+i*(dist+5),31+j*divide(dist,2),1);
                }
            }
        }
        if(outcome==MISSED && elapsed<140) {
            for(int i=0;i<4;i++) line(4+i*6,39-dist,9+i*6,33-dist,0);
        }
    }
    hud();
}

static void tab(int x, int width, int index, const uint8_t* icon, int name) {
    int focus = selected == index;
    if(focus) box(x, 52, width, 12, 1);
    if(index != POTION) sprite(icon, x + 1, 54, 1 - focus);
    text_at(x + (index == POTION ? (language ? 5 : 2) : 11), 55, name, 1 - focus);
}

static void command_menu(void) {
    box(0, 51, 128, 1, 1);
    tab(0, 47, HIT, img_blade, UI_ATTACK);
    tab(47, 42, SKILL, img_burst, UI_SKILL);
    tab(89, 39, POTION, img_bottle, UI_HEAL);
    int x = selected == HIT ? 23 : (selected == SKILL ? 68 : 108);
    int y = 46 + (divide(anim,320) & 1);
    box(x-3,45,7,6,0);
    box(x-2,y,5,1,1);
    box(x-1,y+1,3,1,1);
    pixel(x,y+2,1);
}

static void banner(int label) {
    box(0, 52, 128, 12, 1);
    center(55, label, 0);
}

static void announce(int description, int rhythm) {
    box(0, 39, 128, 25, 0);
    box(0, 39, 128, 12, 1);
    center(42, description, 0);
    center(53, rhythm, 1);
    int half = divide(64 * (WARNING_MS - elapsed), WARNING_MS);
    box(64 - half, 62, 2 * half, 2, 1);
}

static void warning_screen(void) {
    // Telegraphed rhythm, never the number of strikes.
    if(pattern==ROOTS) announce(UI_ROOT,UI_ROOT2);
    if(pattern==REVERSE) announce(UI_INK,UI_INK2);
    if(pattern==CHIMING) announce(UI_TOLL,UI_TOLL2);
    if(pattern==PLUNGE) announce(UI_DIVE,UI_DIVE2);
    if(pattern == NORMAL) announce(UI_NORMAL, UI_NORMAL_HINT);
    if(pattern == QUICK) announce(UI_QUICK, UI_QUICK_HINT);
    if(pattern == DOUBLE_THRUST) announce(UI_THRUST, UI_THRUST_HINT);
    if(pattern == CRUSH) announce(UI_CRUSH, UI_CRUSH_HINT);
    if(pattern == COMBO) announce(UI_COMBO, UI_COMBO_HINT);
    if(pattern == FURY) announce(UI_FURY, UI_FURY_HINT);
}

static void meter(int y, int fraction) {
    box(3,y,122,9,1);
    box(4,y+1,120,7,0);
    int center_at=panel==BATTLE ? target_time() : 820;
    int reverse=panel==BATTLE && backwards();
    for(int i=0;i<120;i++) {
        int delta=divide(1000*i+59,119)-center_at;
        if(delta<0) delta=-delta;
        if(delta<=180) {
            for(int j=0;j<7;j++) {
                if(delta<=guard_span() || (i+j)%2==0) pixel(4+(reverse ? 119-i : i),y+1+j,1);
            }
        }
    }
    int x=4+divide(119*fraction+500,1000);
    if(reverse) x=127-x;
    box(x-4,y-1,9,11,0);
    box(x-2,y-2,5,13,1);
    for(int j=0;j<4;j++) box(x-5+j,y-5+j,11-2*j,1,1);
}

static void charge_screen(void) {
    box(0,47,128,17,0);
    meter(53, divide(greater(0, elapsed - delay_ms) * 1000, duration));
    int sign=high_step() ? -1 : 1;
    box(57,36,14,12,0);
    box(58,37,12,10,1);
    box(63,38,2,8,0);
    for(int i=0;i<4;i++) box(63-i,42+sign*(3-i),2+2*i,1,0);
}


static void heading(int label) {
    box(0, 0, 128, 11, 1);
    center(2, label, 0);
}

static void skill_row(int y, int id, int name) {
    int ink = skill_id != id;
    if(!ink) box(0, y - 2, 128, 12, 1);
    text_at(2, y, name, ink);
    number(102, y, skill_cost(id), ink);
    text_at(114, y, UI_AP, ink);
}

static void skill_menu(void) {
    box(0, 0, 128, 11, 1);
    text_at(3, 2, UI_SKILLS, 0);
    number(91, 2, ap, 0);
    text_at(97, 2, UI_AP_CAP, 0);
    skill_row(15, CLEAVE, UI_CLEAVE);
    skill_row(28, FLURRY, UI_FLURRY);
    skill_row(41, LAST_STAND, UI_STAND);
    box(0, 51, 128, 1, 1);
    if(skill_error > 0) {
        banner(UI_LOW_AP);
    } else if(skill_id == CLEAVE) {
        center(55, UI_CLEAVE_DESC, 1);
    } else if(skill_id == FLURRY) {
        center(55, UI_FLURRY_DESC, 1);
    } else if(hp < 30) {
        center(55, UI_BONUS, 1);
    } else {
        center(55, UI_STAND_DESC, 1);
    }
}

static void help_actions(void) {
    heading(UI_HELP);
    center(13, UI_MOVE, 1);
    center(23, UI_HIT_DESC, 1);
    center(33, UI_PRICE, 1);
    text_at(8, 43, UI_POTION_DESC, 1);
    number(110, 43, potions, 1);
    banner(UI_NEXT);
}

static void help_defense(void) {
    heading(UI_DEFENSE);
    text_at(2,12,UI_PARRY,1);
    text_at(2,21,UI_DODGE,1);
    text_at(2,30,UI_JUMP,1);
    box(109,12,10,6,1);
    for(int x=100;x<=124;x++) {
        for(int y=21;y<=26;y++) if((x>=109 && x<119) || (x+y)%2==0) pixel(x,y,1);
    }
    line(113,30,110,33,1);
    line(113,30,116,33,1);
    box(113,30,1,7,1);
    center(44,UI_COUNTER_DESC,1);
    banner(UI_COUNTER2LINE);
}

static void menu_item(int y, int id, int name) {
    int focused = (panel == SETTINGS ? choice : menu) == id;
    if(focused) {
        box(7, y - 1, 114, 9, 1);
        letter(10, y, 62, 0);
        letter(113, y, 60, 0);
    }
    center(y, name, !focused);
}

static void pause_screen(void) {
    if(paused_at == MAP) {
        menu_item(3, 0, UI_OBJ);
        menu_item(13, 1, UI_BAG);
        menu_item(23, 2, UI_ROAM);
        menu_item(33, 3, UI_SETTINGS);
        menu_item(43, 4, UI_MAIN);
        menu_item(53, 5, UI_QUIT);
        return;
    }
    heading(UI_TITLE);
    menu_item(13, 0, UI_RESUME);
    menu_item(23, 1, UI_HELP);
    menu_item(33, 2, UI_SETTINGS);
    menu_item(43, 3, UI_RETREAT);
    menu_item(53, 4, UI_QUIT);
}

static void landscape(const uint8_t* src) {
    for(int i = 0; i < 848; i++) e0_pixels[i] = src[i];
}

static void shot(int id) {
    for(int i = 0; i < 704; i++) e0_pixels[i] = shots[(id-14)*704+i];
}
static void captions(int a, int b) {
    box(0,44,128,20,1);
    center(46,a,0);
    center(55,b,0);
}
static void panorama(int id) {
    for(int i=0;i<1024;i++) e0_pixels[i]=views[id*1024+i];
}
static void chapter_frame(void) {
    if(panel==ENDING && (page==1 || page==4)) {
        horizon();
        if(page==4) captions(UI_CHAPTER,UI_END);
        else { box(98,53,30,11,1); text_at(101,55,UI_NEXT9,0); }
        return;
    }
    if(panel == INTRO && (!leaf || page < 2)) {
        panorama(page);
        if(!leaf) {
            box(117,54,10,9,1);
            for(int j=0;j<4;j++) box(120+j,55+j,1,7-2*j,0);
        } else {
            int pos = book_pos();
            int y = page == 0 ? 53 : 44;
            box(0,y-3,128,67-y,1);
            for(int j=0;j<2 && journal[pos]!=255;j++) {
                int len=0;
                while(journal[pos+len]) len++;
                for(int i=0;i<len;i++) letter(64-3*len+6*i,y+9*j,journal[pos+i],0);
                pos+=len+1;
            }
        }
        return;
    }
    for(int k=0;k<1024;k++) e0_pixels[k]=255;
    int pos = book_pos();
    for(int j=0;j<6 && journal[pos]!=255;j++) {
        int x=1;
        while(journal[pos]) {
            letter(x,1+9*j,journal[pos],0);
            x+=6;
            pos++;
        }
        pos++;
    }
    int total=panel==INTRO ? 3 : (panel==ENDING ? 5 : pages);
    if(total>1) {
        number(2,56,page+1,0);
        letter(9,56,47,0);
        number(16,56,total,0);
        box(26,59,67,1,0);
        box(26,58,divide(67*(page+1),total),3,0);
    }
    text_at(99,55,UI_NEXT9,0);
}

static int visited(int i) {
    if(i == 2) return flags & PASS;
    if(i == 9) return quests & ARCHIVE;
    if(i == 11) return quests & BRIDGED;
    if(i == 13) return quests & CHIMES;
    if(i == 14) return quests & SUPPER;
    if(i == 15) return quests & EXTRA_BOAT;
    return flags & bit_for(i);
}

static int objective(void) {
    if(!(quests&CRANK)) return 1;
    if(!(flags&VILLAGE)) return 6;
    if(!(quests&BRIDGED)) return 11;
    return 17;
}

static void mark_goal(int x,int y,int ink) {
    box(x-2,y-4,5,9,!ink);
    box(x-1,y-3,3,4,ink);
    box(x-1,y+2,3,2,ink);
}

static void coast_screen(void) {
    int ox = lesser(128,greater(0,layout_x[inspect_node]-64)) & 248;
    int oy = lesser(92,greater(0,layout_y[inspect_node]-26));
    for(int row=0;row<52;row++) {
        int start = 32*(row+oy)+(ox>>3);
        for(int i=0;i<16;i++) e0_pixels[16*row+i]=coast[start+i];
    }
    for(int i=0;i<18;i++) {
        int u = layout_x[i]-ox;
        int v = layout_y[i]-oy;
        if(layout_x[i] && u >= 0 && u <= 127 && v >= 0 && v <= 51) {
            int marked = visited(i);
            if(marked) {
                box(u+3,v-8,6,5,0);
                line(u+3,v-6,u+5,v-4,1);
                line(u+5,v-4,u+8,v-7,1);
            }
        }
    }
    if(!(flags & PASS)) {
        int a = 100-ox;
        int b = 67-oy;
        box(a-3,b-3,7,7,0);
        line(a-2,b-2,a+2,b+2,1);
        line(a-2,b+2,a+2,b-2,1);
    }
    int x=layout_x[inspect_node]-ox;
    int y=layout_y[inspect_node]-oy;
    for(int i=-1;i<=1;i+=2) {
        for(int j=-1;j<=1;j+=2) {
            box(x+9*i-(i>0?5:0),y+9*j-(j>0?1:0),6,2,1);
            box(x+9*i-(i>0?1:0),y+9*j-(j>0?5:0),2,6,1);
        }
    }
    if(inspect_node == objective()) mark_goal(x,y-6,1);
    if(inspect_node != node) {
        int u=layout_x[node]-ox;
        int v=layout_y[node]-oy-12;
        box(u-3,v-1,7,5,0);
        box(u-2,v,5,1,1);
        box(u-1,v+1,3,1,1);
        pixel(u,v+2,1);
    }
    banner(loc(inspect_node));
}

static void map_pin(int x, int y) {
    box(x-1,y-6,7,5,0);
    box(x,y-6,1,7,1);
    box(x+1,y-6,4,3,1);
    box(x-2,y,5,1,1);
}

static void goal_screen(void) {
    int id=objective();
    heading(UI_OBJ);
    center(13,id==1 ? UI_FIND1 : (id==6 ? UI_FIND2 : (id==11 ? UI_FIND3 : UI_FIND4)),1);
    center(23,loc(id),1);
    box(16,32,96,1,1);
    if(flags&VILLAGE) {
        center(35,UI_CLUE2,1);
        center(44,UI_CLUE3,1);
    } else center(38,UI_CLUE1,1);
    banner(UI_ROUTE);
}
static void overview(void) {
    for(int i=0;i<18;i++) {
        for(int k=0;k<4;k++) {
            int dst=links[4*i+k];
            if(dst>i) line(mini_x[i],mini_y[i],mini_x[dst],mini_y[dst],1);
        }
    }
    if(target!=node) {
        int x=mini_x[node];
        int y=mini_y[node];
        int u=mini_x[target];
        int v=mini_y[target];
        int dx=greater(x-u,u-x);
        int dy=greater(y-v,v-y);
        int a=dy>dx ? 1 : 0;
        int b=1-a;
        line(x+a,y+b,u+a,v+b,1);
        line(x-a,y-b,u-a,v-b,1);
    }
    for(int i=0;i<18;i++) {
        int x=mini_x[i];
        int y=mini_y[i];
        if(x) {
            box(x-2,y-2,5,5,0);
            box(x-1,y-1,3,3,1);
            if(!visited(i)) pixel(x,y,0);
        }
    }
    if(target!=node) {
        int x=mini_x[target];
        int y=mini_y[target];
        box(x-2,y-3,5,7,1);
        box(x-3,y-2,7,5,1);
        box(x-1,y-1,3,3,0);
    }
    map_pin(mini_x[node],mini_y[node]);
    int id=objective();
    mark_goal(mini_x[id],mini_y[id]-6,1);
}

static void direction_icon(int k,int y,int ink) {
    int dx=k==E0_LEFT ? -1 : (k==E0_RIGHT ? 1 : 0);
    int dy=k==E0_UP ? -1 : (k==E0_DOWN ? 1 : 0);
    int x=59;
    line(x-3*dx,y-3*dy,x+3*dx,y+3*dy,ink);
    for(int i=0;i<4;i++) {
        int a=x+(3-i)*dx;
        int b=y+(3-i)*dy;
        line(a-i*dy,b-i*dx,a+i*dy,b+i*dx,ink);
    }
}

static int map_action(void) {
    if(target != node) return blocked(target) ? UI_WHY : UI_TRIP;
    if(node == 0 || node == 11) return UI_CAMP_BTN;
    if(node == 3) return UI_FISH_BTN;
    if(foe(node) || node == 6) return UI_ROADS_BTN;
    return UI_VISIT_BTN;
}

static void world_screen(void) {
    box(0,0,128,11,1);
    box(6,2,1,7,0);
    box(7,2,5,3,0);
    box(4,8,5,1,0);
    center(2,loc(node),0);
    overview();
    box(53,11,1,41,1);
    int count=0;
    for(int k=1;k<=4;k++) if(neighbor(node,k)!=node) count++;
    int top=13;
    if(count < 4) {
        text_at(59,13,UI_WHERE,1);
        top=23+(3-count)*4;
    }
    for(int i=0;i<4;i++) {
        int k=i==0 ? E0_UP : (i==1 ? E0_RIGHT : (i==2 ? E0_DOWN : E0_LEFT));
        int dst=neighbor(node,k);
        if(dst!=node) {
            int ink=dst!=target;
            if(!ink) box(54,top-1,74,10,1);
            direction_icon(k,top+3,ink);
            text_at(65,top,word_at(route_names,dst),ink);
            if(dst==objective() && !blocked(dst)) mark_goal(124,top+3,ink);
            else if(blocked(dst)) {
                box(121,top+3,5,4,ink);
                box(122,top,3,3,ink);
                pixel(123,top+1,!ink);
                pixel(123,top+2,!ink);
            }
            top+=10;
        }
    }
    if(reward && timer < 1450) banner(reward);
    else banner(map_action());
}

static void notice_bar(int fallback) {
    banner(message && timer < 1500 ? message : fallback);
}
static void item_row(int y, int row, int label, int price) {
    int ink = slot_id != row;
    if(!ink) box(0,y-1,128,10,1);
    text_at(10,y,label,ink);
    letter(106,y,row == 2 ? 43 : 45,ink);
    number(112,y,price,ink);
}
static void draw_item(int item, int index) {
    int x=5+30*(index%4);
    int y=11+15*divide(index,4);
    int ink=index!=slot_id;
    if(!ink) box(x,y,28,14,1);
    for(int j=0;j<10;j++) {
        int bits=word_at(item_icons,10*item+j);
        for(int i=0;i<10;i++) if(bits&(512>>i)) pixel(x+2+i,y+2+j,ink);
    }
    if(item==weapon) {
        line(x+16,y+7,x+19,y+10,ink);
        line(x+19,y+10,x+25,y+4,ink);
    }
    if(item>=3 && item<=5) number(x+15,y+4,item==3 ? potions : (item==4 ? coins : fish),ink);
}
static void inventory(void) {
    box(0,0,128,10,1);
    text_at(3,1,UI_BAG,0);
    number(89,1,hp,0);
    text_at(113,1,UI_HP,0);
    int index=0;
    for(int i=0;i<8;i++) {
        if(present(i)) {
            draw_item(i,index);
            index++;
        }
    }
    box(0,41,128,1,1);
    int id=bag_item(slot_id);
    int detail=UI_BRIDGE_HINT;
    if(id<3) {
        text_at(7,44,gear(id),1);
        text_at(62,44,id==weapon ? UI_WORN : UI_WEAR,1);
        detail=id==0 ? UI_STATS0 : (id==1 ? UI_STATS1 : UI_STATS2);
    } else {
        if(id==3) { center(44,UI_POTION,1); detail=hp==100 ? UI_FULL : UI_USE_POT; }
        if(id==4) { center(44,UI_CASH,1); detail=UI_COIN_HINT; }
        if(id==5) { center(44,UI_FISH,1); detail=UI_FISH_HINT; }
        if(id==6) center(44,UI_KEY,1);
        if(id==7) center(44,UI_LENS,1);
    }
    notice_bar(detail);
}
static void shop_screen(void) {
    heading(UI_PORT);
    text_at(4,13,UI_CASH,1); number(46,13,coins,1);
    text_at(72,13,UI_FISH,1); number(112,13,fish,1);
    item_row(23,0,UI_POTION,5);
    item_row(33,1,UI_W1,12);
    item_row(43,2,UI_SELL,4);
    notice_bar(UI_BUY);
}
static void fire_screen(void) {
    shot(14);
    int f = divide(timer,140);
    for(int i=0;i<11;i++) {
        int h = 4+(f*3+i*7)%7+lesser(i,10-i);
        box(61+i,35-h,1,h,1);
        if(i>2 && i<8) box(61+i,30+i%3,1,4,0);
    }
    for(int i=0;i<4;i++) pixel(60+(f+i*7)%15,20-(f+4*i)%14,0);
    box(0,44,128,20,1);
    sprite(img_heart,18,45,0);number(32,46,hp,0);
    sprite(img_bottle,78,45,0);number(93,46,potions,0);
    int info = divide(timer,2100)%3;
    center(55,info == 0 ? UI_CAMP_OK : (info==1 ? UI_CAMP_MEM : UI_RETURN9),0);
}
static void fishing_screen(void) {
    shot(15);
    int bite = catch_time && timer >= catch_time;
    int y = bite ? 29 : 23;
    box(66,22,9,10,0);
    box(68,y,5,4,1);
    if(bite) {
        box(66,9,9,12,0);
        box(69,10,3,7,1);
        box(69,18,3,2,1);
    }
    int label = UI_CAST;
    if(catch_time) label = bite ? UI_REEL : UI_WAIT;
    else if(fish >= 9) label = UI_LIMIT;
    box(0,42,128,10,0);
    if(message && timer < 1450) center(44,message,1);
    else if(!catch_time && timer>=3100 && timer<5300) center(44,UI_THOUGHT,1);
    else {
        text_at(1,44,UI_FISH,1);
        number(34,44,fish,1);
        text_at(51,44,UI_LEAVEPIER,1);
    }
    banner(label);
}
static void local_screen(void) {
    heading(loc(node));
    int a = UI_B1;
    int b = UI_B2;
    int c = UI_B3;
    if(node == 14) {
        if(quests & SUPPER) { a=UI_H4; b=UI_H5; c=UI_OK_MAP; }
        else { a=UI_H1; b=UI_H2; c=UI_H3; }
    }
    if(node == 15) {
        if(quests & EXTRA_BOAT) { a=UI_J4; b=UI_J5; c=UI_OK_MAP; }
        else { a=UI_J1; b=UI_J2; c=UI_J3; }
    }
    center(18,a,1);
    center(33,b,1);
    notice_bar(c);
}
static void bells_screen(void) {
    heading(UI_BELLS);
    if(quests & CHIMES) {
        sprite(img_blade,60,17,1);
        center(34,UI_E4,1);
        banner(UI_OK_MAP);
        return;
    }
    center(14,UI_E1,1);
    center(24,UI_E2,1);
    for(int i=0;i<3;i++) {
        int x=38+26*i;
        box(x-8,46,16,1,1);
        if(i<pulses) {
            int wide = (tune>>(pulses-1-i))&1;
            box(x-(wide?6:2),37,wide?12:4,4,1);
        }
    }
    notice_bar(UI_REPEAT9);
}
static void extra_screen(void) {
    if(panel == COAST_VIEW) coast_screen();
    if(panel == INFO) local_screen();
    if(panel == BELLS) bells_screen();
    if(panel == FIRE) fire_screen();
    if(panel == FISHING) fishing_screen();
    if(panel == BAG) inventory();
    if(panel == SHOP) shop_screen();
    if(panel == MERCHANT) { shot(16); captions(UI_PORT,UI_PORT2); }
}

static void forest_screen(void) {
    landscape(bg_forest);
    if(!(flags & HERB)) {
        line(34,33,37,37,1);
        line(40,33,37,37,1);
        line(37,32,37,38,1);
        box(34,34,2,2,1);
        box(39,34,2,2,1);
    }
    if(flags & PASS) box(108,13,5,15,0);
    int x = 15 + forest_x * 8;
    int y = 17 + forest_y * 6;
    box(x-4,y-5,9,11,0);
    sprite(img_walker,x-4,y-5,1);
    if(reward && timer < 1200) banner(reward);
    else if(at_wall()) banner((flags & PASS) ? UI_GO_ALTAR : UI_STONE);
    else if(at_herb()) banner(UI_PICK);
    else banner(UI_WOOD);
}

static void place_screen(void) {
    heading(loc(target));
    if(blocked(target)) {
        int reason = blocked(target);
        int a = UI_GET_LENS;
        int b = UI_GET_LENS2;
        if(reason == 2) { a = UI_B4; b = UI_B5; }
        if(reason == 3) { a = UI_B6; b = UI_B7; }
        if(reason == 4) { a = UI_PASS1; b = UI_PASS2; }
        center(20,a,1);
        center(33,b,1);
        banner(UI_OK_MAP);
    } else {
        center(15,enemy_name(foe(target)),1);
        sprite(img_heart,15,28,1);
        number(27,28,hp,1);
        sprite(img_bottle,50,27,1);
        number(61,28,potions,1);
        sprite(img_skull,80,28,1);
        number(93,28,enemy_size(foe(target)),1);
        if(target == 10 && potions < 6) center(41,UI_ELITE_BONUS,1);
        else center(41,UI_GO_BACK,1);
        banner(UI_BATTLE_START);
    }
}

static void title_screen(void) {
    heading(UI_TITLE);
    if(saved) menu_item(13,0,UI_CONTINUE);
    else center(13,UI_CHAPTER,1);
    menu_item(23,1,UI_NEW);
    menu_item(33,2,UI_SETTINGS);
    menu_item(43,3,UI_HELP);
    menu_item(53,4,UI_QUIT);
}

static void guide_screen(void) {
    heading(UI_WORLD);
    center(13,UI_MAP1,1);
    center(23,UI_MAP2,1);
    center(33,UI_MAP3,1);
    center(43,UI_GOALMARK,1);
    banner(UI_MAP5);
}

static void settings_screen(void) {
    for(int i=0;i<5;i++) {
        int y=2+10*i;
        int ink=i!=setting;
        if(!ink) box(0,y-1,128,10,1);
        int name=UI_LANGUAGE;
        int value=choice ? UI_RU : UI_EN;
        if(i==1) {
            name=UI_MUSIC;
            value=loudness==0 ? UI_OFF : (loudness==1 ? UI_LOW : (loudness==2 ? UI_MID : UI_HIGH));
        }
        if(i==2) { name=UI_SOUNDS; value=(draft_options&2) ? UI_OFF : UI_ON; }
        if(i==3) { name=UI_VIBRO; value=(draft_options&1) ? UI_OFF : UI_ON; }
        if(i==4) { name=UI_PACE; value=(draft_options&8) ? UI_HARD : ((draft_options&4) ? UI_EASY : UI_STD); }
        text_at(3,y,name,ink);
        text_at(69,y,value,ink);
        if(!ink) { letter(61,y,60,0); letter(121,y,62,0); }
    }
    banner(UI_APPLY);
}

static void results(void) {
    heading(mode == VICTORY ? UI_VICTORY : UI_DEFEAT);
    text_at(9, 14, UI_TURNS, 1);
    number(101, 14, turn, 1);
    text_at(9, 24, UI_PARRIES, 1);
    number(101, 24, parries, 1);
    text_at(9, 34, UI_DODGES, 1);
    number(101, 34, dodges, 1);
    text_at(9, 44, UI_COUNTERS, 1);
    number(101, 44, counters, 1);
    banner(mode == VICTORY ? UI_TRAVEL : UI_OK_RETURN);
}

static void render(void) {
    for(int i = 0; i < E0_SIZE; i++) e0_pixels[i] = 0;
    if(panel==GOAL) { goal_screen(); return; }
    if(panel==RESTORE) { heading(UI_TITLE); center(26,restore_status==1 ? UI_RECOVER : UI_CORRUPT,1); banner(UI_TRAVEL); return; }
    if(panel >= FIRE) { extra_screen(); return; }
    if(panel == TITLE) { title_screen(); return; }
    if(panel == GUIDE) { guide_screen(); return; }
    if(panel == MAP) { world_screen(); return; }
    if(panel == WOODS) { forest_screen(); return; }
    if(panel == PLACE) { place_screen(); return; }
    if(panel == INTRO || panel == STORY || panel == ENDING) { chapter_frame(); return; }
    if(panel == SAVE_WARN) { heading(UI_TITLE); center(26,UI_SAVE_WARN,1); banner(UI_TRAVEL); return; }
    if(panel == SKILLS) { skill_menu(); return; }
    if(panel == PAUSE) { pause_screen(); return; }
    if(panel == SETTINGS) { settings_screen(); return; }
    if(panel == ACTION_HELP) { help_actions(); return; }
    if(panel == DEFENSE_HELP) { help_defense(); return; }
    if(panel == CONFIRM_RESET || panel == CONFIRM_EXIT || panel == NEW_CONFIRM) {
        heading(return_to == TITLE ? UI_TITLE : UI_PAUSED);
        if(panel == NEW_CONFIRM) center(22,UI_REPLACE,1);
        else if(panel == CONFIRM_RESET) center(22, paused_at == MAP ? UI_LEAVE : UI_RETREAT_Q, 1);
        else center(22, UI_EXIT_Q, 1);
        center(35, UI_CANCEL, 1);
        banner(UI_CONFIRM);
        return;
    }
    if(mode == EXITING) {
        heading(UI_TITLE);
        center(27, UI_CLOSED, 1);
        banner(UI_REPLAY);
        return;
    }
    if(mode == VICTORY || mode == DEFEAT) { results(); return; }
    scene();
    if(mode == CHOICE) {
        if(error_msg == 2) banner(UI_FULL);
        else if(error_msg == 3) banner(UI_EMPTY);
        else command_menu();
    } else if(mode == WARNING) {
        warning_screen();
    } else if(mode == CHARGE) {
        charge_screen();
    } else if(mode == SECOND_PHASE) {
        banner(UI_PHASE);
    } else if(mode == ATTACK) {
        if(move_id == HIT) {
            int label = gain ? UI_HIT_GAIN : UI_HIT;
            if(weapon == 1) label = gain ? UI_HIT_GAIN1 : UI_HIT1;
            if(weapon == 2) label = gain ? UI_HIT_GAIN2 : UI_HIT2;
            banner(label);
        }
        if(move_id == SKILL) {
            if(skill_id == CLEAVE) banner(UI_CUT);
            else if(skill_id == FLURRY) {
                if(landed == 0) banner(UI_FLURRY);
                else if(landed == 1) banner(UI_FLURRY_A);
                else if(landed == 2) banner(UI_FLURRY_B);
                else banner(UI_FLURRY_C);
            } else banner(skill_damage == 120 ? UI_STAND_120 : UI_STAND_90);
        }
        if(move_id == COUNTER) banner(weapon == 1 ? UI_COUNTER1 : (weapon == 2 ? UI_COUNTER2 : UI_COUNTER));
        if(move_id == POTION) {
            box(0, 52, 128, 12, 1);
            text_at(19, 55, UI_HEAL_GAIN, 0);
            number(70, 55, change, 0);
            text_at(change < 10 ? 82 : 88, 55, UI_HP, 0);
        }
    } else if(mode == IMPACT) {
        if(outcome == PARRIED) banner(gain ? UI_PARRY_GAIN : UI_PARRIED);
        else if(outcome == EVADED) banner(perfect ? UI_PERFECT : (high_step() ? UI_JUMPED : UI_DODGED));
        else {
            box(0, 52, 128, 12, 1);
            if(late == 2) text_at(8, 55, UI_MISSED, 0);
            else if(late) text_at(25, 55, UI_LATE, 0);
            else text_at(19, 55, UI_EARLY, 0);
            letter(86, 55, 45, 0);
            number(92, 55, strike_damage, 0);
        }
    }
}

static void set_mode(int next) {
    mode = next;
    elapsed = 0;
    error_msg = 0;
}

void e0_set_language(int value) {
    language = value == E0_RU ? E0_RU : E0_EN;
}

int e0_language(void) {
    return language;
}

static void reset_fight(void) {
    panel = BATTLE;
    selected = HIT;
    menu = 0;
    ap = 3;
    hp = 100;
    max_health = 390;
    enemy_hp = max_health;
    turn = 1;
    phase = 1;
    potions = 2;
    parries = 0;
    dodges = 0;
    counters = 0;
    streak = 0;
    strike = 0;
    pattern = NORMAL;
    strike_count = 1;
    strike_damage = 14;
    pattern_count = 0;
    available = 0;
    delay_ms = 0;
    skill_id = CLEAVE;
    skill_error = 0;
    skill_damage = 0;
    move_id = HIT;
    gain = 0;
    anim = 0;
    rng = 278;
    set_mode(CHOICE);
}

static void start_attack(int action) {
    elapsed = 0;
    if(action == SKILL && ap < skill_cost(skill_id)) { skill_error = 950; return; }
    if(action == POTION && !potions) { error_msg = 3; return; }
    if(action == POTION && hp == 100) { error_msg = 2; return; }
    move_id = action;
    panel = BATTLE;
    gain = action == HIT && ap < 6;
    if(action == HIT) ap = lesser(6, ap + 1);
    if(action == SKILL) {
        ap -= skill_cost(skill_id);
        skill_damage = damage_per_hit(skill_id);
    }
    if(action == POTION) {
        potions--;
        change = lesser(40, 100 - hp);
    }
    if(action == COUNTER) counters++;
    landed = 0;
    set_mode(ATTACK);
}

// Start with a readable single strike. Draw without replacement within a phase,
// bringing the two new patterns forward when the boss first changes phase.
static void prepare_wave(void) {
    int options = phase == 1 ? 15 : 63;
    if(rival == 1) options = 7;
    if(rival==2) options=(1<<PLUNGE)|(1<<ROOTS)|3;
    if(rival==5) options=(1<<REVERSE)|(1<<ROOTS)|12;
    if(rival==8) options=(1<<CHIMING)|(1<<REVERSE)|24;
    if(rival == 3) options = 13;
    if(rival == 4) options = 22;
    if(rival == 6 && phase == 1) options = 30;
    int fresh = (1 << COMBO) | (1 << FURY);
    if(available == 0) available = options;
    int pool = available;
    if(phase == 1 && pattern_count == 0) {
        pool = 1 << NORMAL;
        if(rival==2) pool=1<<PLUNGE;
        if(rival==5) pool=1<<REVERSE;
        if(rival==8) pool=1<<CHIMING;
        if(rival == 3) pool = 1 << CRUSH;
        if(rival == 4) pool = 1 << QUICK;
        if(rival == 6) pool = 1 << COMBO;
    }
    if(phase == 2 && pattern_count < 2) pool = available & fresh;
    if((pool & (pool - 1)) != 0) pool &= ~(1 << pattern);
    rng = (rng * 109 + anim + 89) % 65521;
    int candidates = 0;
    for(int id = NORMAL; id <= PLUNGE; id++) {
        if(pool & (1 << id)) candidates++;
    }
    int pick = rng % greater(1, candidates);
    for(int id = NORMAL; id <= PLUNGE; id++) {
        if(pool & (1 << id)) {
            if(pick == 0) { pattern = id; break; }
            pick--;
        }
    }
    available &= ~(1 << pattern);
    pattern_count++;
    strike_count = wave_size(pattern);
    strike_damage = rival == 1 ? 22 : 27;
    if(pattern == CRUSH) strike_damage = 39;
    if(pattern == DOUBLE_THRUST) strike_damage = 17;
    if(rival == 7) strike_damage += 6;
    // Missing a long combination should not take nearly the whole life bar.
    if(pattern == COMBO) strike_damage = rival == 7 ? 16 : 13;
    if(pattern == FURY) strike_damage = 14;
    if(pattern==CHIMING) strike_damage=15;
    if(pattern==REVERSE || pattern==PLUNGE) strike_damage=18;
    if(pattern==ROOTS) strike_damage=29;
    strike = 0;
    streak = 0;
    set_mode(WARNING);
}

static void next_strike(void) {
    strike++;
    duration = travel_ms(pattern, strike);
    if(rival == 7 || rival == 6) duration = divide(duration * (phase == 1 ? 91 : 83),100);
    if(rival == 3 && pattern == DOUBLE_THRUST && strike == 2) duration += 270;
    delay_ms = pattern == CRUSH ? 650 : 0;
    if(pattern==CHIMING && strike==2) delay_ms=350;
    if(pattern==ROOTS) delay_ms=240;
    if(options_set&4) duration=divide(duration*125,100);
    if(options_set&8) duration=divide(duration*88,100);
    set_mode(CHARGE);
}

static void resolve(int key) {
    int pos = 1000 * (elapsed - delay_ms);
    int diff = pos - target_time() * duration;
    perfect=0;
    if(diff < 0) diff = -diff;
    gain = 0;
    if(key == E0_OK && diff <= guard_span() * duration) {
        outcome = PARRIED;
        streak++;
        parries++;
        gain = ap < 6;
        ap = lesser(6, ap + 1);
        effect(2,35);
    } else if(key == (high_step() ? E0_UP : E0_DOWN) && diff <= 180 * duration) {
        perfect=diff<=40*duration && ap<6;
        if(perfect) ap++;
        effect(3,0);
        outcome = EVADED;
        dodges++;
    } else {
        outcome = MISSED;
        late = key == E0_NONE || key==E0_UP || key==E0_DOWN ? 2 : (pos > target_time() * duration);
        effect(1,105);
        hp = greater(0, hp - strike_damage);
    }
    set_mode(IMPACT);
}

static void next_turn(void) {
    turn++;
    selected = HIT;
    set_mode(CHOICE);
}

static int phase_changed(void) {
    if((rival == 6 || rival == 7) && phase == 1 && enemy_hp * 2 <= max_health) {
        phase = 2;
        available = 0;
        pattern_count = 0;
        return 1;
    }
    return 0;
}

static void advance(int key) {
    if(mode == CHOICE) {
        if(error_msg && elapsed >= 1100) error_msg = 0;
        if(key == E0_LEFT || key == E0_RIGHT || key == E0_UP || key == E0_DOWN) {
            selected = (selected + ((key == E0_LEFT || key == E0_UP) ? 2 : 1)) % 3;
            error_msg = 0;
        }
        if(key == E0_OK) {
            if(selected == SKILL) {
                panel = SKILLS;
                skill_id = CLEAVE;
                skill_error = 0;
            } else start_attack(selected);
        }
    } else if(mode == ATTACK) {
        int hits = flurry_active() ? 3 : 1;
        if(landed < hits && enemy_hp > 0 && elapsed >= impact_time(landed)) {
            landed++;
            int dmg = move_id == HIT ? base_hit() : (move_id == SKILL ? skill_damage : counter_hit());
            effect(move_id==POTION ? 6 : (move_id==COUNTER ? 5 : 4), move_id==COUNTER ? 75 : 0);
            if(move_id == POTION) hp += change;
            else enemy_hp = greater(0, enemy_hp - dmg);
        }
        if(elapsed >= hero_time() || (enemy_hp == 0 && elapsed >= impact_time(landed - 1) + 375)) {
            if(enemy_hp == 0) { set_mode(VICTORY); effect(7,155); return; }
            strike = 0;
            streak = 0;
            if(phase_changed()) set_mode(SECOND_PHASE);
            else if(move_id == COUNTER) next_turn();
            else prepare_wave();
        }
    } else if(mode == SECOND_PHASE && elapsed >= 1350) {
        if(move_id == COUNTER) next_turn();
        else prepare_wave();
    } else if(mode == WARNING && elapsed >= WARNING_MS) {
        next_strike();
    } else if(mode == CHARGE) {
        if(elapsed > duration + delay_ms) resolve(E0_NONE);
        else if(key == E0_OK || key == E0_DOWN || key == E0_UP) resolve(key);
    } else if(mode == IMPACT && elapsed >= rest_ms()) {
        if(!hp) { set_mode(DEFEAT); effect(8,230); }
        else if(strike < strike_count) next_strike();
        else if(streak == strike_count) start_attack(COUNTER);
        else next_turn();
    }
}

static void enter_fight(void) {
    rival = foe(target);
    entry_hp = hp;
    entry_pots = potions;
    reset_fight();
    hp = entry_hp;
    potions = entry_pots;
    max_health = enemy_size(rival);
    enemy_hp = max_health;
    panel = BATTLE;
}

static void settle_fight(void) {
    if(mode == DEFEAT) {
        rest((quests & BRIDGED) ? 11 : 0);
    } else {
        int first_visit=!(quests&CRANK);
        node = target;
        flags |= bit_for(node);
        trail |= area_bit(node);
        coins = lesser(99,coins+5);
        reward = UI_FOELOOT;
        if(node == 1 && first_visit) { quests |= CRANK; reward = UI_LENS_GET; }
        if(node == 10 && potions < 6) { potions++; reward = UI_FOUND; }
        go_map();
        if(node==1 && first_visit) tell(LIGHT_SCENE,2,MAP);
        if(node==7) tell(RUIN_SCENE,1,MAP);
        if(node==8) tell(CAVE_SCENE,1,MAP);
        if(node==10) tell(SHRINE_SCENE,1,MAP);
        if(node==2 || node==9 || node==13) {
            arrive();
            if(node==2) tell(WOOD_SCENE,1,WOODS);
            if(node==13) tell(BELLS_SCENE,1,BELLS);
        }
        if(node == 17) { panel = ENDING; page = 0; leaf = 1; }
    }
    mode = CHOICE;
}

static void map_step(int key) {
    if(key == E0_BACK) {
        if(target != node) { target = node; reward = 0; return; }
        paused_at = MAP;
        menu = 0;
        panel = PAUSE;
    } else if(key == E0_OK) {
        reward = 0;
        if(target == node && (foe(node) || node == 6)) {
            reward = UI_SELECT_ROAD;
            timer = 0;
            return;
        }
        arrive();
    } else if(key) {
        reward = 0;
        int next = neighbor(node,key);
        if(next != node) target = next;
        else {
            target = node;
            timer = 0;
            reward = UI_NO_PATH;
        }
    }
}

static void navigate(int key) {
    if(panel >= FIRE) { extras(key); return; }
    if(panel == INTRO || panel == STORY || panel == ENDING) { story_step(key); return; }
    if(panel == TITLE) { step_title(key); return; }
    if(panel == MAP) { map_step(key); return; }
    if(panel == WOODS) { step_forest(key); return; }
    if(!key && panel != SKILLS) return;
    if(panel == PLACE) {
        if(key == E0_BACK) go_map();
        else if(key == E0_OK) {
            if(blocked(target)) go_map();
            else enter_fight();
        }
    } else if(panel == SAVE_WARN) {
        if(key) panel = save_return;
    } else if(panel == NEW_CONFIRM) {
        if(key == E0_OK) begin_journey();
        if(key == E0_BACK) main_menu();
    } else if(panel == SKILLS) {
        if(key == E0_BACK) panel = BATTLE;
        if(key == E0_UP || key == E0_LEFT) skill_id = (skill_id + 2) % 3;
        if(key == E0_DOWN || key == E0_RIGHT) skill_id = (skill_id + 1) % 3;
        if(key != E0_NONE) skill_error = 0;
        if(key == E0_OK) start_attack(SKILL);
    } else if(panel == PAUSE) {
        int count = paused_at == MAP ? 6 : 5;
        if(key == E0_UP || key == E0_LEFT) menu = (menu + count - 1) % count;
        if(key == E0_DOWN || key == E0_RIGHT) menu = (menu + 1) % count;
        if(key == E0_BACK) panel = paused_at;
        if(key == E0_OK) {
            return_to = PAUSE;
            if(menu == 0) panel = paused_at == MAP ? GOAL : paused_at;
            if(menu == 1) {
                if(paused_at == MAP) open_bag();
                else panel=ACTION_HELP;
            }
            if(menu == 2 && paused_at == MAP) {
                inspect_node = node;
                panel = COAST_VIEW;
            }
            if(menu == count-3) {
                choice = language;
                draft_options = options_set;
                loudness = volume;
                setting = 0;
                panel = SETTINGS;
            }
            if(menu == count-2) panel = CONFIRM_RESET;
            if(menu == count-1) panel = CONFIRM_EXIT;
        }
    } else if(panel == SETTINGS) {
        if(key == E0_UP) setting = (setting+4)%5;
        if(key == E0_DOWN) setting = (setting+1)%5;
        if(key == E0_LEFT || key == E0_RIGHT) {
            if(setting == 0) choice = 1 - choice;
            else if(setting==1) loudness = (loudness + (key == E0_LEFT ? 3 : 1)) % 4;
            else if(setting==2) draft_options ^= 2;
            else if(setting==3) draft_options ^= 1;
            else draft_options=(draft_options&3)+4*((divide(draft_options,4)+(key==E0_LEFT ? 2 : 1))%3);
        }
        if(key == E0_OK) {
            e0_set_language(choice);
            volume = loudness;
            options_set=draft_options;
        }
        if(key == E0_OK || key == E0_BACK) panel = return_to;
    } else if(panel == GUIDE || panel == ACTION_HELP || panel == DEFENSE_HELP) {
        if(key == E0_BACK) panel = return_to;
        else if(key == E0_LEFT || key == E0_UP) {
            if(panel == DEFENSE_HELP) panel = ACTION_HELP;
            else if(panel == ACTION_HELP) panel = GUIDE;
            else panel = return_to;
        } else if(key == E0_RIGHT || key == E0_OK || key == E0_DOWN) {
            if(panel == GUIDE) panel = ACTION_HELP;
            else if(panel == ACTION_HELP) panel = DEFENSE_HELP;
            else panel = return_to;
        }
    } else {
        if(key == E0_BACK) panel = return_to;
        if(key == E0_OK && panel == CONFIRM_RESET) {
            if(paused_at == MAP) main_menu();
            else { rest(0); mode = CHOICE; }
        }
        if(key == E0_OK && panel == CONFIRM_EXIT) {
            panel = BATTLE;
            set_mode(EXITING);
        }
    }
}

void e0_restore_notice(int status) {
    restore_status=status;
    panel=RESTORE;
    render();
}
void e0_save_failed(void) {
    if(panel != SAVE_WARN) {
        save_return = panel;
        panel = SAVE_WARN;
        render();
    }
}

void e0_reset(void) {
    reset_fight();
    rival = 7;
    reward = 0;
    track = 0;
    main_menu();
    render();
}

#define BOSS_BREAK 24
static int track_start(int id) {
    int pos = 2 * id;
    return e0_tracks[pos] + 256 * e0_tracks[pos+1];
}

// Use the same motif across the journey. Cadences play once.
// The gatekeeper repeats the slow section until the second phase.
static int soundtrack(void) {
    if(mode == EXITING || panel == PAUSE || panel == CONFIRM_RESET || panel == CONFIRM_EXIT || panel==GOAL || panel==COAST_VIEW || panel==BAG) return 0;
    if(panel == TITLE) return 1;
    if(panel == INTRO) return page == 0 ? 1 : (page == 1 ? 2 : 3);
    if(panel == FISHING || panel == FIRE) return 9;
    if(panel == BATTLE || panel == SKILLS) {
        if(mode == VICTORY) return 6;
        if(mode == DEFEAT) return 7;
        if(rival == 7) return phase == 1 ? 5 : 8;
        return 4;
    }
    if(panel == PLACE && target == 17 && (flags & VILLAGE)) return 5;
    if(panel == STORY || panel == ENDING) return 1;
    if(panel == WOODS) return 2;
    return 3;
}

static void music_clock(int ms) {
    int level = panel == SETTINGS ? loudness : volume;
    int want = level ? soundtrack() : 0;
    pitch_hz = 0;
    strength = 0;
    if(level && panel == BELLS && pulses && timer < 390) {
        pitch_hz = (tune & 1) ? 660 : 440;
        strength = timer < 150 ? 12*level : 5*level;
        return;
    }
    if(!want) { track = 0; return; }
    int id = want == 8 ? 5 : (want == 9 ? 8 : want);
    int start = track_start(id - 1);
    int end = track_start(id);
    if(want == 5) end = start + BOSS_BREAK;
    if(want == 8) start += BOSS_BREAK;
    if(track != want) {
        track = want;
        note = start;
        clock_ms = 0;
    } else clock_ms += lesser(ms,250);
    while(note < end && clock_ms >= e0_notes[2*note+1] * 8) {
        clock_ms -= e0_notes[2*note+1] * 8;
        note++;
    }
    if(note >= end) {
        if(track == 6 || track == 7 || clock_ms < (track <= 3 ? 1100 : 80)) {
            clock_ms = lesser(clock_ms,2000);
            return;
        }
        note = start;
        clock_ms = 0;
    }
    int code = e0_notes[2*note];
    int p = (code & 31) * 2;
    int span = e0_notes[2*note+1] * 8;
    int hold = (code & 128) ? divide(span * 57,100) : span - lesser(32,divide(span,10));
    if(!p || clock_ms >= hold) return;
    pitch_hz = e0_pitch[p] + 256 * e0_pitch[p+1];
    // Taper long notes in steps. The speaker driver squares the amplitude.
    int peak = (level == 1 ? 15 : (level == 2 ? 27 : 42)) + ((code >> 5) & 3) * level * 2;
    int t = clock_ms;
    if(t < 20) peak = divide(peak * 3,4);
    if(t > 60) peak = divide(peak * 4,5);
    if(t > 160) peak = divide(peak * 4,5);
    if(t > 600) peak = divide(peak * 2,3);
    if(t > 360 || hold-t < 30) peak = divide(peak * 3,4);
    if(panel == BATTLE && (mode == CHARGE || mode == IMPACT)) peak = divide(peak * 3,4);
    strength = peak;
}

void e0_audio(int ms) {
    music_clock(ms);
    if(fx_time>0) pulse_ms=greater(0,pulse_ms-ms);
    if(!fx_id) return;
    if(panel!=BATTLE && panel!=FISHING) { fx_id=0; pulse_ms=0; return; }
    int t=fx_time;
    fx_time+=lesser(100,ms);
    if(t>=180) { if(!pulse_ms) fx_id=0; return; }
    if((options_set&2) || fx_id==7 || fx_id==8) return;
    int tone=0;
    if(fx_id==1 && t<125) tone=355-t;
    if(fx_id==2) tone=t<45 ? 880 : (t<95 ? 659 : 784);
    if(fx_id==3 && t<75) tone=490-3*t;
    if(fx_id==4 && t<75) tone=590-4*t;
    if(fx_id==5) tone=t<60 ? 294 : (t<110 ? 440 : 587);
    if(fx_id==6 || fx_id==9) tone=t<80 ? 523 : 784;
    if(tone) { pitch_hz=tone; strength=t<60 ? 29 : (t<110 ? 21 : 13); }
}

int e0_frequency(void) {
    return pitch_hz;
}

int e0_strength(void) {
    return strength;
}

static int pier_state(void) {
    if(panel != FISHING) return 0;
    if(catch_time) return timer < catch_time ? 1 : 2;
    if(timer>=3100 && timer<5300) return 5;
    return message && timer < 1450 ? 3 : 4;
}

int e0_redraw(int dt, int key) {
    if(key || panel != FISHING) return 1;
    int future = timer + lesser(100,dt);
    // Republish the latest snapshot occasionally in case the GUI missed an update.
    if(!catch_time && ((timer<3100 && future>=3100) || (timer<5300 && future>=5300))) return 1;
    if(divide(timer,400) != divide(future,400)) return 1;
    if(catch_time) return (timer < catch_time && future >= catch_time) || future > catch_time+850;
    return message && timer < 1450 && future >= 1450;
}

void e0_step(int milliseconds, int button) {
    // A long Back discards only the in-progress fight. Continue still
    // restores the most recent checkpoint stored outside combat.
    if(button == E0_HOME) {
        fx_id=0; pulse_ms=0;
        main_menu();
        render();
        return;
    }
    int dt = lesser(100, greater(0, milliseconds));
    int old_pier = pier_state();
    if(panel==FISHING && catch_time && timer<catch_time && timer+dt>=catch_time && button!=E0_BACK && button!=E0_LEFT) effect(9,65);
    timer = timer >= 60000 ? 6000 : timer+dt;
    if(panel == BATTLE && (mode == VICTORY || mode == DEFEAT)) {
        if(button == E0_OK || button == E0_BACK) settle_fight();
    } else if(panel != BATTLE) {
        if(panel == SKILLS) skill_error = greater(0, skill_error - dt);
        navigate(button);
    } else if(button == E0_BACK && mode != VICTORY && mode != DEFEAT && mode != EXITING) {
        menu = 0;
        paused_at = BATTLE;
        panel = PAUSE;
    } else {
        anim = (anim + dt) % 58880;
        elapsed = lesser(60000, elapsed + dt);
        advance(button);
    }
    if(button || !old_pier || old_pier != pier_state()) render();
}

int e0_exit_requested(void) {
    return mode == EXITING;
}

int e0_active(void) {
    return panel == BATTLE && mode != CHOICE &&
           mode != DEFEAT && mode != VICTORY && mode != EXITING;
}
