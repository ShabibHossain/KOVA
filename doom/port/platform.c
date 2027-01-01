/* Doom on bare metal for KOVA: screen, timer, keyboard. */
#include <stdint.h>
#include "doomgeneric.h"
#include "doomkeys.h"
#include "i_system.h"

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline uint64_t tsc(void) { uint64_t v; __asm__ volatile("rdtsc" : "=A"(v)); return v; }

#define SW 1360
#define SH 680
#define OW 906              /* 4:3 at full height */
static uint32_t *lfb;
uint32_t wad_size;
static uint64_t start, per_ms;

void serial(char c) { while (!(inb(0x3FD) & 0x20)); outb(0x3F8, c); }

void reboot(void) {
    while (inb(0x64) & 2);
    outb(0x64, 0xFE);
    for (;;) __asm__("hlt");
}

static void calibrate(void) {          /* count TSC over 50 ms of PIT channel 2 */
    outb(0x61, (inb(0x61) & ~2) | 1);
    outb(0x43, 0xB0);
    outb(0x42, 59659 & 255);
    outb(0x42, 59659 >> 8);
    uint64_t a = tsc();
    while (!(inb(0x61) & 0x20));
    per_ms = (tsc() - a) / 50;
    start = tsc();
}

void DG_Init(void) {}
void DG_SetWindowTitle(const char *t) { (void)t; }
uint32_t DG_GetTicksMs(void) { return (uint32_t)((tsc() - start) / per_ms); }
void DG_SleepMs(uint32_t ms) { uint32_t end = DG_GetTicksMs() + ms; while (DG_GetTicksMs() < end); }

void DG_DrawFrame(void) {
    static uint32_t line[OW];
    static uint16_t xmap[OW];
    static int ready;
    if (!ready) { for (int x = 0; x < OW; x++) xmap[x] = x * 320 / OW; ready = 1; }
    int last = -1;
    for (int y = 0; y < SH; y++) {
        int sy = y * 200 / SH;
        if (sy != last) {
            const uint32_t *src = DG_ScreenBuffer + sy * 320;
            for (int x = 0; x < OW; x++) line[x] = src[xmap[x]];
            last = sy;
        }
        uint32_t *dst = lfb + y * SW + (SW - OW) / 2, *s = line;
        int n = OW;
        __asm__ volatile("rep movsl" : "+D"(dst), "+S"(s), "+c"(n) : : "memory");
    }
}

static unsigned char translate(int sc, int ext) {
    switch (sc) {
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
    uint8_t st;
    while ((st = inb(0x64)) & 1) {
        uint8_t b = inb(0x60);
        if (st & 0x20) continue;                /* mouse */
        if (b == 0xE0) { ext = 1; continue; }
        unsigned char k = translate(b & 0x7F, ext);
        ext = 0;
        if (!k) continue;
        *pressed = !(b & 0x80);
        *key = k;
        return 1;
    }
    return 0;
}

void kmain(uint32_t *fb, uint32_t wadlen) {
    lfb = fb;
    wad_size = wadlen;
    for (int i = 0; i < SW * SH; i++) lfb[i] = 0;
    calibrate();
    while (inb(0x64) & 1) inb(0x60);            /* drop the Enter that started us */
    static char *argv[] = { "doom", "-iwad", "doom1.wad", 0 };
    I_AtExit(reboot, false);            /* "Quit game" goes back to KOVA */
    doomgeneric_Create(3, argv);
    for (;;) doomgeneric_Tick();
}
