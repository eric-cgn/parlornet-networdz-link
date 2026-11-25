/* wire.c: see wire.h. */
#include "wire.h"

static const char types[] = "XDEFAGHRPQIJMKNOBSYZ";
static const int sizes[] = {4, 23, 16, 338, 252, 2, 12, 10, 2, 24, 4, 44, 18, 2, 2, 36, 83, 2, 2, 2};

int wire_size(int type)
{
    int i;
    for (i = 0; types[i]; i++)
        if (types[i] == type)
            return sizes[i];
    return 0;
}

void wire_init(WIRE *w)
{
    w->have = 0;
    w->need = 0;
    w->lost = 0;
}

void wire_feed(WIRE *w, const unsigned char *p, int n, WIRE_FN fn, void *ctx)
{
    while (n > 0 && !w->lost) {
        if (w->need == 0) {
            w->need = wire_size(*p);
            if (w->need == 0) {
                w->lost = 1;
                return;
            }
            w->have = 0;
        }
        if (w->have < WIRE_KEEP)
            w->msg[w->have] = *p;
        w->have++;
        p++;
        n--;
        if (w->have == w->need) {
            if (fn)
                fn(ctx, w->msg[0], w->msg, w->need < WIRE_KEEP ? w->need : WIRE_KEEP);
            w->need = 0;
            w->have = 0;
        }
    }
}

void wire_text(const unsigned char *msg, int len, char *out, int outlen)
{
    int i, k = 0;
    for (i = 2; i < len && i < 2 + WIRE_TEXT && msg[i] && k < outlen - 1; i++)
        out[k++] = (msg[i] >= 32 && msg[i] < 127) ? (char)msg[i] : ' ';
    while (k > 0 && out[k - 1] == ' ')
        k--;
    out[k] = 0;
}

int wire_dotted(const char *s, unsigned char out[4])
{
    int part = 0, digits = 0;
    unsigned v = 0;
    for (;; s++) {
        if (*s >= '0' && *s <= '9') {
            v = v * 10 + (unsigned)(*s - '0');
            if (++digits > 3 || v > 255)
                return 0;
        } else if ((*s == '.' || *s == 0) && digits) {
            if (part > 3)
                return 0;
            out[part++] = (unsigned char)v;
            v = 0;
            digits = 0;
            if (*s == 0)
                return part == 4;
        } else {
            return 0;
        }
    }
}

static char *put_num(char *o, unsigned v)
{
    if (v >= 100)
        *o++ = (char)('0' + v / 100);
    if (v >= 10)
        *o++ = (char)('0' + v / 10 % 10);
    *o++ = (char)('0' + v % 10);
    return o;
}

void wire_format_addr(const unsigned char a[4], char *out)
{
    int i;
    for (i = 0; i < 4; i++) {
        if (i)
            *out++ = '.';
        out = put_num(out, a[i]);
    }
    *out = 0;
}
