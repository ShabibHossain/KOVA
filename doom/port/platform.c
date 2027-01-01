/* Doom on bare metal for KOVA: screen, timer, keyboard. */
#include <stdint.h>
#include "doomgeneric.h"
#include "doomkeys.h"
#include "i_system.h"
#include "d_event.h"
#include "d_main.h"
void doom_quit(void);

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline uint64_t tsc(void) { uint64_t v; __asm__ volatile("rdtsc" : "=A"(v)); return v; }

uint32_t wad_size;
static uint64_t last, per_ms;
static uint32_t vms;
static unsigned char held[256];
static struct { volatile uint8_t head, tail, buf[64]; } *kq;

void serial(char c) { while (!(inb(0x3FD) & 0x20)); outb(0x3F8, c); }

static void calibrate(void) {          /* count TSC over 50 ms of PIT channel 2 */
    outb(0x61, (inb(0x61) & ~2) | 1);
    outb(0x43, 0xB0);
    outb(0x42, 59659 & 255);
    outb(0x42, 59659 >> 8);
    uint64_t a = tsc();
    while (!(inb(0x61) & 0x20));
    per_ms = (tsc() - a) / 50;
    last = tsc();
}

void DG_Init(void) {}
void DG_SetWindowTitle(const char *t) { (void)t; }
void DG_DrawFrame(void) {}              /* KOVA draws the frame into its window */
uint32_t DG_GetTicksMs(void) {
    uint32_t d = (uint32_t)((tsc() - last) / per_ms);
    vms += d;
    last += d * per_ms;
    return vms;
}
void DG_SleepMs(uint32_t ms) { uint32_t end = DG_GetTicksMs() + ms; while (DG_GetTicksMs() < end); }

static unsigned char translate(int sc, int ext) {
    switch (sc) {
    case 0x11: return KEY_UPARROW;          /* WASD */
    case 0x1F: return KEY_DOWNARROW;
    case 0x1E: return KEY_STRAFE_L;
    case 0x20: return KEY_STRAFE_R;
    case 0x12: return KEY_USE;              /* E */
    case 0x48: return KEY_UPARROW;
    case 0x50: return KEY_DOWNARROW;
    case 0x4B: return KEY_LEFTARROW;
    case 0x4D: return KEY_RIGHTARROW;
    case 0x1D: return KEY_FIRE;
    case 0x39: return KEY_USE;
    case 0x2A: case 0x36: return ext ? 0 : KEY_RSHIFT;
    case 0x38: return KEY_RALT;
    case 0x01: return KEY_ESCAPE;
    case 0x1C: return KEY_ENTER;
    case 0x0F: return KEY_TAB;
    case 0x0E: return KEY_BACKSPACE;
    case 0x33: return KEY_STRAFE_L;
    case 0x34: return KEY_STRAFE_R;
    case 0x0C: return KEY_MINUS;
    case 0x0D: return KEY_EQUALS;
    case 0x57: return KEY_F11;
    case 0x58: return KEY_F12;
    }
    if (sc >= 0x3B && sc <= 0x44) return KEY_F1 + (sc - 0x3B);
    static const char map[] = "\0\0001234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./";
    return sc < (int)sizeof map - 1 ? map[sc] : 0;
}

int DG_GetKey(int *pressed, unsigned char *key) {
    static int ext;
    while (kq->tail != kq->head) {
        uint8_t b = kq->buf[kq->tail & 63];
        kq->tail++;
        if (b == 0xE0) { ext = 1; continue; }
        unsigned char k = translate(b & 0x7F, ext);
        ext = 0;
        if (!k) continue;
        *pressed = !(b & 0x80);
        *key = k;
        held[k] = *pressed;
        return 1;
    }
    for (int k = 1; k < 256; k++)           /* let go of keys after a pause */
        if (held[k] == 2) { held[k] = 0; *pressed = 0; *key = k; return 1; }
    return 0;
}

static void mouse(int dx, int buttons) {
    static int old;
    if (!dx && buttons == old) return;
    old = buttons;
    event_t e = { 0 };
    e.type = ev_mouse;
    e.data1 = buttons;
    e.data2 = dx * 4;
    D_PostEvent(&e);
}

int dg_entry(int cmd, uint32_t wadlen, void *queue, int dx, int buttons) {
    kq = queue;
    if (cmd == 0) {
        wad_size = wadlen;
        calibrate();
        static char *argv[] = { "doom", "-iwad", "doom1.wad", 0 };
        I_AtExit(doom_quit, false);         /* "Quit game" closes the window */
        doomgeneric_Create(3, argv);
    } else {
        if ((tsc() - last) / per_ms > 100) {    /* the window was hidden: time stood still */
            last = tsc() - 30 * per_ms;
            for (int k = 0; k < 256; k++) if (held[k]) held[k] = 2;
        }
        mouse(dx, buttons);
        doomgeneric_Tick();
    }
    return 0;
}
