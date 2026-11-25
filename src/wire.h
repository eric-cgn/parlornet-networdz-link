/* wire.h: what ParlorNet Link reads of the bytes it passes along. Plain C, no Windows calls, so that
   tests/ can compile it on any machine.

   Networdz 2.0 sends fixed-size messages: a type letter, a seat byte and a body whose size the type gives.
   The Link reads only three of them: D, the player's name, which a copy in Answer Mode sends when it is
   told its seat (X); B, a chat line; and Z, the host has quit. Everything else is passed along unread. */
#ifndef WIRE_H
#define WIRE_H

#define WIRE_KEEP   84          /* bytes of a message kept for the callback: all of D and B */
#define WIRE_TEXT   81          /* B's text field */

typedef void (*WIRE_FN)(void *ctx, int type, const unsigned char *msg, int len);

typedef struct {
    unsigned char msg[WIRE_KEEP];
    int have;                   /* bytes of the current message seen so far */
    int need;                   /* its size; 0 between messages */
    int lost;                   /* a type letter that is not Networdz's: stop reading */
} WIRE;

int wire_size(int type);                    /* a message's size, 0 if the type is not Networdz's */
void wire_init(WIRE *w);
void wire_feed(WIRE *w, const unsigned char *p, int n, WIRE_FN fn, void *ctx);

/* B's text as a C string of printable characters, at most WIRE_TEXT - 1 of them */
void wire_text(const unsigned char *msg, int len, char *out, int outlen);

/* "a.b.c.d" -> the four bytes in network order; 0 if it is not a dotted address */
int wire_dotted(const char *s, unsigned char out[4]);

/* "a.b.c.d" for four bytes; out holds at least 16 */
void wire_format_addr(const unsigned char a[4], char *out);

#endif
