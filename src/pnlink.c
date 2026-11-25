/* ParlorNet Link: connects Networdz 2.0 to a ParlorNet parlor.

   Networdz plays over the Internet peer to peer: one copy is the host and connects out to each of the
   others, which wait in Answer Mode. On a parlor the parlor is the host, and a parlor never connects
   in to a player's PC. ParlorNet Link sits beside Networdz on the player's PC and makes both
   connections itself: it connects to the copy waiting in Answer Mode on this PC, then to the parlor's
   Networdz port, and passes the bytes along both ways. To the parlor it looks like a copy of Networdz
   that dialed out.

   A copy in Answer Mode keeps listening after it has taken its one connection, but takes no other,
   and once its host has gone it takes none at all until its player chooses Disconnect and Connect
   in its Communicate box. A connection that succeeds is therefore not proof that Networdz is
   answering. So before calling the parlor the Link tells the copy a seat (X) and waits for the
   name it gives back (D); the parlor tells it its real seat a moment later, as a host does at the
   start of a game.

   Windows 3.1 and later, any Winsock 1.1 stack: WINSOCK.DLL is loaded when the player first
   chooses Connect, its functions are taken by their standard ordinals, every socket is
   non-blocking through WSAAsyncSelect, and names are looked up with WSAAsyncGetHostByName, so
   the Link never stops Windows while it waits. Networdz is reached at 127.0.0.1, or, on a stack
   without loopback, at the PC's own address, or at the address PNLINK.INI names. */
#include <windows.h>
#include <winsock.h>
#include "pnlink.h"
#include "version.h"
#include "wire.h"

#define APPNAME     "ParlorNet Link"
#define CLASSNAME   "PNLink"
#define INIFILE     "PNLINK.INI"
#define SECTION     "ParlorNet Link"
#define DEF_PARLOR  "parlornet.org"
#define DEF_PORT    6516
#define NW_DEF_PORT 22          /* Networdz's port when NETWORDZ.INI names none */
#ifndef PNL_LOOPBACK
#define PNL_LOOPBACK 127, 0, 0, 1   /* a test build may name one that never answers, to try the fallback */
#endif
#define HELLO_SEAT  3           /* the seat the Link's own X tells Networdz; the parlor uses another */

#define OUTSZ       2048        /* bytes waiting to go to each side */
#define RETRY_SECS  3           /* between tries to reach Networdz */
#define TRY_SECS    6           /* for one try to reach Networdz at one address */
#define HELLO_SECS  120         /* for Networdz's name, then try again */
#define CALL_SECS   45          /* to look up and reach the parlor */
#define CALL_TRIES  4
#define CALL_WAIT   10          /* between calls to the parlor */
#define DRAIN_SECS  5           /* to pass on what one side sent before it closed */
#define REASON_MS   4000L       /* a chat line this close before the parlor closes is its reason */

#define WM_SELFHOST (WM_USER + 0x100)
#define WM_PARLORHOST (WM_USER + 0x101)
#define WM_SOCKBASE (WM_USER + 0x200)
#define SOCKMSGS    32          /* each new socket gets the next of these messages */
#define TIMER_ID    1

/* ---- Winsock, by the ordinals of the Windows Sockets 1.1 specification ---------------------------- */

typedef int (FAR PASCAL *F_WSAStartup)(WORD, LPWSADATA);
typedef int (FAR PASCAL *F_WSACleanup)(void);
typedef int (FAR PASCAL *F_WSAGetLastError)(void);
typedef SOCKET (FAR PASCAL *F_socket)(int, int, int);
typedef int (FAR PASCAL *F_connect)(SOCKET, const struct sockaddr FAR *, int);
typedef int (FAR PASCAL *F_recv)(SOCKET, char FAR *, int, int);
typedef int (FAR PASCAL *F_send)(SOCKET, const char FAR *, int, int);
typedef int (FAR PASCAL *F_closesocket)(SOCKET);
typedef int (FAR PASCAL *F_WSAAsyncSelect)(SOCKET, HWND, u_int, long);
typedef HANDLE (FAR PASCAL *F_WSAAsyncGetHostByName)(HWND, u_int, const char FAR *, char FAR *, int);
typedef int (FAR PASCAL *F_WSACancelAsyncRequest)(HANDLE);
typedef int (FAR PASCAL *F_gethostname)(char FAR *, int);

static struct {
    F_WSAStartup WSAStartup;
    F_WSACleanup WSACleanup;
    F_WSAGetLastError WSAGetLastError;
    F_socket socket;
    F_connect connect;
    F_recv recv;
    F_send send;
    F_closesocket closesocket;
    F_WSAAsyncSelect WSAAsyncSelect;
    F_WSAAsyncGetHostByName WSAAsyncGetHostByName;
    F_WSACancelAsyncRequest WSACancelAsyncRequest;
    F_gethostname gethostname;
} ws;

static const WORD ordinals[] = {115, 116, 111, 23, 4, 16, 19, 3, 101, 103, 108, 57};

