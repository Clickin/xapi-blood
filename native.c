#include <expat.h>
#include <zlib.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <time.h>

// Expat callbacks emit NUL-delimited events. XML cannot contain NUL.
typedef struct {
    XML_Parser parser;
    char *out;
    size_t used, cap;
    int depth;
} Events;

static void append(Events *e, const char *s, size_t n) {
    if (n > e->cap - e->used) {
        XML_StopParser(e->parser, XML_FALSE);
        return;
    }
    memcpy(e->out + e->used, s, n);
    e->used += n;
}
static void token(Events *e, const char *s) { append(e, s, strlen(s)+1); }
static void start(void *ctx, const char *name, const char **attrs) {
    Events *e = ctx;
    if (++e->depth > 128) { XML_StopParser(e->parser, XML_FALSE); return; }
    const char *local = strrchr(name, '|');
    token(e, local ? local+1 : name);
    for (; *attrs; ++attrs) token(e, *attrs);
    token(e, "");
}
static void end(void *ctx, const char *name) {
    Events *e = ctx;
    --e->depth;
    token(e, "/");
}
static void chars(void *ctx, const char *s, int n) {
    token(ctx, "#");
    append(ctx, s, n);
    token(ctx, "");
}
static void reject(void *ctx, const char *name, const char *sys, const char *pub, int internal) {
    XML_StopParser(((Events *)ctx)->parser, XML_FALSE);
}
size_t xb_xml(const char *src, size_t n, char *out, size_t cap) {
    Events e = {XML_ParserCreateNS("UTF-8", '|'), out, 0, cap, 0};
    if (!e.parser || n > 10485760) {
        XML_ParserFree(e.parser);
        return 0;
    }
    XML_SetUserData(e.parser, &e);
    XML_SetElementHandler(e.parser, start, end);
    XML_SetCharacterDataHandler(e.parser, chars);
    XML_SetStartDoctypeDeclHandler(e.parser, reject);
    int ok = XML_Parse(e.parser, src, (int)n, 1);
    XML_ParserFree(e.parser);
    return ok ? e.used : 0;
}
size_t xb_zlib(const unsigned char *src, size_t n, unsigned char *dst, size_t cap, int mode) {
    uLongf len = cap;
    int status = mode < 0 ? uncompress(dst, &len, src, n) : compress2(dst, &len, src, n, mode);
    return status == Z_OK ? len : 0;
}
int64_t xb_epoch(int y, int m, int d) {
    if (y < INT_MIN + 1900 || m == INT_MIN) return -1;
    struct tm t = {.tm_year=y-1900, .tm_mon=m-1, .tm_mday=d};
    return timegm(&t);
}
size_t xb_calendar(int64_t seconds, char *out, size_t cap) {
    time_t time = seconds;
    struct tm t;
    if (!gmtime_r(&time, &t)) return 0;
    return strftime(out, cap, "%Y%m%d%H%M%S", &t);
}
