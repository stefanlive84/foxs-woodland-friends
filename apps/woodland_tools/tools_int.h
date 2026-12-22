/* Fox's Woodland Friends: Tools suite (alarm, reminders, stopwatch, countdown,
 * calculator, notepad). Internal header shared by the tools_*.c files.
 * Linked into the core with the pet game (WOODLAND_SHELL). GPL-2.0-or-later. */
#ifndef WOODLAND_TOOLS_INT_H
#define WOODLAND_TOOLS_INT_H
#include "plugins/woodland/woodland.h"
#include "woodland_tools.h"

#define TD_PATH    SAVE_DIR "/tools.dat"
#define TD_MAGIC   0x574c5444u          /* "WLTD" */
#define TD_VERSION 1

#define N_ALARMS   3
#define N_MEDS     6
#define MED_TIMES  3
#define N_LAPS     5
#define N_NOTES    8
#define NOTE_LEN   300

struct t_alarm {
    uint8_t h, m;
    uint8_t days;                /* bit n = weekday n, 0 = Sunday; 0 = once */
    uint8_t on;
    char    label[9];
    uint8_t pad;
};

struct t_med {
    char     name[11];
    char     dose[9];
    uint16_t t[MED_TIMES];       /* minutes after midnight */
    uint8_t  nt;                 /* 1..3 times a day */
    uint8_t  on;
};

struct t_tools {
    uint32_t magic;
    uint16_t version, size;
    uint8_t  h24, vol, dim, pad0;                 /* settings */
    struct t_alarm alarm[N_ALARMS];
    struct t_med   med[N_MEDS];
    uint16_t logday[7];                           /* day number held by log slot d % 7 */
    uint8_t  log[7][N_MEDS];                      /* bit k = dose k taken */
    uint8_t  sw_run, sw_nlap;                     /* stopwatch */
    uint32_t sw_acc, sw_rtc0;                     /* elapsed ticks when stopped, RTC at last start */
    uint32_t sw_lap[N_LAPS];
    uint8_t  cd_run, cd_h, cd_m, cd_s;            /* countdown: preset + running flag */
    uint32_t cd_rem, cd_end;                      /* seconds left when paused, RTC end when running */
    char     note[N_NOTES][NOTE_LEN + 1];
    uint32_t crc;
};

extern struct t_tools wt;

/* tools.c */
int      wt_key(int ticks);             /* a K_* from woodland.h; keeps ticking; K_BACK once USB is hit */
bool     wt_usb(void);
void     wt_save(void);
uint32_t wt_now(void);                  /* RTC seconds (0 if the clock is invalid) */
uint32_t wt_now_any(void);              /* RTC seconds, or a session clock if the RTC is invalid */
void     wt_frame(const char *title);   /* scene + orange header */
void     wt_fmt_time(char *b, size_t n, int minutes);   /* per the 12/24 h setting */
bool     wt_confirm(const char *l1, const char *l2);
void     wt_chime_once(void);
int      wt_list(const char *title, struct li *it, int n, int sel, int rowh, int top, int bottom, void (*extra)(void));  /* -1 back */
void     wt_seg_text(int cx, int y, int dw, int dh, const char *s, fb_data c);
void     wt_hint(int y, const char *s);
extern const char *const wt_dayname[7];

/* tools_time.c */
void wt_alarm_screen(void);
void wt_meds_screen(void);
void wt_stopwatch_screen(void);
void wt_countdown_screen(void);
bool wt_time_due(char *l1, char *l2, int *kind, int *idx, int *slot);   /* next due alert */
bool wt_time_armed(void);
int  wt_time_summary(int tool, char *b, size_t n);
void wt_time_done(int kind, int idx, int slot, bool taken);
void wt_time_load_fix(void);
enum { AL_ALARM, AL_MED, AL_CD };

/* tools_text.c */
bool wt_keyboard(const char *title, char *buf, int maxlen);
void wt_calc_screen(void);
void wt_notes_screen(void);
int  wt_notes_count(void);

#endif