static HINSTANCE hWinsock;
static BOOL started;
static char stack[WSADESCRIPTION_LEN + 1];

/* ---- state ----------------------------------------------------------------------------------------- */

enum { S_IDLE, S_WAIT, S_HELLO, S_CALL, S_RELAY };

typedef struct {
    SOCKET s;
    UINT msg;                   /* the message its notices come with */
    BOOL up;                    /* connected */
    BOOL gone;                  /* Winsock said it closed (FD_CLOSE) */
    BOOL eof;                   /* ... and everything it sent before has been read */
    BOOL stalled;               /* it has more for the other side, which has no room yet */
    int len;
    char out[OUTSZ];            /* waiting to go to it */
} END;

static HINSTANCE hInst;
static HWND hMain;
static int state = S_IDLE;
static END nw, pa;              /* Networdz, the parlor */
static UINT msgGen;
static DWORD due;               /* when the present step gives up, by GetTickCount; 0: no limit */
static DWORD retryAt;           /* S_WAIT: the next try; S_CALL: the next call */
static int closing;             /* 0, or 1 if Networdz closed, 2 if the parlor closed: passing on the rest */
static BOOL ended;              /* a session has ended: Networdz must be told to answer again */

static char parlor[128];
static UINT port, nwPort;
static unsigned char targets[3][4];  /* Networdz's addresses to try: loopback, this PC's, or PNLINK.INI's */
static int nTargets, tryAt, prefer, tried;
static BOOL fixedTarget;

static HANDLE selfReq, parlorReq;
static char selfBuf[MAXGETHOSTSTRUCT], parlorBuf[MAXGETHOSTSTRUCT];
static unsigned char parlorAddr[4];
static BOOL haveParlorAddr;
static int calls;

static WIRE helloWire, paWire;
static BOOL helloSeen, helloName, helloHint;
static WIRE nwWire;
static BOOL nwQuit;             /* Networdz said it quits (Z): the close is its, whichever side Winsock reports first */
static char reason[WIRE_TEXT];
static DWORD reasonAt;
static BOOL quitSeen;

static char logPath[128];
static BOOL trace;

/* ---- small things ---------------------------------------------------------------------------------- */

/* the Link has no C library: these copy, clear and compare bytes (copy goes forward, so it also moves bytes
   down within a buffer) */
static void copy_bytes(void FAR *to, const void FAR *from, UINT n)
{
    char FAR *d = (char FAR *)to;
    const char FAR *s = (const char FAR *)from;
    while (n--)
        *d++ = *s++;
}

static void zero_bytes(void FAR *to, UINT n)
{
    char FAR *d = (char FAR *)to;
    while (n--)
        *d++ = 0;
}

static BOOL same_bytes(const void FAR *a, const void FAR *b, UINT n)
{
    const char FAR *x = (const char FAR *)a, FAR *y = (const char FAR *)b;
    while (n--)
        if (*x++ != *y++)
            return FALSE;
    return TRUE;
}

static HFILE log_open(void)
{
    HFILE f;
    if (!logPath[0])
        return HFILE_ERROR;
    f = _lopen(logPath, OF_WRITE | OF_SHARE_DENY_NONE);
    if (f == HFILE_ERROR)
        f = _lcreat(logPath, 0);
    if (f != HFILE_ERROR)
        _llseek(f, 0L, 2);
    return f;
}

/* a line in the log PNLINK.INI names (Log=), if it names one */
static void log_line(LPSTR fmt, ...)
{
    char line[200];
    int n;
    HFILE f = log_open();
    if (f == HFILE_ERROR)
        return;
    n = wsprintf(line, "%lu ", GetTickCount());
    n += wvsprintf(line + n, fmt, (LPSTR)(&fmt + 1));
    line[n++] = '\r';
    line[n++] = '\n';
    _lwrite(f, line, n);
    _lclose(f);
}

/* with Trace=1 as well, the bytes passed along, in hex: N>P from Networdz to the parlor, P>N back */
static void log_bytes(LPSTR tag, const char FAR *p, int n)
{
    static const char hex[] = "0123456789abcdef";
    char line[136];
    int k, i = 0;
    HFILE f;
    if (!trace || (f = log_open()) == HFILE_ERROR)
        return;
    k = wsprintf(line, "%lu %s ", GetTickCount(), tag);
    _lwrite(f, line, k);
    while (i < n) {
        for (k = 0; k < 128 && i < n; i++) {
            line[k++] = hex[(p[i] >> 4) & 15];
            line[k++] = hex[p[i] & 15];
        }
        _lwrite(f, line, k);
    }
    _lwrite(f, "\r\n", 2);
    _lclose(f);
}

static void set_status(LPSTR l1, LPSTR l2)
{
    if (l1)
        SetDlgItemText(hMain, IDC_STATUS1, l1);
    if (l2)
        SetDlgItemText(hMain, IDC_STATUS2, l2);
}

