/* Host stand-in for Rockbox's plugin.h: the few calls the Woodland arcade plugins use. */
#ifndef HOST_PLUGIN_H
#define HOST_PLUGIN_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>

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
#define BUTTON_NONE 0
#define BUTTON_UP 0x01
#define BUTTON_DOWN 0x02
#define BUTTON_LEFT 0x04
#define BUTTON_RIGHT 0x08
#define BUTTON_SELECT 0x10
#define BUTTON_REL 0x08000000
#define BUTTON_REPEAT 0x04000000

enum plugin_status { PLUGIN_OK = 0, PLUGIN_USB_CONNECTED = 1 };
struct frame_buffer_t { fb_data *fb_ptr; long stride; };
struct viewport { struct frame_buffer_t *buffer; };
struct screen { struct viewport **current_viewport; };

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
    void (*button_clear_queue)(void);
    long (*default_event_handler)(long ev);
    unsigned (*sleep)(unsigned ticks);
    volatile long *current_tick;
    int (*mkdir)(const char *p);
    int (*open)(const char *p, int fl, ...);
    int (*close)(int fd);
    ssize_t (*read)(int fd, void *b, size_t n);
    ssize_t (*write)(int fd, const void *b, size_t n);
    void *(*memset)(void *, int, size_t);
    void *(*memcpy)(void *, const void *, size_t);
    size_t (*strlen)(const char *);
    int (*snprintf)(char *, size_t, const char *, ...);
    void (*srand)(unsigned);
    int (*rand)(void);
};
extern const struct plugin_api *rb;
enum plugin_status plugin_start(const void *param);
#endif
