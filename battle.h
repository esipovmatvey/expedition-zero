#pragma once
#include <stdint.h>

// Values are independent of the order of the platform InputKey enum.
#define E0_NONE 0
#define E0_LEFT 1
#define E0_RIGHT 2
#define E0_UP 3
#define E0_DOWN 4
#define E0_OK 5
#define E0_BACK 6
#define E0_HOME 7
#define E0_SIZE 1024

extern uint8_t e0_pixels[E0_SIZE];
#define E0_EN 0
#define E0_RU 1
void e0_set_language(int value);
int e0_language(void);
void e0_reset(void);
void e0_step(int milliseconds, int button);
int e0_exit_requested(void);
int e0_active(void);


int e0_saved(void);
int e0_volume(void);
int e0_extra(void);
void e0_load(int value, int items, int sound);
void e0_save_failed(void);
void e0_audio(int ms);
int e0_frequency(void);
int e0_strength(void);

int e0_redraw(int dt, int key);

int e0_trail(void);
void e0_progress(int v);
int e0_options(void);
void e0_config(int v);
int e0_vibration(void);
void e0_restore_notice(int status);