static void set_title(LPSTR what)
{
    char t[64];
    if (what) {
        wsprintf(t, "%s - %s", (LPSTR)APPNAME, what);
        SetWindowText(hMain, t);
    } else {
        SetWindowText(hMain, APPNAME);
    }
}

static void controls(void)
{
    BOOL idle = state == S_IDLE;
    EnableWindow(GetDlgItem(hMain, IDC_HOST), idle);
    EnableWindow(GetDlgItem(hMain, IDC_PORT), idle);
    EnableWindow(GetDlgItem(hMain, IDC_NWPORT), idle);
    EnableWindow(GetDlgItem(hMain, IDC_CONNECT), idle);
    EnableWindow(GetDlgItem(hMain, IDC_DISCONNECT), !idle);
    SendMessage(hMain, DM_SETDEFID, idle ? IDC_CONNECT : IDC_DISCONNECT, 0L);
}

static u_short swap16(UINT v)
{
    return (u_short)(((v & 0xFF) << 8) | ((v >> 8) & 0xFF));
}

static int last_error(void)
{
    return ws.WSAGetLastError();
}

static void err_text(int err, LPSTR out)
{
    switch (err) {
    case WSAECONNREFUSED: lstrcpy(out, "refused the connection"); break;
    case WSAETIMEDOUT: lstrcpy(out, "did not answer"); break;
    case WSAENETUNREACH:
    case WSAEHOSTUNREACH: lstrcpy(out, "cannot be reached from this PC"); break;
    case WSAENETDOWN: lstrcpy(out, "cannot be reached: the network is down"); break;
    case WSAECONNRESET:
    case WSAECONNABORTED: lstrcpy(out, "broke off the connection"); break;
    default: wsprintf(out, "gave Windows Sockets error %d", err); break;
    }
}

static BOOL is_loopback(const unsigned char *a)
{
    return a[0] == 127;
}

/* ---- sockets --------------------------------------------------------------------------------------- */

static void end_reset(END *e)
{
    e->s = INVALID_SOCKET;
    e->up = FALSE;
    e->gone = FALSE;
    e->eof = FALSE;
    e->stalled = FALSE;
    e->len = 0;
}

static void end_close(END *e)
{
    if (e->s != INVALID_SOCKET) {
        ws.WSAAsyncSelect(e->s, hMain, 0, 0L);
        ws.closesocket(e->s);
    }
    end_reset(e);
}

/* a socket for e, its notices coming with a message no earlier socket had lately; 0 if none */
static BOOL end_open(END *e)
{
    e->s = ws.socket(AF_INET, SOCK_STREAM, 0);
    if (e->s == INVALID_SOCKET)
        return FALSE;
    e->msg = WM_SOCKBASE + (msgGen++ % SOCKMSGS);
    if (ws.WSAAsyncSelect(e->s, hMain, e->msg, (long)(FD_CONNECT | FD_READ | FD_WRITE | FD_CLOSE)) != 0) {
        end_close(e);
        return FALSE;
    }
    return TRUE;
}

