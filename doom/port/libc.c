/* The little bit of libc that Doom needs. Files live in memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>

void serial(char c);
void doom_quit(void);
extern uint32_t wad_size;

static int err;
int *__errno_location(void) { return &err; }

/* memory */
static uint8_t *brk_ = (uint8_t *)0x2800000;
void *malloc(size_t n) {
    uint8_t *p = brk_;
    size_t need = (n + 16 + 15) & ~15u;
    if (p + need > (uint8_t *)0x7000000) return 0;
    brk_ += need;
    *(size_t *)p = n;
    return p + 16;
}
void free(void *p) { (void)p; }
void *calloc(size_t a, size_t b) { void *p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }
void *realloc(void *p, size_t n) {
    void *q = malloc(n);
    if (p && q) { size_t old = *(size_t *)((uint8_t *)p - 16); memcpy(q, p, old < n ? old : n); }
    return q;
}
void *memcpy(void *d, const void *s, size_t n) { void *r = d; __asm__ volatile("rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); return r; }
void *memset(void *d, int c, size_t n) { void *r = d; __asm__ volatile("rep stosb" : "+D"(d), "+c"(n) : "a"(c) : "memory"); return r; }
void *memmove(void *d, const void *s, size_t n) {
    unsigned char *a = d; const unsigned char *b = s;
    if (a < b) return memcpy(d, s, n);
    while (n--) a[n] = b[n];
    return d;
}
int memcmp(const void *x, const void *y, size_t n) {
    const unsigned char *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}

/* strings */
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return p - s; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)); return r; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n) { char *p = d + strlen(d); while (n-- && *s) *p++ = *s++; *p = 0; return d; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b || !*a) return (unsigned char)*a - (unsigned char)*b; } return 0; }
int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
int isalnum(int c) { return isalpha(c) || isdigit(c); }
int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int isprint(int c) { return c >= 32 && c < 127; }
int strcasecmp(const char *a, const char *b) { while (*a && tolower(*a) == tolower(*b)) a++, b++; return tolower((unsigned char)*a) - tolower((unsigned char)*b); }
int strncasecmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { int d = tolower((unsigned char)*a) - tolower((unsigned char)*b); if (d || !*a) return d; } return 0; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }
char *strrchr(const char *s, int c) { const char *r = 0; do if (*s == (char)c) r = s; while (*s++); return (char *)r; }
char *strstr(const char *h, const char *n) { size_t l = strlen(n); if (!l) return (char *)h; for (; *h; h++) if (!strncmp(h, n, l)) return (char *)h; return 0; }
char *strdup(const char *s) { char *p = malloc(strlen(s) + 1); return p ? strcpy(p, s) : 0; }
int abs(int x) { return x < 0 ? -x : x; }
long strtol(const char *s, char **end, int base) {
    while (isspace(*s)) s++;
    int neg = *s == '-';
    if (*s == '-' || *s == '+') s++;
    if ((!base || base == 16) && s[0] == '0' && (s[1] | 32) == 'x') s += 2, base = 16;
    else if (!base) base = *s == '0' ? 8 : 10;
    long v = 0;
    for (;; s++) {
        int d = isdigit(*s) ? *s - '0' : isalpha(*s) ? (*s | 32) - 'a' + 10 : 99;
        if (d >= base) break;
        v = v * base + d;
    }
    if (end) *end = (char *)s;
    return neg ? -v : v;
}
int atoi(const char *s) { return strtol(s, 0, 10); }
double atof(const char *s) {
    double v = 0, f = 1; int neg = *s == '-';
    if (neg) s++;
    while (isdigit(*s)) v = v * 10 + *s++ - '0';
    if (*s == '.') while (isdigit(*++s)) v += (*s - '0') * (f /= 10);
    return neg ? -v : v;
}

/* printf */
int vsnprintf(char *out, size_t cap, const char *f, va_list ap) {
    size_t n = 0;
#define PUT(c) do { if (n + 1 < cap) out[n] = (c); n++; } while (0)
    for (; *f; f++) {
        if (*f != '%') { PUT(*f); continue; }
        int left = 0, zero = 0, width = 0, prec = -1;
        for (f++; *f == '-' || *f == '0'; f++) if (*f == '-') left = 1; else zero = 1;
        if (*f == '*') width = va_arg(ap, int), f++;
        while (isdigit(*f)) width = width * 10 + *f++ - '0';
        if (*f == '.') { prec = 0; f++; if (*f == '*') prec = va_arg(ap, int), f++; while (isdigit(*f)) prec = prec * 10 + *f++ - '0'; }
        while (*f == 'l' || *f == 'h' || *f == 'z') f++;
        char tmp[40], *s = tmp; int len = 0, neg = 0;
        if (*f == 's') { s = va_arg(ap, char *); if (!s) s = "(null)"; while (s[len] && (prec < 0 || len < prec)) len++; zero = 0; }
        else if (*f == 'c') tmp[0] = va_arg(ap, int), len = 1;
        else if (*f == '%') tmp[0] = '%', len = 1;
        else {
            unsigned v = va_arg(ap, unsigned), base = (*f == 'x' || *f == 'X' || *f == 'p') ? 16 : *f == 'o' ? 8 : 10;
            if ((*f == 'd' || *f == 'i') && (int)v < 0) neg = 1, v = -v;
            char *e = tmp + sizeof tmp; s = e;
            do *--s = (*f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v % base], v /= base; while (v);
            while (e - s < prec) *--s = '0';
            len = e - s;
            if (prec >= 0) zero = 0;
        }
        int pad = width - len - neg;
        if (!left && !zero) while (pad-- > 0) PUT(' ');
        if (neg) PUT('-');
        if (!left && zero) while (pad-- > 0) PUT('0');
        for (int i = 0; i < len; i++) PUT(s[i]);
        while (pad-- > 0) PUT(' ');
    }
    if (cap) out[n < cap ? n : cap - 1] = 0;
    return n;
}
int snprintf(char *o, size_t c, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, c, f, a); va_end(a); return r; }
int sprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, 0x10000, f, a); va_end(a); return r; }
static void say(const char *s) { while (*s) serial(*s++); }
static int vsay(const char *f, va_list a) { char b[512]; int r = vsnprintf(b, sizeof b, f, a); say(b); return r; }
int printf(const char *f, ...) { va_list a; va_start(a, f); int r = vsay(f, a); va_end(a); return r; }
int puts(const char *s) { say(s); serial('\n'); return 0; }
int putchar(int c) { serial(c); return c; }
int sscanf(const char *s, const char *f, ...) {    /* one number is all Doom asks for */
    va_list a; va_start(a, f);
    while (isspace(*f)) f++;
    while (isspace(*s)) s++;
    int base = strchr(f, 'x') ? 16 : strchr(f, 'o') ? 8 : strchr(f, 'i') ? 0 : 10;
    char *end; long v = strtol(s, &end, base);
    if (end != s) *va_arg(a, int *) = v;
    va_end(a);
    return end != s;
}

