/* "Acorn Catch": slide left and right to catch falling acorns, dodge the mushrooms. */
#include "woodland.h"

#define MAXOBJ    6
#define GAME_SECS 40
#define FRAME     (HZ / 25)
#define PET_Y     108

struct obj { int x, y16, kind; bool live; };   /* kind: 0 acorn, 1 golden, 2 mushroom */

static int pet_pixels(void)
{
    return 32;
}

static void draw_game(int px, int score, int lives, int secs, int face, const struct obj *o)
{
    gfx_scene(false);
    gfx_panel(2, 2, WG_W - 4, 16, col_cream);
    char b[16];
    rb->snprintf(b, sizeof(b), "Score %d", score);
    gfx_text(8, 6, b, col_brown);
    rb->snprintf(b, sizeof(b), "%d", secs);
    gfx_text_c(70, 6, b, col_orange);
    for (int i = 0; i < lives; i++)
        gfx_icon(IC_HEART, 90 + i * 12, 2);
    for (int i = 0; i < MAXOBJ; i++)
        if (o[i].live)
            gfx_icon(o[i].kind == 0 ? IC_ACORN : o[i].kind == 1 ? IC_COIN : IC_MUSH, o[i].x, o[i].y16 >> 4);
    gfx_rrect(px - 2, PET_Y + pet_pixels() - 3, pet_pixels() + 4, 5, 2, gfx_rgb(0x5aa050));
    gfx_pet(px, PET_Y, pet_pixels(), &sv.look, face, false);
}

int minigame_run(void)
{
    struct obj o[MAXOBJ];
    bool quit = false;
    int px = 48, score = 0, lives = 3, face = FACE_NEUTRAL, face_t = 0, spawn = 10;
    rb->memset(o, 0, sizeof(o));
    /* instructions */
    for (;;) {
        gfx_scene(false);
        gfx_panel(6, 24, WG_W - 12, 100, col_cream);
        gfx_text_c(WG_W / 2, 30, "Acorn Catch", col_orange);
        gfx_icon(IC_ACORN, 14, 46);
        gfx_text(34, 50, "catch  +1", col_brown);
        gfx_icon(IC_COIN, 14, 64);
        gfx_text(34, 68, "golden +3", col_brown);
        gfx_icon(IC_MUSH, 14, 82);
        gfx_text(34, 86, "avoid!", col_brown);
        gfx_text_c(WG_W / 2, 100, "Left/Right: move", col_brown);
        gfx_text_c(WG_W / 2, 111, "OK: stop early", col_brown);
        gfx_text_c(WG_W / 2, 132, "OK to start", col_cream);
        gfx_text_c(WG_W / 2, 144, "Up: back", col_cream);
        gfx_update();
        int k = wg_key(HZ / 5);
        if (k == K_OK)
            break;
        if (k == K_BACK || k == K_UP)
            return 0;
    }
    long start = *rb->current_tick, next = start;
    for (;;) {
        long now = *rb->current_tick;
        int secs = GAME_SECS - (int)((now - start) / HZ);
        if (secs <= 0 || lives <= 0 || quit)
            break;
        int h = wg_held();
        if (h & 1) px -= 4;
        if (h & 2) px += 4;
        px = px < 0 ? 0 : px > WG_W - 32 ? WG_W - 32 : px;
        int speed = 28 + (int)((now - start) * 30 / (GAME_SECS * HZ));      /* 1/16 px per frame */
        if (--spawn <= 0) {
            for (int i = 0; i < MAXOBJ; i++)
                if (!o[i].live) {
                    int r = rb->rand() % 10;
                    o[i].live = true;
                    o[i].kind = r < 6 ? 0 : r < 7 ? 1 : 2;
                    o[i].x = rb->rand() % (WG_W - 16);
                    o[i].y16 = 20 << 4;
                    break;
                }
            spawn = 14 + rb->rand() % 14 - (int)((now - start) * 8 / (GAME_SECS * HZ));
        }
        for (int i = 0; i < MAXOBJ; i++) {
            if (!o[i].live)
                continue;
            o[i].y16 += speed;
            int y = o[i].y16 >> 4;
            if (y + 12 >= PET_Y + 6 && y <= PET_Y + 26 && o[i].x + 12 >= px + 4 && o[i].x + 4 <= px + 28) {
                o[i].live = false;
                if (o[i].kind == 2) {
                    lives--;
                    face = FACE_SAD;
                } else {
                    score += o[i].kind == 1 ? 3 : 1;
                    face = FACE_HAPPY;
                }
                face_t = 8;
            } else if (y > 140) {
                o[i].live = false;
            }
        }
        if (face_t && !--face_t)
            face = FACE_NEUTRAL;
        draw_game(px, score, lives, secs, face, o);
        gfx_update();
        next += FRAME;
        do {
            int kk = wg_key(1);
            if (kk == K_BACK || kk == K_OK)
                quit = true;
        } while (!TIME_AFTER(*rb->current_tick, next));
    }
    draw_game(px, score, lives, 0, lives > 0 ? FACE_HAPPY : FACE_SAD, o);
    wg_message(quit ? "All done!" : lives > 0 ? "Time's up!" : "Oh no!", NULL, HZ * 3 / 2);
    return score;
}