/* connect e to addr:port; 0 started, else the error */
static int end_connect(END *e, const unsigned char *addr, UINT p)
{
    struct sockaddr_in sa;
    int err;
    zero_bytes(&sa, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = swap16(p);
    copy_bytes(&sa.sin_addr, addr, 4);
    if (!end_open(e))
        return last_error();
    if (ws.connect(e->s, (struct sockaddr FAR *)&sa, sizeof sa) == 0) {
        /* at once, as some stacks connect to the PC itself: carry on as if Winsock had said so */
        PostMessage(hMain, e->msg, e->s, MAKELONG(FD_CONNECT, 0));
        return 0;
    }
    err = last_error();
    if (err == WSAEWOULDBLOCK || err == WSAEINPROGRESS)
        return 0;
    end_close(e);
    return err;
}

/* ---- Networdz: reaching it and hearing it answer -------------------------------------------------- */

static void wait_for_networdz(void);
static void call_parlor(void);
static void session_end(LPSTR why);
static int relay_read(END *from, END *to);
static DWORD helloAt;

/* what the player does next while the Link waits: a copy not listening yet needs Answer Mode and Connect; a
   copy that took the connection but has not answered has a message open, or an old connection it is still
   keeping (its Communicate box then shows Disconnect) */
static void hint_waiting(void)
{
    if (state == S_HELLO)
        set_status(NULL, "Close any Networdz message. If Networdz shows Disconnect, choose it, then Connect.");
    else
        set_status(NULL, "In Networdz, choose Options, Communicate, Answer Mode, Connect.");
}

static void try_networdz(void)
{
    int err;
    char a[16];
    if (tried >= nTargets) {    /* every address tried: wait, then start again */
        tried = 0;
        tryAt = prefer;
        retryAt = GetTickCount() + RETRY_SECS * 1000L;
        due = 0;
        return;
    }
    retryAt = 0;
    wire_format_addr(targets[tryAt], a);
    err = end_connect(&nw, targets[tryAt], nwPort);
    log_line("networdz: try %s:%u -> %d", (LPSTR)a, nwPort, err);
    if (err) {
        tried++;
        tryAt = (tryAt + 1) % nTargets;
        try_networdz();
        return;
    }
    due = GetTickCount() + TRY_SECS * 1000L;
}

static void wait_for_networdz(void)
{
    state = S_WAIT;
    tried = 0;
    tryAt = prefer;
    retryAt = GetTickCount() + 500;
    due = 0;
    set_title("Waiting");
    if (!ended)
        set_status("Waiting for Networdz.", NULL);
    hint_waiting();
    controls();
}

/* Networdz took the connection, or something on its port did: tell it a seat and wait for its name */
static void networdz_up(void)
{
    static const char x[4] = {'X', HELLO_SEAT, 'C', HELLO_SEAT};
    prefer = tryAt;
    state = S_HELLO;
    wire_init(&helloWire);
    helloSeen = FALSE;
    helloName = FALSE;
    helloHint = FALSE;
    copy_bytes(nw.out, x, 4);
    nw.len = 4;
    helloAt = GetTickCount();
    due = helloAt + HELLO_SECS * 1000L;
    log_line("networdz: connected, asking its name");
}

/* the try failed, or the connection it made: wasUp if it had connected */
static void networdz_failed(int err, BOOL wasUp)
{
    end_close(&nw);
    state = S_WAIT;
    log_line("networdz: failed %d%s", err, (LPSTR)(wasUp ? " after connecting" : ""));
    hint_waiting();
    if (err == WSAECONNREFUSED || wasUp) {
        /* this address reaches the PC; Networdz is not answering on the port yet */
        prefer = tryAt;
        tried = nTargets;
    } else {
        tried++;
        tryAt = (tryAt + 1) % nTargets;
    }
    try_networdz();
}

static void on_hello(void *ctx, int type, const unsigned char *msg, int len)
{
    (void)ctx; (void)msg; (void)len;
    if (type == 'D')
        helloName = TRUE;
}

static void hello_read(void)
{
    char b[128];
    int n = ws.recv(nw.s, b, sizeof b, 0);
    if (n == SOCKET_ERROR) {
        int err = last_error();
        if (err != WSAEWOULDBLOCK)
            networdz_failed(err, TRUE);
        return;
    }
    if (n == 0) {
        networdz_failed(0, TRUE);
        return;
    }
    helloSeen = TRUE;
    wire_feed(&helloWire, (unsigned char *)b, n, on_hello, NULL);
    if (helloName) {
        log_line("networdz: answered");
        ended = FALSE;
        wire_init(&nwWire);
        nwQuit = FALSE;
        calls = 0;
        call_parlor();
    }
}

/* ---- the parlor ------------------------------------------------------------------------------------ */

static void on_networdz_msg(void *ctx, int type, const unsigned char *msg, int len)
{
    (void)ctx; (void)msg; (void)len;
    if (type == 'Z')
        nwQuit = TRUE;
}

static void on_parlor_msg(void *ctx, int type, const unsigned char *msg, int len)
{
    (void)ctx;
    if (type == 'B') {
        wire_text(msg, len, reason, sizeof reason);
        reasonAt = GetTickCount();
    } else if (type == 'Z') {
        quitSeen = TRUE;
    }
}

static void parlor_failed(int err);

static void parlor_connect(void)
{
    int err = end_connect(&pa, parlorAddr, port);
    char a[16];
    wire_format_addr(parlorAddr, a);
    log_line("parlor: connect %s:%u -> %d", (LPSTR)a, port, err);
    if (err)
        parlor_failed(err);
}

static void call_parlor(void)
{
    char t[160];
    state = S_CALL;
    calls++;
    retryAt = 0;
    due = GetTickCount() + CALL_SECS * 1000L;
    wsprintf(t, "Networdz answered. Connecting to the parlor %s...", (LPSTR)parlor);
    set_status(t, "");
    set_title("Connecting");
    if (wire_dotted(parlor, parlorAddr)) {
        haveParlorAddr = TRUE;
        parlor_connect();
        return;
    }
    haveParlorAddr = FALSE;
    parlorReq = ws.WSAAsyncGetHostByName(hMain, WM_PARLORHOST, parlor, parlorBuf, sizeof parlorBuf);
    if (!parlorReq) {
        wsprintf(t, "Cannot look up the parlor %s.", (LPSTR)parlor);
        session_end(t);
    }
}

static void parlor_found(WPARAM req, LPARAM lp)
{
    struct hostent FAR *h = (struct hostent FAR *)parlorBuf;
    char t[160];
    if ((HANDLE)req != parlorReq || state != S_CALL)
        return;
    parlorReq = 0;
    if (WSAGETASYNCERROR(lp) || !h->h_addr_list || !h->h_addr_list[0]) {
        log_line("parlor: lookup failed %d", WSAGETASYNCERROR(lp));
        wsprintf(t, "Cannot find the parlor %s.", (LPSTR)parlor);
        if (WSAGETASYNCERROR(lp) == WSATRY_AGAIN && calls < CALL_TRIES) {
            set_status(t, "Trying again...");      /* the name server did not answer: perhaps not yet */
            retryAt = GetTickCount() + CALL_WAIT * 1000L;
            due = 0;
            return;
        }
        session_end(t);
        return;
    }
    copy_bytes(parlorAddr, h->h_addr_list[0], 4);
    haveParlorAddr = TRUE;
    parlor_connect();
}

/* the parlor did not answer: call again while Networdz waits, a few times */
static void parlor_failed(int err)
{
    char t[160], e[64];
    end_close(&pa);
    err_text(err, e);
    log_line("parlor: failed %d (call %d)", err, calls);
    if (calls < CALL_TRIES) {
        wsprintf(t, "The parlor %s. Trying again...", (LPSTR)e);
        set_status(t, "");
        retryAt = GetTickCount() + CALL_WAIT * 1000L;
        due = 0;
        return;
    }
    wsprintf(t, "The parlor %s.", (LPSTR)e);
    session_end(t);
}

static void parlor_up(void)
{
    state = S_RELAY;
    due = 0;
    wire_init(&paWire);
    reason[0] = 0;
    quitSeen = FALSE;
    closing = 0;
    log_line("parlor: connected");
    set_status("Connected to the parlor.", "In Networdz's Chat window, type /signin NAME PASSWORD");
    set_title("Connected");
    relay_read(&nw, &pa);       /* anything Networdz said meanwhile */
}

/* ---- passing bytes along -------------------------------------------------------------------------- */

static END *other(END *e)
{
    return e == &nw ? &pa : &nw;
}

static void finish_close(void)
{
    char t[160];
    if (closing == 2 && !nwQuit) {
        if (reason[0] && (quitSeen || GetTickCount() - reasonAt < REASON_MS))
            wsprintf(t, "The parlor closed the connection: %s", (LPSTR)reason);
        else
            lstrcpy(t, "The parlor closed the connection.");
    } else {
        lstrcpy(t, "Networdz closed the connection.");
    }
    session_end(t);
}

static void relay_flush(END *e)
{
    END *o = other(e);
    while (e->len > 0 && e->up) {
        int n = ws.send(e->s, e->out, e->len, 0);
        if (n == SOCKET_ERROR) {
            int err = last_error();
            if (err == WSAEWOULDBLOCK)
                break;
            log_line("%s: send error %d", (LPSTR)(e == &nw ? "networdz" : "parlor"), err);
            if (!closing)
                closing = e == &nw ? 1 : 2;
            finish_close();
            return;
        }
        if (n < e->len)
            copy_bytes(e->out, e->out + n, e->len - n);
        e->len -= n;
    }
    if (closing && e->len == 0 && o->eof) {
        finish_close();
        return;
    }
    if (o->stalled && e->len < OUTSZ && !o->eof) {
        o->stalled = FALSE;
        relay_read(o, e);
    }
}

/* read what from has for to: 1 if bytes came, 0 if none yet, -1 if from has closed or the session ended */
static int relay_read(END *from, END *to)
{
    int n;
    if (from->s == INVALID_SOCKET || from->eof || !(state == S_RELAY || (state == S_CALL && from == &nw)))
        return -1;
    if (to->len >= OUTSZ) {
        from->stalled = TRUE;
        return 0;
    }
    n = ws.recv(from->s, to->out + to->len, OUTSZ - to->len, 0);
    if (n == SOCKET_ERROR) {
        int err = last_error();
        if (err == WSAEWOULDBLOCK && !from->gone)
            return 0;
        if (err != WSAEWOULDBLOCK)
            log_line("%s: recv error %d", (LPSTR)(from == &nw ? "networdz" : "parlor"), err);
        n = 0;
    }
    if (n == 0) {               /* it closed its side: pass on what is left, then close the other */
        from->eof = TRUE;
        if (state != S_RELAY) {
            session_end("Networdz closed the connection.");
            return -1;
        }
        if (!closing)
            closing = from == &nw ? 1 : 2;
        due = GetTickCount() + DRAIN_SECS * 1000L;
        if (to->len == 0)
            finish_close();
        else
            relay_flush(to);
        return -1;
    }
    log_bytes(from == &nw ? "N>P" : "P>N", to->out + to->len, n);
    if (from == &pa)
        wire_feed(&paWire, (unsigned char *)to->out + to->len, n, on_parlor_msg, NULL);
    else
        wire_feed(&nwWire, (unsigned char *)to->out + to->len, n, on_networdz_msg, NULL);
    to->len += n;
    if (to->up)
        relay_flush(to);
    return 1;
}

/* one side is gone: close the other, and wait for Networdz to answer again */
static void session_end(LPSTR why)
{
    log_line("session: %s", why);
    if (parlorReq) {
        ws.WSACancelAsyncRequest(parlorReq);
        parlorReq = 0;
    }
    end_close(&pa);
    end_close(&nw);
    closing = 0;
    ended = TRUE;
    set_status(why, NULL);
    wait_for_networdz();
}

/* ---- notices from Winsock -------------------------------------------------------------------------- */

static void on_socket(UINT msg, WPARAM wp, LPARAM lp)
{
    END *e = NULL;
    int ev = WSAGETSELECTEVENT(lp), err = WSAGETSELECTERROR(lp);
    if (nw.s != INVALID_SOCKET && (SOCKET)wp == nw.s && msg == nw.msg)
        e = &nw;
    else if (pa.s != INVALID_SOCKET && (SOCKET)wp == pa.s && msg == pa.msg)
        e = &pa;
    if (!e)
        return;                 /* a notice for a socket already closed */

    if (!e->up) {               /* still connecting */
        if (ev == FD_CLOSE || (ev == FD_CONNECT && err)) {
            if (!err)
                err = WSAECONNREFUSED;
            if (e == &nw)
                networdz_failed(err, FALSE);
            else
                parlor_failed(err);
            return;
        }
        /* FD_CONNECT, or on some stacks FD_WRITE or FD_READ first: it is connected */
        e->up = TRUE;
        if (e == &nw) {
            networdz_up();
            relay_flush(&nw);
        } else {
            parlor_up();
            if (state == S_RELAY)
                relay_flush(&pa);
        }
        if (ev != FD_READ)
            return;
    } else if (ev == FD_CONNECT) {
        return;                 /* said twice */
    }

    switch (ev) {
    case FD_READ:
        if (e == &nw && state == S_HELLO)
            hello_read();
        else
            relay_read(e, other(e));
        break;
    case FD_WRITE:
        relay_flush(e);
        break;
    case FD_CLOSE:
        e->gone = TRUE;
        if (e == &nw && state == S_HELLO) {
            networdz_failed(err, TRUE);
        } else if (state == S_CALL) {
            if (e == &nw)
                session_end("Networdz closed the connection.");
            else
                parlor_failed(err ? err : WSAECONNRESET);
        } else if (state == S_RELAY) {
            while (relay_read(e, other(e)) == 1)
                ;               /* everything that came before the close */
            if (state == S_RELAY && !e->eof && !closing) {
                closing = e == &nw ? 1 : 2;     /* the rest waits for room on the other side */
                due = GetTickCount() + DRAIN_SECS * 1000L;
            }
        }
        break;
    }
}

static void on_self_found(WPARAM req, LPARAM lp)
{
    struct hostent FAR *h = (struct hostent FAR *)selfBuf;
    int i, k;
    if ((HANDLE)req != selfReq)
        return;
    selfReq = 0;
    if (WSAGETASYNCERROR(lp) || !h->h_addr_list)
        return;
    for (i = 0; h->h_addr_list[i] && nTargets < 3; i++) {
        unsigned char a[4];
        char s[16];
        copy_bytes(a, h->h_addr_list[i], 4);
        if (is_loopback(a))
            continue;
        for (k = 0; k < nTargets && !same_bytes(targets[k], a, 4); k++)
            ;
        if (k < nTargets)
            continue;
        copy_bytes(targets[nTargets++], a, 4);
        wire_format_addr(a, s);
        log_line("this PC: %s", (LPSTR)s);
    }
}

static void on_timer(void)
{
    DWORD now = GetTickCount();
    if (state == S_WAIT && retryAt && now >= retryAt) {
        try_networdz();
    } else if (state == S_WAIT && due && now >= due && nw.s != INVALID_SOCKET && !nw.up) {
        networdz_failed(WSAETIMEDOUT, FALSE);
    } else if (state == S_HELLO && due && now >= due) {
        log_line("networdz: no name%s", (LPSTR)(helloSeen ? " (something else answered)" : ""));
        if (helloSeen) {
            char t[160];
            wsprintf(t, "Something other than Networdz is on port %u.", nwPort);
            set_status(t, NULL);
        }
        networdz_failed(0, TRUE);
    } else if (state == S_HELLO && !helloHint && now - helloAt > 5000L) {
        helloHint = TRUE;       /* connected, but no answer yet */
        if (!ended)
            set_status("Waiting for Networdz to answer.", NULL);
        hint_waiting();
    } else if (state == S_CALL && retryAt && now >= retryAt) {
        call_parlor();
    } else if (state == S_CALL && due && now >= due) {
        if (parlorReq) {
            ws.WSACancelAsyncRequest(parlorReq);
            parlorReq = 0;
        }
        parlor_failed(WSAETIMEDOUT);
    } else if (state == S_RELAY && closing && due && now >= due) {
        finish_close();
    }
}

/* ---- starting and stopping ------------------------------------------------------------------------- */

static BOOL load_winsock(void)
{
    WSADATA wsa;
    FARPROC FAR *slot = (FARPROC FAR *)&ws;
    UINT old;
    int i;
    if (started)
        return TRUE;
    old = SetErrorMode(SEM_NOOPENFILEERRORBOX);
    hWinsock = LoadLibrary("WINSOCK.DLL");
    SetErrorMode(old);
    if ((UINT)hWinsock < 32) {
        hWinsock = 0;
        MessageBox(hMain, "Windows Sockets (WINSOCK.DLL) could not be loaded.\n\n"
                   "ParlorNet Link needs the same Winsock TCP/IP software that Networdz uses "
                   "to play over the Internet.", APPNAME, MB_OK | MB_ICONSTOP);
        return FALSE;
    }
    for (i = 0; i < sizeof ordinals / sizeof ordinals[0]; i++) {
        slot[i] = GetProcAddress(hWinsock, MAKEINTRESOURCE(ordinals[i]));
        if (!slot[i]) {
            MessageBox(hMain, "This WINSOCK.DLL lacks a Windows Sockets 1.1 function.", APPNAME,
                       MB_OK | MB_ICONSTOP);
            FreeLibrary(hWinsock);
            hWinsock = 0;
            return FALSE;
        }
    }
    if (ws.WSAStartup(0x0101, &wsa) != 0) {
        MessageBox(hMain, "Windows Sockets could not be started.", APPNAME, MB_OK | MB_ICONSTOP);
        FreeLibrary(hWinsock);
        hWinsock = 0;
        return FALSE;
    }
    lstrcpy(stack, wsa.szDescription);
    log_line("winsock: %s, version %d.%d", (LPSTR)stack, LOBYTE(wsa.wVersion), HIBYTE(wsa.wVersion));
    started = TRUE;
    return TRUE;
}

static UINT networdz_ini_port(void)
{
    return GetPrivateProfileInt("Remote", "Internet Protocol Port", NW_DEF_PORT, "NETWORDZ.INI");
}

static void load_settings(void)
{
    UINT p;
    GetPrivateProfileString(SECTION, "Parlor", DEF_PARLOR, parlor, sizeof parlor, INIFILE);
    SetDlgItemText(hMain, IDC_HOST, parlor);
    SetDlgItemInt(hMain, IDC_PORT, GetPrivateProfileInt(SECTION, "Port", DEF_PORT, INIFILE), FALSE);
    p = GetPrivateProfileInt(SECTION, "NetwordzPort", 0, INIFILE);
    SetDlgItemInt(hMain, IDC_NWPORT, p ? p : networdz_ini_port(), FALSE);
    GetPrivateProfileString(SECTION, "Log", "", logPath, sizeof logPath, INIFILE);
}

static BOOL read_fields(void)
{
    BOOL ok1, ok2;
    char num[8];
    GetDlgItemText(hMain, IDC_HOST, parlor, sizeof parlor);
    port = GetDlgItemInt(hMain, IDC_PORT, &ok1, FALSE);
    nwPort = GetDlgItemInt(hMain, IDC_NWPORT, &ok2, FALSE);
    if (!parlor[0]) {
        MessageBox(hMain, "Type the parlor's name, such as parlornet.org.", APPNAME, MB_OK | MB_ICONEXCLAMATION);
        SetFocus(GetDlgItem(hMain, IDC_HOST));
        return FALSE;
    }
    if (!ok1 || !port) {
        MessageBox(hMain, "Type the parlor's port, a number such as 6516.", APPNAME, MB_OK | MB_ICONEXCLAMATION);
        SetFocus(GetDlgItem(hMain, IDC_PORT));
        return FALSE;
    }
    if (!ok2 || !nwPort) {
        MessageBox(hMain, "Type the port Networdz answers on, a number such as 6516.", APPNAME,
                   MB_OK | MB_ICONEXCLAMATION);
        SetFocus(GetDlgItem(hMain, IDC_NWPORT));
        return FALSE;
    }
    WritePrivateProfileString(SECTION, "Parlor", parlor, INIFILE);
    wsprintf(num, "%u", port);
    WritePrivateProfileString(SECTION, "Port", num, INIFILE);
    if (nwPort == networdz_ini_port()) {
        WritePrivateProfileString(SECTION, "NetwordzPort", NULL, INIFILE);
    } else {
        wsprintf(num, "%u", nwPort);
        WritePrivateProfileString(SECTION, "NetwordzPort", num, INIFILE);
    }
    return TRUE;
}

static void start(void)
{
    char host[128];
    if (state != S_IDLE || !read_fields() || !load_winsock())
        return;
    GetPrivateProfileString(SECTION, "Log", "", logPath, sizeof logPath, INIFILE);
    trace = GetPrivateProfileInt(SECTION, "Trace", 0, INIFILE) != 0;
    nTargets = 0;
    GetPrivateProfileString(SECTION, "NetwordzAddress", "", host, sizeof host, INIFILE);
    fixedTarget = host[0] && wire_dotted(host, targets[0]);
    if (fixedTarget) {
        nTargets = 1;
    } else {
        static const unsigned char loop[4] = {PNL_LOOPBACK};
        copy_bytes(targets[0], loop, 4);
        nTargets = 1;
        if (ws.gethostname(host, sizeof host) == 0 && host[0]) {
            unsigned char a[4];
            if (wire_dotted(host, a)) {
                if (!is_loopback(a))
                    copy_bytes(targets[nTargets++], a, 4);
            } else {
                selfReq = ws.WSAAsyncGetHostByName(hMain, WM_SELFHOST, host, selfBuf, sizeof selfBuf);
            }
        }
    }
    log_line("connect: parlor %s:%u, networdz port %u", (LPSTR)parlor, port, nwPort);
    prefer = 0;
    ended = FALSE;
    end_reset(&nw);
    end_reset(&pa);
    SetTimer(hMain, TIMER_ID, 1000, NULL);
    wait_for_networdz();
}

static void stop(void)
{
    if (state == S_IDLE)
        return;
    log_line("disconnect");
    if (parlorReq)
        ws.WSACancelAsyncRequest(parlorReq);
    if (selfReq)
        ws.WSACancelAsyncRequest(selfReq);
    parlorReq = selfReq = 0;
    end_close(&pa);
    end_close(&nw);
    KillTimer(hMain, TIMER_ID);
    state = S_IDLE;
    closing = 0;
    set_status("Not connected.", "Choose Connect to link Networdz with the parlor.");
    set_title(NULL);
    controls();
}

/* ---- windows --------------------------------------------------------------------------------------- */

BOOL FAR PASCAL __export AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    char t[64];
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        wsprintf(t, "Version %s", (LPSTR)PNL_VERSION);
        SetDlgItemText(h, IDC_VERSION, t);
        return TRUE;
    case WM_COMMAND:
        if (wp == IDOK || wp == IDCANCEL) {
            EndDialog(h, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void about(void)
{
    FARPROC p = MakeProcInstance((FARPROC)AboutProc, hInst);
    DialogBox(hInst, "ABOUT", hMain, (DLGPROC)p);
    FreeProcInstance(p);
}

LRESULT FAR PASCAL __export MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND:
        switch (wp) {
        case IDC_CONNECT:
        case IDOK:
            if (state == S_IDLE)
                start();
            return 0;
        case IDC_DISCONNECT:
            stop();
            return 0;
        case IDC_ABOUT:
            about();
            return 0;
        case IDCANCEL:
            return 0;
        }
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == IDM_ABOUT) {
            about();
            return 0;
        }
        break;
    case WM_TIMER:
        on_timer();
        return 0;
    case WM_SELFHOST:
        on_self_found(wp, lp);
        return 0;
    case WM_PARLORHOST:
        parlor_found(wp, lp);
        return 0;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (hMain)
            stop();
        if (started)
            ws.WSACleanup();
        if (hWinsock)
            FreeLibrary(hWinsock);
        PostQuitMessage(0);
        return 0;
    }
    if (msg >= WM_SOCKBASE && msg < WM_SOCKBASE + SOCKMSGS) {
        on_socket(msg, wp, lp);
        return 0;
    }
    return DefDlgProc(h, msg, wp, lp);
}