/* files */
typedef struct { char name[64]; uint8_t *data; size_t len, cap; } Node;
typedef struct { Node *n; size_t pos; } Handle;
static Node nodes[32] = { { "doom1.wad", (uint8_t *)0x2000000, 0, 0 } };
static Node *lookup(const char *p) {
    for (int i = 0; i < 32; i++) if (nodes[i].name[0] && !strcasecmp(nodes[i].name, p)) return &nodes[i];
    return 0;
}
FILE *fopen(const char *p, const char *mode) {
    nodes[0].len = wad_size;
    if (p[0] == '.' && p[1] == '/') p += 2;
    Node *n = lookup(p);
    if (mode[0] == 'w') {
        for (int i = 1; !n && i < 32; i++) if (!nodes[i].name[0]) n = &nodes[i], strncpy(n->name, p, 63);
        if (!n || n == nodes) return 0;
        n->len = 0;
    }
    if (!n) { err = ENOENT; return 0; }
    Handle *h = malloc(sizeof *h);
    h->n = n;
    h->pos = mode[0] == 'a' ? n->len : 0;
    return (FILE *)h;
}
int fclose(FILE *f) { (void)f; return 0; }
size_t fread(void *d, size_t sz, size_t cnt, FILE *f) {
    Handle *h = (Handle *)f;
    size_t want = sz * cnt, have = h->pos < h->n->len ? h->n->len - h->pos : 0;
    if (want > have) want = have;
    memcpy(d, h->n->data + h->pos, want);
    h->pos += want;
    return sz ? want / sz : 0;
}
size_t fwrite(const void *s, size_t sz, size_t cnt, FILE *f) {
    if (f == stdout || f == stderr) { for (size_t i = 0; i < sz * cnt; i++) serial(((const char *)s)[i]); return cnt; }
    Handle *h = (Handle *)f; Node *n = h->n;
    size_t end = h->pos + sz * cnt;
    if (end > n->cap) {
        size_t cap = end * 2 + 4096; uint8_t *d = malloc(cap);
        if (!d) return 0;
        if (n->len) memcpy(d, n->data, n->len);
        n->data = d, n->cap = cap;
    }
    memcpy(n->data + h->pos, s, sz * cnt);
    h->pos = end;
    if (end > n->len) n->len = end;
    return cnt;
}
int fseek(FILE *f, long off, int from) {
    Handle *h = (Handle *)f;
    h->pos = off + (from == SEEK_CUR ? (long)h->pos : from == SEEK_END ? (long)h->n->len : 0);
    return 0;
}
long ftell(FILE *f) { return ((Handle *)f)->pos; }
int fflush(FILE *f) { (void)f; return 0; }
FILE *stdout = (FILE *)1, *stderr = (FILE *)2;
int vfprintf(FILE *f, const char *fmt, va_list a) {
    char b[512]; int r = vsnprintf(b, sizeof b, fmt, a);
    if (f == stdout || f == stderr) say(b); else fwrite(b, 1, strlen(b), f);
    return r;
}
int fprintf(FILE *f, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = vfprintf(f, fmt, a); va_end(a); return r; }
int fputs(const char *s, FILE *f) { fwrite(s, 1, strlen(s), f); return 0; }
int putc(int c, FILE *f) { unsigned char b = c; fwrite(&b, 1, 1, f); return c; }
double strtod(const char *s, char **end) { while (isspace(*s)) s++; if (end) { char *e = (char *)s; while (*e == '-' || *e == '.' || isdigit(*e)) e++; *end = e; } return atof(s); }
double fabs(double x) { return x < 0 ? -x : x; }
int fputc(int c, FILE *f) { unsigned char b = c; fwrite(&b, 1, 1, f); return c; }
int remove(const char *p) { Node *n = lookup(p); if (n && n != nodes) n->name[0] = 0; return 0; }
int rename(const char *a, const char *b) { Node *n = lookup(a); if (!n) return -1; remove(b); strncpy(n->name, b, 63); return 0; }
int mkdir(const char *p, mode_t m) { (void)p; (void)m; return 0; }
int system(const char *c) { (void)c; return -1; }
void exit(int c) { (void)c; doom_quit(); for (;;); }
