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

#define MISSED 0
#define PARRIED 1
#define EVADED 2

uint8_t e0_pixels[E0_SIZE];
static int mode, panel, selected, menu, move_id, elapsed, anim;
static int hp, enemy_hp, ap, potions, phase, turn, strike, streak, outcome;
static int duration, rng, landed, change, error_msg, parries, dodges, counters;
static int late;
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
    if(id == DOUBLE_THRUST) return 2;
    if(id == COMBO) return 4;
    if(id == FURY) return 5;
    return 1;
}

// Each run of the marker lasts exactly this long, excluding the heavy windup.
static int travel_ms(int id, int hit_number) {
    if(id == QUICK) return 740;
    if(id == DOUBLE_THRUST) return 1240;
    if(id == CRUSH) return 1830;
    if(id == COMBO) return 940;
    if(id == FURY) return 1300 - 150 * (hit_number - 1);
    return 1450;
}

static int rest_ms(void) {
    if(strike >= strike_count || hp == 0) return 730;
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
    if(code < 32 || code > 128) return;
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
    bar(73, enemy_hp, 240, 1);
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

static void monolith(void) {
    // The top edge is fractured. Leave a full light pixel between sword and stone.
    box(54, 18, 20, 13, 1);
    box(55, 17, 18, 1, 1);
    box(57, 16, 16, 1, 1);
    box(60, 15, 11, 1, 1);
    box(64, 14, 7, 1, 1);
    pixel(66, 15, 0);
    pixel(65, 16, 0);
    pixel(72, 18, 0);
    number(55, 20, 100, 0);
    box(55, 31, 18, 5, 1);
    box(55, 36, 16, 3, 1);
    box(56, 39, 13, 2, 1);
    box(56, 41, 5, 1, 1);
    line(57, 29, 59, 32, 0);
    line(59, 32, 58, 34, 0);
    line(70, 28, 69, 33, 0);
    line(69, 33, 66, 36, 0);
    pixel(61, 38, 0);
    pixel(63, 39, 0);
    pixel(72, 38, 1);
    pixel(54, 34, 1);
    line(55, 41, 60, 36, 0);
    line(60, 36, 65, 41, 0);
    line(65, 41, 68, 36, 0);
    line(68, 36, 72, 40, 0);
}

static void valley(void) {
    // Keep the space between the fighters clear during lunges.
    if(mode == CHOICE || mode == SECOND_PHASE || mode == WARNING ||
       (mode == ATTACK && (move_id == POTION || elapsed < 70))) monolith();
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

static void fighter(int x, int pose, int time) {
    int y = 21;
    int swing = pose == 1;
    int guard = pose == 2;
    int slumped = pose == 3;
    int high = (divide(time, 310) & 1);
    if(slumped) y += 5;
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

static void guardian(int x, int pose, int time) {
    int y = 13 + (divide(time, 420) & 1);
    if(pose == 1) y = 13;
    if(pose == 2) y = 15;
    sprite(img_boss, x, y, 1);
    if(phase == 2) {
        line(x + 20, y + 10, x + 28, y + 10, 1);
        pixel(x + 23, y + 9, 1);
        flash(x + 24, y + 21, 3);
    }
    if(pose == 1) windup(x, y, elapsed + (mode == CHARGE ? WARNING_MS : 0));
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
    hud();
}

static void tab(int x, int width, int index, const uint8_t* icon, int name) {
    int focus = selected == index;
    if(focus) box(x, 52, width, 12, 1);
    sprite(icon, x + 2, 54, 1 - focus);
    text_at(x + 12, 55, name, 1 - focus);
}

static void command_menu(void) {
    box(0, 51, 128, 1, 1);
    tab(0, 48, HIT, img_blade, UI_ATTACK);
    tab(49, 42, SKILL, img_burst, UI_SKILL);
    tab(92, 36, POTION, img_bottle, UI_HEAL);
    box(48, 53, 1, 10, 1);
    box(91, 53, 1, 10, 1);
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
    if(pattern == NORMAL) announce(UI_NORMAL, UI_NORMAL_HINT);
    if(pattern == QUICK) announce(UI_QUICK, UI_QUICK_HINT);
    if(pattern == DOUBLE_THRUST) announce(UI_THRUST, UI_THRUST_HINT);
    if(pattern == CRUSH) announce(UI_CRUSH, UI_CRUSH_HINT);
    if(pattern == COMBO) announce(UI_COMBO, UI_COMBO_HINT);
    if(pattern == FURY) announce(UI_FURY, UI_FURY_HINT);
}

static void meter(int y, int fraction) {
    box(3, y, 122, 7, 1);
    box(4, y + 1, 120, 5, 0);
    // From 64% to 100%: dodge. From 75.5% to 88.5%: parry.
    for(int i = 77; i < 120; i++) {
        for(int j = 0; j < 5; j++) {
            if((i >= 91 && i <= 106) || (i + j) % 2 == 0) pixel(4 + i, y + 1 + j, 1);
        }
    }
    int x = 4 + divide(119 * fraction + 500, 1000);
    box(x - 1, y - 1, 3, 9, 0);
    box(x, y - 1, 1, 9, 1);
    line(x - 2, y - 3, x, y - 1, 1);
    line(x + 2, y - 3, x, y - 1, 1);
    box(x - 2, y - 3, 5, 1, 1);
}

static void charge_screen(void) {
    box(0, 51, 128, 13, 0);
    meter(55, divide(greater(0, elapsed - delay_ms) * 1000, duration));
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
    number(102, 43, potions, 1);
    banner(UI_NEXT);
}

static void help_defense(void) {
    heading(UI_DEFENSE);
    text_at(3, 13, UI_PARRY, 1);
    text_at(3, 23, UI_DODGE, 1);
    box(100, 13, 11, 6, 1);
    for(int x = 89; x <= 121; x++) {
        for(int y = 23; y <= 28; y++) {
            if((x >= 100 && x <= 110) || (x + y) % 2 == 0) pixel(x,y,1);
        }
    }
    meter(35, 820);
    center(44, UI_COUNTER_DESC, 1);
    banner(UI_PREVIOUS);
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
    heading(UI_TITLE);
    menu_item(13, 0, UI_RESUME);
    menu_item(23, 1, UI_HELP);
    menu_item(33, 2, UI_SETTINGS);
    menu_item(43, 3, UI_RESTART);
    menu_item(53, 4, UI_QUIT);
}

static void settings_screen(void) {
    heading(UI_SETTINGS);
    center(14, UI_LANGUAGE, 1);
    menu_item(26, E0_EN, UI_EN);
    menu_item(39, E0_RU, UI_RU);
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
    banner(UI_REPLAY);
}

static void render(void) {
    for(int i = 0; i < E0_SIZE; i++) e0_pixels[i] = 0;
    if(panel == SKILLS) { skill_menu(); return; }
    if(panel == PAUSE) { pause_screen(); return; }
    if(panel == SETTINGS) { settings_screen(); return; }
    if(panel == ACTION_HELP) { help_actions(); return; }
    if(panel == DEFENSE_HELP) { help_defense(); return; }
    if(panel == CONFIRM_RESET || panel == CONFIRM_EXIT) {
        heading(UI_PAUSED);
        if(panel == CONFIRM_RESET) center(22, UI_RESET_Q, 1);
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
        if(move_id == HIT) banner(gain ? UI_HIT_GAIN : UI_HIT);
        if(move_id == SKILL) {
            if(skill_id == CLEAVE) banner(UI_CUT);
            else if(skill_id == FLURRY) {
                if(landed == 0) banner(UI_FLURRY);
                else if(landed == 1) banner(UI_FLURRY_A);
                else if(landed == 2) banner(UI_FLURRY_B);
                else banner(UI_FLURRY_C);
            } else banner(skill_damage == 120 ? UI_STAND_120 : UI_STAND_90);
        }
        if(move_id == COUNTER) banner(UI_COUNTER);
        if(move_id == POTION) {
            box(0, 52, 128, 12, 1);
            text_at(28, 55, UI_HEAL_GAIN, 0);
            number(70, 55, change, 0);
            text_at(change < 10 ? 82 : 88, 55, UI_HP, 0);
        }
    } else if(mode == IMPACT) {
        if(outcome == PARRIED) banner(gain ? UI_PARRY_GAIN : UI_PARRIED);
        else if(outcome == EVADED) banner(UI_DODGED);
        else {
            box(0, 52, 128, 12, 1);
            if(late == 2) text_at(31, 55, UI_MISSED, 0);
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

void e0_reset(void) {
    panel = BATTLE;
    selected = HIT;
    menu = 0;
    ap = 3;
    hp = 100;
    enemy_hp = 240;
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
    render();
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
    int fresh = (1 << COMBO) | (1 << FURY);
    if(available == 0) available = options;
    int pool = available;
    if(phase == 1 && pattern_count == 0) pool = 1 << NORMAL;
    if(phase == 2 && pattern_count < 2) pool = available & fresh;
    if((pool & (pool - 1)) != 0) pool &= ~(1 << pattern);
    rng = (rng * 109 + anim + 89) % 65521;
    int candidates = 0;
    for(int id = NORMAL; id <= FURY; id++) {
        if(pool & (1 << id)) candidates++;
    }
    int pick = rng % greater(1, candidates);
    for(int id = NORMAL; id <= FURY; id++) {
        if(pool & (1 << id)) {
            if(pick == 0) { pattern = id; break; }
            pick--;
        }
    }
    available &= ~(1 << pattern);
    pattern_count++;
    strike_count = wave_size(pattern);
    strike_damage = phase == 1 ? 14 : 19;
    // Missing a long combination should not take nearly the whole life bar.
    if(pattern == COMBO) strike_damage = 10;
    if(pattern == FURY) strike_damage = 9;
    strike = 0;
    streak = 0;
    set_mode(WARNING);
}

static void next_strike(void) {
    strike++;
    duration = travel_ms(pattern, strike);
    delay_ms = pattern == CRUSH ? 650 : 0;
    set_mode(CHARGE);
}

static void resolve(int key) {
    int pos = 1000 * (elapsed - delay_ms);
    int diff = pos - 820 * duration;
    if(diff < 0) diff = -diff;
    gain = 0;
    if(key == E0_OK && diff <= 65 * duration) {
        outcome = PARRIED;
        streak++;
        parries++;
        gain = ap < 6;
        ap = lesser(6, ap + 1);
    } else if(key == E0_DOWN && diff <= 180 * duration) {
        outcome = EVADED;
        dodges++;
    } else {
        outcome = MISSED;
        late = key == E0_NONE ? 2 : (pos > 820 * duration);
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
    if(phase == 1 && enemy_hp <= 120) {
        phase = 2;
        available = 0;
        pattern_count = 0;
        return 1;
    }
    return 0;
}

static void advance(int key) {
    if(mode == EXITING || mode == VICTORY || mode == DEFEAT) {
        if(key == E0_OK) e0_reset();
        if(key == E0_BACK) set_mode(EXITING);
    } else if(mode == CHOICE) {
        if(error_msg && elapsed >= 1100) error_msg = 0;
        if(key == E0_LEFT || key == E0_RIGHT) {
            selected = (selected + (key == E0_LEFT ? 2 : 1)) % 3;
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
            int dmg = move_id == HIT ? 24 : (move_id == SKILL ? skill_damage : 42);
            if(move_id == POTION) hp += change;
            else enemy_hp = greater(0, enemy_hp - dmg);
        }
        if(elapsed >= hero_time() || (enemy_hp == 0 && elapsed >= impact_time(landed - 1) + 375)) {
            if(enemy_hp == 0) { set_mode(VICTORY); return; }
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
        else if(key == E0_OK || key == E0_DOWN) resolve(key);
    } else if(mode == IMPACT && elapsed >= rest_ms()) {
        if(!hp) set_mode(DEFEAT);
        else if(strike < strike_count) next_strike();
        else if(streak == strike_count) start_attack(COUNTER);
        else next_turn();
    }
}

static void navigate(int key) {
    if(panel == SKILLS) {
        if(key == E0_BACK) panel = BATTLE;
        if(key == E0_UP || key == E0_LEFT) skill_id = (skill_id + 2) % 3;
        if(key == E0_DOWN || key == E0_RIGHT) skill_id = (skill_id + 1) % 3;
        if(key != E0_NONE) skill_error = 0;
        if(key == E0_OK) start_attack(SKILL);
    } else if(panel == PAUSE) {
        if(key == E0_UP || key == E0_LEFT) menu = (menu + 4) % 5;
        if(key == E0_DOWN || key == E0_RIGHT) menu = (menu + 1) % 5;
        if(key == E0_BACK) panel = BATTLE;
        if(key == E0_OK) {
            if(menu == 0) panel = BATTLE;
            if(menu == 1) panel = ACTION_HELP;
            if(menu == 2) {
                choice = language;
                panel = SETTINGS;
            }
            if(menu == 3) panel = CONFIRM_RESET;
            if(menu == 4) panel = CONFIRM_EXIT;
        }
    } else if(panel == SETTINGS) {
        if(key == E0_UP || key == E0_DOWN || key == E0_LEFT || key == E0_RIGHT)
            choice = 1 - choice;
        if(key == E0_OK) e0_set_language(choice);
        if(key == E0_OK || key == E0_BACK) panel = PAUSE;
    } else if(panel == ACTION_HELP || panel == DEFENSE_HELP) {
        if(key == E0_BACK) panel = PAUSE;
        else if(key == E0_LEFT) panel = panel == DEFENSE_HELP ? ACTION_HELP : PAUSE;
        else if(key == E0_RIGHT || key == E0_OK) panel = panel == ACTION_HELP ? DEFENSE_HELP : PAUSE;
        else if(key == E0_UP || key == E0_DOWN) panel = panel == ACTION_HELP ? DEFENSE_HELP : ACTION_HELP;
    } else {
        if(key == E0_BACK) panel = PAUSE;
        if(key == E0_OK && panel == CONFIRM_RESET) e0_reset();
        if(key == E0_OK && panel == CONFIRM_EXIT) {
            panel = BATTLE;
            set_mode(EXITING);
        }
    }
}

void e0_step(int milliseconds, int button) {
    int dt = lesser(100, greater(0, milliseconds));
    if(panel != BATTLE) {
        if(panel == SKILLS) skill_error = greater(0, skill_error - dt);
        navigate(button);
    } else if(button == E0_BACK && mode != VICTORY && mode != DEFEAT && mode != EXITING) {
        menu = 0;
        panel = PAUSE;
    } else {
        anim = (anim + dt) % 58880;
        elapsed = lesser(60000, elapsed + dt);
        advance(button);
    }
    render();
}

int e0_exit_requested(void) {
    return mode == EXITING;
}

int e0_active(void) {
    return panel == BATTLE && mode != CHOICE &&
           mode != DEFEAT && mode != VICTORY && mode != EXITING;
}