int PASCAL WinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPSTR cmd, int show)
{
    MSG m;
    HMENU sys;
    (void)cmd;
    hInst = hInstance;
    if (hPrev) {                /* one Link per PC: bring the running one forward */
        HWND w = FindWindow(CLASSNAME, NULL);
        if (w) {
            if (IsIconic(w))
                ShowWindow(w, SW_RESTORE);
            SetActiveWindow(w);
        }
        return 0;
    } else {
        WNDCLASS wc;
        zero_bytes(&wc, sizeof wc);
        wc.lpfnWndProc = MainProc;
        wc.cbWndExtra = DLGWINDOWEXTRA;
        wc.hInstance = hInstance;
        wc.hIcon = LoadIcon(hInstance, "PNLINK");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = CLASSNAME;
        if (!RegisterClass(&wc))
            return 0;
    }
    end_reset(&nw);
    end_reset(&pa);
    hMain = CreateDialog(hInstance, "PNLINK", 0, NULL);
    if (!hMain)
        return 0;
    sys = GetSystemMenu(hMain, FALSE);
    AppendMenu(sys, MF_SEPARATOR, 0, NULL);
    AppendMenu(sys, MF_STRING, IDM_ABOUT, "&About ParlorNet Link...");
    SendDlgItemMessage(hMain, IDC_HOST, EM_LIMITTEXT, sizeof parlor - 1, 0L);
    SendDlgItemMessage(hMain, IDC_PORT, EM_LIMITTEXT, 5, 0L);
    SendDlgItemMessage(hMain, IDC_NWPORT, EM_LIMITTEXT, 5, 0L);
    load_settings();
    set_status("Not connected.", "Choose Connect to link Networdz with the parlor.");
    controls();
    ShowWindow(hMain, show);
    while (GetMessage(&m, 0, 0, 0)) {
        if (!IsDialogMessage(hMain, &m)) {
            TranslateMessage(&m);
            DispatchMessage(&m);
        }
    }
    return m.wParam;
}
