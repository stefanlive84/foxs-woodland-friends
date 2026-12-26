/* Fox's Woodland Friends for Android: stand-in for Rockbox's plugin.h.
 * Superset of the API the pet game, the Tools and the fwf_* arcade games use.
 * Same names and meanings as on the YP3; implemented with SDL2 in host.c. */
#ifndef HOST_PLUGIN_H
#define HOST_PLUGIN_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <dirent.h>

#define LCD_WIDTH 128
#define LCD_HEIGHT 160
typedef uint16_t fb_data;
#define LCD_RGBPACK(r, g, b) ((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define HZ 100
#define TIME_AFTER(a, b) ((long)(b) - (long)(a) < 0)
#define FONT_SYSFIXED (-1)
#define DRMODE_FG 2
#define SCREEN_MAIN 0
#define SYS_EVENT 0x80000000
#define SYS_USB_CONNECTED (SYS_EVENT | 0)
#define SYS_POWEROFF (SYS_EVENT | 1)
#define SYS_BATTERY_UPDATE (SYS_EVENT | 2)
#define BUTTON_NONE 0
#define BUTTON_UP 0x01
#define BUTTON_DOWN 0x02
#define BUTTON_LEFT 0x04
#define BUTTON_RIGHT 0x08
#define BUTTON_SELECT 0x10
#define BUTTON_VOL_UP 0x20
#define BUTTON_VOL_DOWN 0x40
#define BUTTON_POWER 0x80
#define BUTTON_REL 0x02000000
#define BUTTON_REPEAT 0x04000000
#define ATTR_DIRECTORY 0x10
#define SOUND_VOLUME 0
#define REPEAT_ALL 1
#define AUDIO_STATUS_PLAY 1
#define AUDIO_STATUS_PAUSE 2
#define PLAYLIST_INSERT_LAST (-3)
#define RGB565 565
#define RGB565SWAPPED 5655
#define LCD_PIXELFORMAT RGB565
#define HAVE_BACKLIGHT_BRIGHTNESS
#define MIN_BRIGHTNESS_SETTING 1
#define MAX_BRIGHTNESS_SETTING 10
#define CHARGING_MONITOR 2
#define CONFIG_CHARGING CHARGING_MONITOR

enum plugin_status { PLUGIN_OK = 0, PLUGIN_USB_CONNECTED = -1 };
struct frame_buffer_t { fb_data *fb_ptr; long stride; };
struct viewport { struct frame_buffer_t *buffer; };
struct screen { struct viewport **current_viewport; };
struct dirinfo { unsigned attribute; };
struct mp3entry { char path[260]; char *title; char *artist; unsigned long length, elapsed; };
struct user_settings { int repeat_mode; int brightness; };
struct system_status { int volume; };
struct playlist_info { int x; };
struct playlist_insert_context { int x; };
struct playlist_track_info { char filename[260]; int attr, index, display_index; };

struct plugin_api {
    void (*lcd_update)(void);
    struct viewport *(*lcd_set_viewport)(struct viewport *vp);
    void (*lcd_setfont)(int font);
    void (*lcd_set_drawmode)(int mode);
    int (*lcd_getstringsize)(const unsigned char *str, int *w, int *h);
    void (*lcd_set_foreground)(unsigned fg);
    void (*lcd_putsxy)(int x, int y, const unsigned char *s);
    struct screen **screens;
    long (*button_get_w_tmo)(int ticks);
    int (*button_status)(void);
    void (*button_clear_queue)(void);
    long (*default_event_handler_ex)(long ev, void (*cb)(void *), void *p);
    long (*default_event_handler)(long ev);
    unsigned (*sleep)(unsigned ticks);
    volatile long *current_tick;
    struct tm *(*get_time)(void);
    time_t (*mktime)(struct tm *t);
    int (*mkdir)(const char *p);
    int (*open)(const char *p, int fl, ...);
    int (*close)(int fd);
    ssize_t (*read)(int fd, void *b, size_t n);
    ssize_t (*write)(int fd, const void *b, size_t n);
    void *(*memset)(void *, int, size_t);
    void *(*memmove)(void *, const void *, size_t);
    size_t (*strlcpy)(char *, const char *, size_t);
    size_t (*strlcat)(char *, const char *, size_t);
    char *(*strchr)(const char *, int);
    char *(*strrchr)(const char *, int);
    int (*strcmp)(const char *, const char *);
    int (*strcasecmp)(const char *, const char *);
    size_t (*strlen)(const char *);
    int (*snprintf)(char *, size_t, const char *, ...);
    void (*srand)(unsigned);
    int (*rand)(void);
    void (*qsort)(void *, size_t, size_t, int (*)(const void *, const void *));
    DIR *(*opendir)(const char *);
    int (*closedir)(DIR *);
    struct dirent *(*readdir)(DIR *);
    struct dirinfo (*dir_get_info)(DIR *, struct dirent *);
    struct user_settings *global_settings;
    struct system_status *global_status;
    int (*sound_min)(int);
    int (*sound_max)(int);
    void (*sound_set)(int, int);
    int (*audio_status)(void);
    void (*audio_stop)(void);
    void (*audio_pause)(void);
    void (*audio_resume)(void);
    void (*audio_next)(void);
    void (*audio_prev)(void);
    struct mp3entry *(*audio_current_track)(void);
    struct playlist_info *(*playlist_get_current)(void);
    int (*playlist_get_track_info)(struct playlist_info *, int, struct playlist_track_info *);
    int (*playlist_amount)(void);
    int (*playlist_remove_all_tracks)(struct playlist_info *);
    int (*playlist_create)(const char *, const char *);
    int (*playlist_insert_context_create)(struct playlist_info *, struct playlist_insert_context *, int, bool, bool);
    void (*playlist_insert_context_release)(struct playlist_insert_context *);
    int (*playlist_insert_directory)(struct playlist_info *, const char *, int, bool, bool, struct playlist_insert_context *);
    int (*playlist_shuffle)(int, int);
    void (*playlist_start)(int, unsigned long, unsigned long);
    bool (*file_exists)(const char *);
    int (*remove)(const char *);
    int (*atoi)(const char *);
    int (*strncmp)(const char *, const char *, size_t);
    void *(*memcpy)(void *, const void *, size_t);
    void (*reset_poweroff_timer)(void);
    int (*battery_level)(void);
    bool (*charging_state)(void);
    bool (*charger_inserted)(void);
    void (*backlight_on)(void);
    void (*backlight_set_brightness)(int val);
    void (*beep_play)(unsigned int frequency, unsigned int duration, unsigned int amplitude);
};

int plugin_load(const char *path, const void *param);
extern const struct plugin_api *rb;
enum plugin_status plugin_start(const void *param);
#endif
