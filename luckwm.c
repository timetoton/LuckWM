#include <X11/keysym.h>
#include <X11/XF86keysym.h>
#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#include "ewmh.h"

#define LENGTH(X) (sizeof(X) / sizeof((X)[0]))

#define CLIENTMASK (EnterWindowMask | FocusChangeMask | PropertyChangeMask | StructureNotifyMask)

typedef union {
    int i;
    unsigned int ui;
    float f;
    const void *v;
} Arg;

typedef struct {
    unsigned int modif;
    KeySym ksym;
    void (*func)(const Arg *arg);
    const Arg arg;
} Key;

typedef struct {
    unsigned int height;
    const char *font;
    int padding;
    int gap;
    int bottom;
    int pixel_size;
    int show_workspaces;
    int show_title;
    int show_layout;
    int show_clock;
    const char *clock_format;
    const char *fg;
    const char *bg;
    const char *border_fg;
    const char *active_fg;
    const char *active_bg;
    const char *occupied_fg;
    const char *title_fg;
    const char *layout_fg;
    const char *clock_fg;
} BarConfig;

typedef struct Workspace {
    int id;
    Window focused;
} Workspace;

typedef struct Client {
    Window win;
    XWindowAttributes attr;
    int x, y;
    unsigned int w, h;
    unsigned int bw;
    int floating;
    int fullscrn;
    float ratio;
    Workspace *ws;
    struct Client *next;
    struct Client *prev;
} Client;

typedef struct Dock {
    Window win;
    struct Dock *next;
} Dock;

Display * Displ;
Window ROOT;

void
opendispl(Display ** Displ, Window * ROOT);

int
xehandler(Display * Displ, XErrorEvent * XEE);

int
GetWindowAttr(Display * Displ, Window * ROOT, XWindowAttributes * XWA);

void
XLoop(Display * Displ);

void
AddWinMap(XEvent * ev);

void
manage(Window w);

void
unmanage(Client * c);

void
attach(Client * c);

void
detach(Client * c);

Client *
findclient(Window w);

void
focus(Client * c);

Client *
getfocused(void);

int
wantfocus(Window w);

int
closewindow(Window w);

void
killclient(const Arg *arg);

void
destroynotify(XEvent * ev);

void
propertynotify(XEvent * ev);

void
configurerequest(XEvent * ev);

void
clientmessage(XEvent * ev);

void
setfullscreen(Client * c, int on);

void
restack(void);

Client *
fullscreen_client(void);

Dock *
finddock(Window w);

void
adddock(Window w);

int
removedock(Window w);

void
raisedocks(void);

void
updateworkarea(void);

void
tile(void);

void
initworkspaces(Workspace * ws, int n);

int
counttiled(Client * c, Workspace * ws);

void
viewworkspace(const Arg *arg);

void
sendtoworkspace(const Arg *arg);

void
focusworkspace(Workspace * ws);

void
place(Client * c, int x, int y, int w, int h);

void
initcolors(void);

void
initbar(void);

void
drawbar(void);

void
barclick(XEvent * ev);

unsigned long
hexpixel(const char * spec);

void
updateborders(void);

void
updateclientlist(void);

void
fillclientlist(Window * end, Client * c);

void
grabkeys(Display * Displ);

void
zoom(const Arg *arg);

void
resizetiled(const Arg *arg);

void
movetiled(const Arg *arg);

void
swapclients(Client * a, Client * b);

void
updatenumlockmask(void);

void
keypress(XEvent * ev);

void
spawn(const Arg *arg);

void
togglefullscreen(const Arg *arg);

void 
forcekill(const Arg *arg);

void 
astart(const char *command);

void 
launch_astart();

void
quit(const Arg *arg);

enum { DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN };

#include "config.h"

static unsigned int numlockmask = 0;

static Client *clients = NULL;

static int screenw = 0;
static int screenh = 0;

static int workx = 0;
static int worky = 0;
static int workw = 0;
static int workh = 0;

static Dock *docks = NULL;

static Workspace *workspaces = NULL;
static int nworkspaces = 0;
static int activews = 0;

static Window activewin = None;

static unsigned long borderpixel_active = 0;
static unsigned long borderpixel_inactive = 0;

static Window barwin = None;
static GC bargc = None;
static XFontStruct *barfont = NULL;
static unsigned long barpixel_fg = 0;
static unsigned long barpixel_bg = 0;
static unsigned long barpixel_afg = 0;
static unsigned long barpixel_abg = 0;
static unsigned long barpixel_occ = 0;
static unsigned long barpixel_title = 0;
static unsigned long barpixel_layout = 0;
static unsigned long barpixel_clock = 0;
static unsigned long barpixel_border = 0;

int
main(void)
{
    opendispl(&Displ, &ROOT);
    XSetErrorHandler(xehandler);
    XWindowAttributes WindowAttr;
    if (!GetWindowAttr(Displ, &ROOT, &WindowAttr)) {
        return 1;
    }
    screenw = WindowAttr.width;
    screenh = WindowAttr.height;
    workx = 0;
    worky = 0;
    workw = screenw;
    workh = screenh;

    signal(SIGCHLD, SIG_IGN);

    nworkspaces = (int)LENGTH(workspace_names);
    if (nworkspaces < 1) {
        nworkspaces = 1;
    }
    workspaces = calloc((size_t)nworkspaces, sizeof(Workspace));
    if (workspaces == NULL) {
        fprintf(stderr, "LuckyWM: Cannot allocate workspaces\n");
        return 1;
    }
    initworkspaces(workspaces, nworkspaces);
    activews = 0;

    XSelectInput(Displ, ROOT, SubstructureRedirectMask | SubstructureNotifyMask);

    ewmh_init(Displ, ROOT, screenw, screenh, nworkspaces, workspace_names);

    initcolors();
    initbar();
    updatenumlockmask();
    grabkeys(Displ);
    if (LENGTH(astart_command) > 0) { launch_astart(); }
    XLoop(Displ);
}

void
opendispl(Display ** Displ, Window * ROOT)
{
    *Displ = XOpenDisplay(NULL);
    if (*Displ == NULL) {
        fprintf(stderr, "LuckyWM: Cannot open Display\n");
        _exit(1);
    }

    *ROOT = DefaultRootWindow(*Displ);
}

int
xehandler(Display * Displ, XErrorEvent * XEE)
{
    char xebuffer[64];
    XGetErrorText(Displ, XEE->error_code, xebuffer, sizeof(xebuffer));
    fprintf(stderr, "LuckyWM: Error: %s \n", xebuffer);
    return 0;
}

int
GetWindowAttr(Display * Displ, Window * ROOT, XWindowAttributes * XWA)
{
    return XGetWindowAttributes(Displ, *ROOT, XWA);
}

void
XLoop(Display * Displ)
{
    XEvent ev;
    int fd = ConnectionNumber(Displ);

    while (1)
    {
        while (!XPending(Displ)) {
            if (barwin != None && bar.show_clock) {
                fd_set fds;
                struct timeval tv;

                FD_ZERO(&fds);
                FD_SET(fd, &fds);
                tv.tv_sec = 1;
                tv.tv_usec = 0;
                if (select(fd + 1, &fds, NULL, NULL, &tv) <= 0) {
                    drawbar();
                }
            } else {
                break;
            }
        }
        XNextEvent(Displ, &ev);
        switch (ev.type)
        {
            case MapRequest:
                AddWinMap(&ev);
                break;
            case DestroyNotify:
                destroynotify(&ev);
                break;
            case PropertyNotify:
                propertynotify(&ev);
                break;
            case ConfigureRequest:
                configurerequest(&ev);
                break;
            case ClientMessage:
                clientmessage(&ev);
                break;
            case EnterNotify:
                focus(findclient(ev.xcrossing.window));
                break;
            case KeyPress:
                keypress(&ev);
                break;
            case Expose:
                if (ev.xexpose.window == barwin) {
                    drawbar();
                }
                break;
            case ButtonPress:
                barclick(&ev);
                break;
        }
    }
}

void
AddWinMap(XEvent * ev)
{
    XMapRequestEvent * ID = &ev->xmaprequest;
    Window w = ID->window;

    if (ewmh_window_is_dock(w)) {
        adddock(w);
        XSelectInput(Displ, w, PropertyChangeMask | StructureNotifyMask);
        XMapRaised(Displ, w);
        updateworkarea();
        return;
    }

    manage(w);
}

void
manage(Window w)
{
    Client *c;
    Window trans;
    XWindowAttributes attr;

    if (findclient(w) != NULL || !XGetWindowAttributes(Displ, w, &attr)) {
        XMapWindow(Displ, w);
        return;
    }

    c = calloc(1, sizeof(*c));
    if (c == NULL) {
        XMapWindow(Displ, w);
        return;
    }

    c->win = w;
    c->attr = attr;
    c->x = attr.x;
    c->y = attr.y;
    c->w = attr.width;
    c->h = attr.height;
    c->bw = borderpx;
    c->ratio = 0.5f;
    c->ws = &workspaces[activews];

    if (XGetTransientForHint(Displ, w, &trans)
        || ewmh_window_is_floating_type(w)) {
        c->floating = 1;
    }
    XSetWindowBorderWidth(Displ, w, borderpx);
    XSetWindowBorder(Displ, w, borderpixel_inactive);
    ewmh_set_window_desktop(w, activews);

    XSelectInput(Displ, w, CLIENTMASK);
    attach(c);
    updateclientlist();
    XMapWindow(Displ, w);
    tile();
    if (ewmh_window_is_fullscreen(w)) {
        setfullscreen(c, 1);
    } else {
        Client *fs = fullscreen_client();

        if (fs != NULL && fs != c) {
            focus(fs);
        } else {
            focus(c);
        }
    }
}

void
unmanage(Client * c)
{
    if (c->ws != NULL && c->ws->focused == c->win) {
        c->ws->focused = None;
    }
    if (activewin == c->win) {
        activewin = None;
        ewmh_set_active_window(None);
    }
    detach(c);
    free(c);
    updateclientlist();
    tile();
}

void
attach(Client * c)
{
    c->next = clients;
    c->prev = NULL;
    if (clients != NULL) {
        clients->prev = c;
    }
    clients = c;
}

void
detach(Client * c)
{
    if (c->prev != NULL) {
        c->prev->next = c->next;
    } else {
        clients = c->next;
    }
    if (c->next != NULL) {
        c->next->prev = c->prev;
    }
    c->next = NULL;
    c->prev = NULL;
}

Client *
findclient(Window w)
{
#if defined(__x86_64__)
    Client *c = clients;
    Client *res;

    __asm__ volatile(
        "xorl %k[res], %k[res]\n\t"
        "testq %[c], %[c]\n\t"
        "jz .Lfind_done_%=\n\t"
        ".Lfind_loop_%=:\n\t"
        "cmpq %[w], (%[c])\n\t"
        "je .Lfind_hit_%=\n\t"
        "movq %c[off](%[c]), %[c]\n\t"
        "testq %[c], %[c]\n\t"
        "jnz .Lfind_loop_%=\n\t"
        "jmp .Lfind_done_%=\n\t"
        ".Lfind_hit_%=:\n\t"
        "movq %[c], %[res]\n\t"
        ".Lfind_done_%=:\n\t"
        : [c] "+r"(c), [res] "=&r"(res)
        : [w] "r"(w), [off] "i"(offsetof(Client, next))
        : "cc", "memory"
    );
    return res;
#else
    Client *c;

    for (c = clients; c != NULL; c = c->next) {
        if (c->win == w) {
            return c;
        }
    }
    return NULL;
#endif
}

void
focus(Client * c)
{
    Window prev;
    Client *fs;

    if (c == NULL || !wantfocus(c->win)) {
        return;
    }
    if (workspaces != NULL && c->ws != NULL && c->ws != &workspaces[activews]) {
        return;
    }
    fs = fullscreen_client();
    if (fs != NULL && c != fs) {

        c = fs;
    }

    prev = activewin;
    activewin = c->win;
    if (c->ws != NULL) {
        c->ws->focused = c->win;
    } else {
        workspaces[activews].focused = c->win;
    }
    XSetInputFocus(Displ, c->win, RevertToPointerRoot, CurrentTime);
    ewmh_set_active_window(c->win);
    restack();
    if (prev != activewin) {
        updateborders();
    }
    drawbar();
}

Client *
getfocused(void)
{
    Client *c;
    Window w, rootret, childret;
    int revert, rx, ry, wx, wy;
    unsigned int mask;

    XGetInputFocus(Displ, &w, &revert);
    if ((c = findclient(w)) != NULL && c->ws == &workspaces[activews]) {
        return c;
    }

    if (XQueryPointer(Displ, ROOT, &rootret, &childret, &rx, &ry, &wx, &wy, &mask)
        && (c = findclient(childret)) != NULL && c->ws == &workspaces[activews]) {
        return c;
    }

    for (c = clients; c != NULL; c = c->next) {
        if (c->ws == &workspaces[activews]) {
            return c;
        }
    }

    return NULL;
}

int
wantfocus(Window w)
{
    int want = 1;
    XWMHints *hints = XGetWMHints(Displ, w);

    if (hints != NULL) {
        if (hints->flags & InputHint) {
            want = hints->input;
        }
        XFree(hints);
    }
    return want;
}

int
closewindow(Window w)
{
    int i, n, supported = 0;
    Atom *protocols = NULL;
    Atom wmdelete = XInternAtom(Displ, "WM_DELETE_WINDOW", False);
    Atom wmprotocols = XInternAtom(Displ, "WM_PROTOCOLS", False);
    XEvent ev;

    if (XGetWMProtocols(Displ, w, &protocols, &n)) {
        for (i = 0; i < n; i++) {
            if (protocols[i] == wmdelete) {
                supported = 1;
            }
        }
        XFree(protocols);
    }
    if (!supported) {
        return 0;
    }

    memset(&ev, 0, sizeof(ev));
    ev.xclient.type = ClientMessage;
    ev.xclient.window = w;
    ev.xclient.message_type = wmprotocols;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = wmdelete;
    ev.xclient.data.l[1] = CurrentTime;
    XSendEvent(Displ, w, False, NoEventMask, &ev);
    return 1;
}

void
killclient(const Arg *arg)
{
    Client *c = getfocused();

    (void)arg;
    if (c == NULL) {
        return;
    }

    if (!closewindow(c->win)) {
        XKillClient(Displ, c->win);
    }
}

void
destroynotify(XEvent * ev)
{
    Window w = ev->xdestroywindow.window;
    Client *c = findclient(w);

    if (c != NULL) {
        unmanage(c);
        return;
    }
    if (removedock(w)) {
        updateworkarea();
    }
}

void
configurerequest(XEvent * ev)
{
    XConfigureRequestEvent *ce = &ev->xconfigurerequest;
    Client *c = findclient(ce->window);
    XWindowChanges wc;

    wc.x = ce->x;
    wc.y = ce->y;
    wc.width = ce->width;
    wc.height = ce->height;
    wc.border_width = ce->border_width;
    wc.sibling = ce->above;
    wc.stack_mode = ce->detail;

    if (c == NULL) {
        XConfigureWindow(Displ, ce->window, ce->value_mask, &wc);
        return;
    }
    if (c->fullscrn) {
        return;
    }
    if (!c->floating) {
        return;
    }
    if (ce->value_mask & CWX) {
        c->x = ce->x;
    }
    if (ce->value_mask & CWY) {
        c->y = ce->y;
    }
    if (ce->value_mask & CWWidth) {
        c->w = (unsigned int)(ce->width > 0 ? ce->width : 1);
    }
    if (ce->value_mask & CWHeight) {
        c->h = (unsigned int)(ce->height > 0 ? ce->height : 1);
    }
    if (ce->value_mask & (CWX | CWY | CWWidth | CWHeight)) {
        place(c, c->x, c->y, (int)c->w, (int)c->h);
    }
    if (ce->value_mask & CWStackMode) {
        restack();
    }
}

void
clientmessage(XEvent * ev)
{
    XClientMessageEvent *cm = &ev->xclient;
    Client *c;
    int action;

    if (ewmh_client_message_fullscreen(cm, &action)) {
        c = findclient(cm->window);
        if (c == NULL) {
            return;
        }
        if (action == 0) {
            setfullscreen(c, 0);
        } else if (action == 1) {
            setfullscreen(c, 1);
        } else if (action == 2) {
            setfullscreen(c, !c->fullscrn);
        }
    }
}

void
propertynotify(XEvent * ev)
{
    XPropertyEvent * pe = &ev->xproperty;

    if (ewmh_is_strut_atom(pe->atom)) {
        updateworkarea();
        return;
    }
    if (ewmh_is_title_atom(pe->atom) && pe->window == activewin) {
        drawbar();
    }
}

Dock *
finddock(Window w)
{
    Dock *d;

    for (d = docks; d != NULL; d = d->next) {
        if (d->win == w) {
            return d;
        }
    }
    return NULL;
}

void
adddock(Window w)
{
    Dock *d;

    if (finddock(w) != NULL) {
        return;
    }
    d = calloc(1, sizeof(*d));
    if (d == NULL) {
        return;
    }
    d->win = w;
    d->next = docks;
    docks = d;
}

int
removedock(Window w)
{
    Dock **pp, *d;

    for (pp = &docks; *pp != NULL; pp = &(*pp)->next) {
        if ((*pp)->win == w) {
            d = *pp;
            *pp = d->next;
            free(d);
            return 1;
        }
    }
    return 0;
}

Client *
fullscreen_client(void)
{
    Client *c;

    if (workspaces == NULL) {
        return NULL;
    }
    for (c = clients; c != NULL; c = c->next) {
        if (c->fullscrn && c->ws == &workspaces[activews]) {
            return c;
        }
    }
    return NULL;
}

static void
raise_floating_rev(Client * c, Workspace * cur, Client * skip)
{
    if (c == NULL) {
        return;
    }
    raise_floating_rev(c->next, cur, skip);
    if (c->ws == cur && c->floating && !c->fullscrn && c != skip) {
        XRaiseWindow(Displ, c->win);
    }
}

void
restack(void)
{
    Client *active, *fs;
    Workspace *cur;

    if (workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];
    fs = fullscreen_client();
    if (fs != NULL) {
        XRaiseWindow(Displ, fs->win);
        return;
    }
    active = activewin != None ? findclient(activewin) : NULL;
    if (active != NULL && active->ws != cur) {
        active = NULL;
    }
    if (active != NULL && !active->floating) {
        XRaiseWindow(Displ, active->win);
    }
    raise_floating_rev(clients, cur, active);
    if (active != NULL && active->floating) {
        XRaiseWindow(Displ, active->win);
    }
    raisedocks();
}

void
raisedocks(void)
{
    Dock *d;

    if (fullscreen_client() != NULL) {
        return;
    }
    for (d = docks; d != NULL; d = d->next) {
        XRaiseWindow(Displ, d->win);
    }
    if (barwin != None) {
        XRaiseWindow(Displ, barwin);
    }
}

void
updateworkarea(void)
{
    Dock *d;
    int l, r, t, b;
    int left = 0, right = 0, top = 0, bottom = 0;
    int baroff = barwin != None ? (int)bar.height : 0;

    for (d = docks; d != NULL; d = d->next) {
        if (ewmh_get_window_strut(d->win, &l, &r, &t, &b)) {
            if (l > left) {
                left = l;
            }
            if (r > right) {
                right = r;
            }
            if (t > top) {
                top = t;
            }
            if (b > bottom) {
                bottom = b;
            }
        }
    }

    if (baroff > 0) {
        if (bar.bottom) {
            if (baroff > bottom) {
                bottom = baroff;
            }
        } else if (baroff > top) {
            top = baroff;
        }
    }

    workx = left;
    worky = top;
    workw = screenw - left - right;
    workh = screenh - top - bottom;
    if (workw < 1) {
        workw = 1;
    }
    if (workh < 1) {
        workh = 1;
    }

    ewmh_set_workarea(workx, worky, workw, workh);
    tile();
}

void
fillclientlist(Window * end, Client * c)
{
#if defined(__x86_64__)
    __asm__ volatile(
        "testq %[c], %[c]\n\t"
        "jz .Lfill_done_%=\n\t"
        ".Lfill_loop_%=:\n\t"
        "subq $8, %[dst]\n\t"
        "movq (%[c]), %%rax\n\t"
        "movq %%rax, (%[dst])\n\t"
        "movq %c[off](%[c]), %[c]\n\t"
        "testq %[c], %[c]\n\t"
        "jnz .Lfill_loop_%=\n\t"
        ".Lfill_done_%=:\n\t"
        : [c] "+r"(c), [dst] "+r"(end)
        : [off] "i"(offsetof(Client, next))
        : "rax", "cc", "memory"
    );
#else
    while (c != NULL) {
        *--end = c->win;
        c = c->next;
    }
#endif
}

void
updateclientlist(void)
{
    Client *c;
    Window *wins;
    unsigned long n = 0;

    for (c = clients; c != NULL; c = c->next) {
        n++;
    }

    wins = calloc(n > 0 ? n : 1, sizeof(Window));
    if (wins == NULL) {
        return;
    }

    fillclientlist(wins + n, clients);

    ewmh_set_client_list(wins, n);
    free(wins);
}

unsigned long
hexpixel(const char * spec)
{
    XColor col;
    Colormap cmap = DefaultColormap(Displ, DefaultScreen(Displ));

    if (spec == NULL || !XParseColor(Displ, cmap, spec, &col)
        || !XAllocColor(Displ, cmap, &col)) {
        return BlackPixel(Displ, DefaultScreen(Displ));
    }
    return col.pixel;
}

void
initcolors(void)
{
    borderpixel_active = hexpixel(border_active);
    borderpixel_inactive = hexpixel(border_inactive);

    barpixel_fg = hexpixel(bar.fg);
    barpixel_bg = hexpixel(bar.bg);
    barpixel_afg = hexpixel(bar.active_fg);
    barpixel_abg = hexpixel(bar.active_bg);
    barpixel_occ = hexpixel(bar.occupied_fg);
    barpixel_title = hexpixel(bar.title_fg);
    barpixel_layout = hexpixel(bar.layout_fg);
    barpixel_clock = hexpixel(bar.clock_fg);
    barpixel_border = hexpixel(bar.border_fg);
}

static int
bartextwidth(const char * s)
{
    size_t len = strlen(s);

    if (barfont != NULL) {
        return XTextWidth(barfont, s, (int)len);
    }
    return (int)len * 6;
}

static void
barpixel(int x, int y, int w, int h)
{
    if (w > 0 && h > 0) {
        XFillRectangle(Displ, barwin, bargc, x, y,
                       (unsigned int)w, (unsigned int)h);
    }
}

static void
barpixelbox(int x, int y, int w, int h, int s)
{
    if (s <= 0 || w <= 0 || h <= 0) {
        barpixel(x, y, w, h);
        return;
    }
    if (2 * s > w) {
        s = w / 2;
    }
    if (2 * s > h) {
        s = h / 2;
    }
    if (s <= 0) {
        barpixel(x, y, w, h);
        return;
    }
    barpixel(x + s, y, w - 2 * s, h);
    barpixel(x, y + s, s, h - 2 * s);
    barpixel(x + w - s, y + s, s, h - 2 * s);
}

static void
bardots(int x, int y0, int h, int s)
{
    int yy;

    if (s <= 0) {
        return;
    }
    XSetForeground(Displ, bargc, barpixel_border);
    for (yy = y0 + s; yy + s <= y0 + h - s; yy += 3 * s) {
        barpixel(x, yy, s, s);
    }
}

void
initbar(void)
{
    XSetWindowAttributes swa;
    unsigned int h;
    int y;

    if (bar.height == 0 || barwin != None) {
        return;
    }
    h = bar.height;
    y = bar.bottom ? screenh - (int)h : 0;

    memset(&swa, 0, sizeof(swa));
    swa.override_redirect = True;
    swa.background_pixel = barpixel_bg;
    swa.border_pixel = 0;
    swa.event_mask = ExposureMask | ButtonPressMask;

    barwin = XCreateWindow(Displ, ROOT, 0, y, (unsigned int)screenw, h, 0,
                           CopyFromParent, InputOutput, CopyFromParent,
                           CWOverrideRedirect | CWBackPixel | CWBorderPixel
                           | CWEventMask, &swa);
    if (barwin == None) {
        return;
    }
    bargc = XCreateGC(Displ, barwin, 0, NULL);
    if (bar.font != NULL) {
        barfont = XLoadQueryFont(Displ, bar.font);
    }
    if (barfont == NULL) {
        barfont = XLoadQueryFont(Displ, "fixed");
    }
    if (barfont != NULL && bargc != None) {
        XSetFont(Displ, bargc, barfont->fid);
    }

    XMapRaised(Displ, barwin);
    updateworkarea();
}

void
drawbar(void)
{
    Client *c;
    Workspace *cur;
    char *title = NULL;
    const char *t;
    char info[64];
    char clockbuf[64];
    int h = (int)bar.height;
    int y0 = bar.bottom ? screenh - h : 0;
    int pad = bar.padding, gap = bar.gap;
    int s = bar.pixel_size > 0 ? bar.pixel_size : 0;
    int x, i, ty, tagw, infow = 0, clockw = 0, avail, occupied, right, tx;
    int iconw, lx, iy, hasright = 0;
    XRectangle clip;

    if (barwin == None || bargc == None || workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];

    XSetForeground(Displ, bargc, barpixel_bg);
    XFillRectangle(Displ, barwin, bargc, 0, y0,
                   (unsigned int)screenw, (unsigned int)h);

    if (barfont != NULL) {
        ty = y0 + (h + barfont->ascent - barfont->descent) / 2;
        if (ty < y0 + barfont->ascent) {
            ty = y0 + barfont->ascent;
        }
    } else {
        ty = y0 + h - 6;
    }
    if (ty < y0 + 1) {
        ty = y0 + 1;
    }

    if (s > 0) {
        XSetForeground(Displ, bargc, barpixel_border);
        XDrawRectangle(Displ, barwin, bargc, 0, y0,
                       (unsigned int)(screenw - 1), (unsigned int)(h - 1));
    }

    x = s > 0 ? s : 0;
    if (bar.show_workspaces) {
        for (i = 0; i < nworkspaces; i++) {
            const char *name = workspace_names[i] != NULL ? workspace_names[i] : "";
            tagw = bartextwidth(name) + 2 * pad;
            if (i == activews) {
                XSetForeground(Displ, bargc, barpixel_abg);
                if (s > 0) {
                    barpixelbox(x, y0 + s, tagw, h - 2 * s, s);
                } else {
                    barpixel(x, y0, tagw, h);
                }
                XSetForeground(Displ, bargc, barpixel_afg);
            } else {
                occupied = 0;
                for (c = clients; c != NULL; c = c->next) {
                    if (c->ws == &workspaces[i]) {
                        occupied = 1;
                        break;
                    }
                }
                XSetForeground(Displ, bargc,
                               occupied ? barpixel_occ : barpixel_fg);
                if (occupied && s > 0) {
                    barpixel(x + pad, y0 + h - 2 * s, tagw - 2 * pad, s);
                }
            }
            XDrawString(Displ, barwin, bargc, x + pad, ty,
                        name, (int)strlen(name));
            x += tagw + s;
        }
        if (x > 0) {
            x -= s;
        }
    } else {
        x = 0;
    }

    right = screenw - pad;

    if (bar.show_clock) {
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);

        clockbuf[0] = '\0';
        if (tm != NULL && bar.clock_format != NULL) {
            strftime(clockbuf, sizeof(clockbuf), bar.clock_format, tm);
        }
        clockw = bartextwidth(clockbuf);
        if (clockw > 0) {
            hasright = 1;
            XSetForeground(Displ, bargc, barpixel_clock);
            XDrawString(Displ, barwin, bargc, right - clockw, ty,
                        clockbuf, (int)strlen(clockbuf));
            right -= clockw + gap;
        }
    }

    if (bar.show_layout) {
        snprintf(info, sizeof(info), "dwindle");
        infow = bartextwidth(info);
        iconw = (s > 0 && 5 * s <= h - 2) ? 5 * s : 0;
        lx = right - infow - iconw;
        if (iconw > 0) {
            iy = y0 + (h - 5 * s) / 2;
            XSetForeground(Displ, bargc, barpixel_layout);
            barpixel(lx, iy, 2 * s, 5 * s);
            barpixel(lx + 3 * s, iy, s, 2 * s);
            barpixel(lx + 3 * s, iy + 3 * s, s, 2 * s);
        }
        XSetForeground(Displ, bargc, barpixel_layout);
        XDrawString(Displ, barwin, bargc, lx + iconw, ty,
                    info, (int)strlen(info));
        hasright = 1;
        right -= infow + iconw + gap;
    }

    if (s > 0 && gap > 0) {
        if (bar.show_title && x > 0) {
            bardots(x + gap / 2 - s / 2, y0, h, s);
        }
        if (hasright && (bar.show_title || x > 0)) {
            bardots(right + gap / 2 - s / 2, y0, h, s);
        }
    }

    if (bar.show_title) {
        tx = x > 0 ? x + gap : pad;
        avail = right - tx;
        c = activewin != None ? findclient(activewin) : NULL;
        if (c != NULL && c->ws == cur) {
            title = ewmh_get_window_title(c->win);
        }
        t = title != NULL ? title : "";
        if (avail > 0 && t[0] != '\0') {
            clip.x = (short)tx;
            clip.y = (short)(y0 + (s > 0 ? 1 : 0));
            clip.width = (unsigned short)avail;
            clip.height = (unsigned short)(h - (s > 0 ? 2 : 0));
            XSetForeground(Displ, bargc, barpixel_title);
            XSetClipRectangles(Displ, bargc, 0, 0, &clip, 1, Unsorted);
            XDrawString(Displ, barwin, bargc, tx, ty, t, (int)strlen(t));
            XSetClipMask(Displ, bargc, None);
        }
        free(title);
    }

    XFlush(Displ);
}

void
barclick(XEvent * ev)
{
    XButtonEvent *be = &ev->xbutton;
    int i, pad = bar.padding, tagw;
    int s = bar.pixel_size > 0 ? bar.pixel_size : 0;
    int x = s > 0 ? s : 0;

    if (be->window != barwin || be->button != Button1 || workspaces == NULL
        || !bar.show_workspaces) {
        return;
    }
    for (i = 0; i < nworkspaces; i++) {
        const char *name = workspace_names[i] != NULL ? workspace_names[i] : "";
        tagw = bartextwidth(name) + 2 * pad;
        if (be->x >= x && be->x < x + tagw) {
            Arg a;
            a.i = i;
            viewworkspace(&a);
            return;
        }
        x += tagw + s;
    }
}

void
updateborders(void)
{
    Client *c;

    for (c = clients; c != NULL; c = c->next) {
        XSetWindowBorder(Displ, c->win,
                         c->win == activewin ? borderpixel_active : borderpixel_inactive);
    }
}

static void
place_bw(Client * c, int x, int y, int w, int h, int bw)
{
    if (bw < 0) {
        bw = 0;
    }
    if (w < 1) {
        w = 1;
    }
    if (h < 1) {
        h = 1;
    }

    c->x = x;
    c->y = y;
    c->w = (unsigned int)w;
    c->h = (unsigned int)h;
    c->bw = (unsigned int)bw;

    XSetWindowBorderWidth(Displ, c->win, (unsigned int)bw);
    XSetWindowBorder(Displ, c->win,
                     c->win == activewin ? borderpixel_active : borderpixel_inactive);
    XMoveResizeWindow(Displ, c->win, x, y, (unsigned int)w, (unsigned int)h);
}

void
place(Client * c, int x, int y, int w, int h)
{
    place_bw(c, x, y, w, h, borderpx);
}

static float
clamp_ratio(float r)
{
    if (r < 0.05f) {
        return 0.05f;
    }
    if (r > 0.95f) {
        return 0.95f;
    }
    return r;
}

static void
tile_grid(Client ** t, int n, int x, int y, int w, int h, int bw)
{
    int cols = 1, rows, i;

    while (cols * cols < n) {
        cols++;
    }
    rows = (n + cols - 1) / cols;
    for (i = 0; i < n; i++) {
        int col = i % cols;
        int row = i / cols;
        int x0 = x + (int)((long)w * col / cols);
        int x1 = x + (int)((long)w * (col + 1) / cols);
        int y0 = y + (int)((long)h * row / rows);
        int y1 = y + (int)((long)h * (row + 1) / rows);
        int cw = x1 - x0;
        int ch = y1 - y0;
        int ubw = bw;

        if (cw < 2 * ubw + 1 || ch < 2 * ubw + 1) {
            ubw = 0;
        }
        place_bw(t[i], x0, y0, cw - 2 * ubw, ch - 2 * ubw, ubw);
    }
}

static void
dwindle(Client ** t, int n, int x, int y, int w, int h, int gin, int bw)
{
    int half, rest;
    float r;

    if (n <= 0 || w < 1 || h < 1) {
        return;
    }
    if (n == 1) {
        place(t[0], x, y, w - 2 * bw, h - 2 * bw);
        return;
    }
    if ((w >= h ? w : h) - gin < 2 * (2 * bw + 1)) {
        tile_grid(t, n, x, y, w, h, bw);
        return;
    }
    r = clamp_ratio(t[0]->ratio);
    if (w >= h) {
        if (w - gin < 2) {
            place(t[0], x, y, w - 2 * bw, h - 2 * bw);
            dwindle(t + 1, n - 1, x, y, w, h, gin, bw);
            return;
        }
        half = (int)((float)(w - gin) * r + 0.5f);
        if (half < 1) {
            half = 1;
        }
        if (half > w - gin - 1) {
            half = w - gin - 1;
        }
        rest = w - half - gin;
        place(t[0], x, y, half - 2 * bw, h - 2 * bw);
        dwindle(t + 1, n - 1, x + half + gin, y, rest, h, gin, bw);
    } else {
        if (h - gin < 2) {
            place(t[0], x, y, w - 2 * bw, h - 2 * bw);
            dwindle(t + 1, n - 1, x, y, w, h, gin, bw);
            return;
        }
        half = (int)((float)(h - gin) * r + 0.5f);
        if (half < 1) {
            half = 1;
        }
        if (half > h - gin - 1) {
            half = h - gin - 1;
        }
        rest = h - half - gin;
        place(t[0], x, y, w - 2 * bw, half - 2 * bw);
        dwindle(t + 1, n - 1, x, y + half + gin, w, rest, gin, bw);
    }
}

static void
resize_lookup(Client ** t, int n, int x, int y, int w, int h, int gin,
              Client * target, int want_vert, float **ratio, int *sign)
{
    int is_vert, half, rest;
    float r;

    if (n <= 0) {
        return;
    }
    is_vert = w >= h;
    if (n > 1 && is_vert == want_vert) {
        *ratio = &t[0]->ratio;
        *sign = (t[0] == target) ? 1 : -1;
    }
    if (t[0] == target || n <= 1) {
        return;
    }
    r = clamp_ratio(t[0]->ratio);
    if (is_vert) {
        if (w - gin < 2) {
            return;
        }
        half = (int)((float)(w - gin) * r + 0.5f);
        if (half < 1) {
            half = 1;
        }
        if (half > w - gin - 1) {
            half = w - gin - 1;
        }
        rest = w - half - gin;
        resize_lookup(t + 1, n - 1, x + half + gin, y, rest, h, gin,
                      target, want_vert, ratio, sign);
    } else {
        if (h - gin < 2) {
            return;
        }
        half = (int)((float)(h - gin) * r + 0.5f);
        if (half < 1) {
            half = 1;
        }
        if (half > h - gin - 1) {
            half = h - gin - 1;
        }
        rest = h - half - gin;
        resize_lookup(t + 1, n - 1, x, y + half + gin, w, rest, gin,
                      target, want_vert, ratio, sign);
    }
}

void
tile(void)
{
    Client *c, **t;
    Workspace *cur;
    int i, n, gout, gin, ax, ay, aw, ah;
    int bw = (int)borderpx;

    if (workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];
    n = counttiled(clients, cur);
    if (n == 0) {
        restack();
        drawbar();
        return;
    }
    if (screenw <= 0 || screenh <= 0) {
        return;
    }
    t = calloc((size_t)n, sizeof(*t));
    if (t == NULL) {
        restack();
        drawbar();
        return;
    }
    i = 0;
    for (c = clients; c != NULL && i < n; c = c->next) {
        if (!c->floating && !c->fullscrn && c->ws == cur) {
            t[i++] = c;
        }
    }
    n = i;

    gout = gaps_out > 0 ? gaps_out : 0;
    gin = gaps_in > 0 ? gaps_in : 0;
    ax = workx + gout;
    ay = worky + gout;
    aw = workw - 2 * gout;
    ah = workh - 2 * gout;
    if (aw < 1 || ah < 1) {
        free(t);
        restack();
        drawbar();
        return;
    }
    dwindle(t, n, ax, ay, aw, ah, gin, bw);
    free(t);
    restack();
    drawbar();
}

void
swapclients(Client * a, Client * b)
{
    Client tmp;
    Client *ap, *an, *bp, *bn;

    if (a == NULL || b == NULL || a == b) {
        return;
    }

    ap = a->prev;
    an = a->next;
    bp = b->prev;
    bn = b->next;

    tmp = *a;
    *a = *b;
    *b = tmp;

    a->prev = ap;
    a->next = an;
    b->prev = bp;
    b->next = bn;

    if (ap != NULL) {
        ap->next = a;
    } else {
        clients = a;
    }
    if (an != NULL) {
        an->prev = a;
    }
    if (bp != NULL) {
        bp->next = b;
    } else {
        clients = b;
    }
    if (bn != NULL) {
        bn->prev = b;
    }
}

void
zoom(const Arg *arg)
{
    Client *c = getfocused();
    Client *first, *next;
    Workspace *cur;
    Window w;

    (void)arg;
    if (c == NULL || c->floating || workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];
    if (c->ws != cur) {
        return;
    }

    first = NULL;
    for (next = clients; next != NULL; next = next->next) {
        if (!next->floating && next->ws == cur) {
            first = next;
            break;
        }
    }
    if (first == NULL) {
        return;
    }

    w = c->win;
    if (first != c) {

        detach(c);
        attach(c);
    } else {

        for (next = first->next; next != NULL; next = next->next) {
            if (!next->floating && next->ws == cur) {
                break;
            }
        }
        if (next == NULL) {
            return;
        }
        swapclients(first, next);
    }

    tile();
    focus(findclient(w));
}

void
resizetiled(const Arg *arg)
{
    Client *c = getfocused();
    Client *other, **t;
    Workspace *cur;
    float *ratio = NULL, r;
    int i, n, sign = 0, want_vert, dir;
    int gout, gin, ax, ay, aw, ah;

    if (arg == NULL || c == NULL || c->floating || c->fullscrn
        || workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];
    if (c->ws != cur) {
        return;
    }
    n = counttiled(clients, cur);
    if (n < 2) {
        return;
    }
    t = calloc((size_t)n, sizeof(*t));
    if (t == NULL) {
        return;
    }
    i = 0;
    for (other = clients; other != NULL && i < n; other = other->next) {
        if (!other->floating && !other->fullscrn && other->ws == cur) {
            t[i++] = other;
        }
    }
    n = i;

    gout = gaps_out > 0 ? gaps_out : 0;
    gin = gaps_in > 0 ? gaps_in : 0;
    ax = workx + gout;
    ay = worky + gout;
    aw = workw - 2 * gout;
    ah = workh - 2 * gout;
    if (aw < 1 || ah < 1) {
        free(t);
        return;
    }

    switch (arg->i) {
    case DIR_LEFT:
        want_vert = 1;
        dir = -1;
        break;
    case DIR_RIGHT:
        want_vert = 1;
        dir = 1;
        break;
    case DIR_UP:
        want_vert = 0;
        dir = -1;
        break;
    case DIR_DOWN:
        want_vert = 0;
        dir = 1;
        break;
    default:
        free(t);
        return;
    }

    resize_lookup(t, n, ax, ay, aw, ah, gin, c, want_vert, &ratio, &sign);
    if (ratio != NULL) {
        r = clamp_ratio(*ratio + (float)sign * (float)dir * RESIZE_STEP);
        if (r != *ratio) {
            *ratio = r;
            tile();
        }
    }
    free(t);
}

void
movetiled(const Arg *arg)
{
    Client *c = getfocused();
    Client *other, *best = NULL;
    Workspace *cur;
    Window w;
    long bestscore = 0;
    int cx, cy, ox, oy;

    if (arg == NULL || c == NULL || c->floating || c->fullscrn
        || workspaces == NULL) {
        return;
    }
    cur = &workspaces[activews];
    if (c->ws != cur) {
        return;
    }
    cx = c->x + (int)c->w / 2;
    cy = c->y + (int)c->h / 2;
    for (other = clients; other != NULL; other = other->next) {
        int overlap_x, overlap_y;
        long dx, dy, score;

        if (other == c || other->floating || other->fullscrn
            || other->ws != cur) {
            continue;
        }
        ox = other->x + (int)other->w / 2;
        oy = other->y + (int)other->h / 2;
        dx = (long)ox - cx;
        dy = (long)oy - cy;
        overlap_x = other->x < c->x + (int)c->w
            && c->x < other->x + (int)other->w;
        overlap_y = other->y < c->y + (int)c->h
            && c->y < other->y + (int)other->h;
        switch (arg->i) {
        case DIR_LEFT:
            if (dx >= 0 || !overlap_y) {
                continue;
            }
            score = -dx;
            break;
        case DIR_RIGHT:
            if (dx <= 0 || !overlap_y) {
                continue;
            }
            score = dx;
            break;
        case DIR_UP:
            if (dy >= 0 || !overlap_x) {
                continue;
            }
            score = -dy;
            break;
        case DIR_DOWN:
            if (dy <= 0 || !overlap_x) {
                continue;
            }
            score = dy;
            break;
        default:
            return;
        }
        if (best == NULL || score < bestscore) {
            best = other;
            bestscore = score;
        }
    }
    if (best != NULL) {
        w = c->win;
        swapclients(c, best);
        tile();
        focus(findclient(w));
    }
}

void
initworkspaces(Workspace * ws, int n)
{
    if (ws == NULL || n <= 0) {
        return;
    }
#if defined(__x86_64__)
    {
        Workspace *p = ws;
        long none = (long)None;
        int left = n;

        __asm__ volatile(
            "xorl %%ecx, %%ecx\n\t"
            ".Lws_init_%=:\n\t"
            "movl %%ecx, %c[idoff](%[p])\n\t"
            "movq %[none], %c[focoff](%[p])\n\t"
            "addq %[sz], %[p]\n\t"
            "incl %%ecx\n\t"
            "decl %[left]\n\t"
            "jnz .Lws_init_%=\n\t"
            : [p] "+r"(p), [left] "+r"(left)
            : [none] "r"(none),
              [idoff] "i"(offsetof(Workspace, id)),
              [focoff] "i"(offsetof(Workspace, focused)),
              [sz] "i"(sizeof(Workspace))
            : "rcx", "cc", "memory"
        );
    }
#else
    for (int i = 0; i < n; i++) {
        ws[i].id = i;
        ws[i].focused = None;
    }
#endif
}

int
counttiled(Client * c, Workspace * ws)
{
#if defined(__x86_64__)
    long count = 0;

    __asm__ volatile(
        "xorq %[res], %[res]\n\t"
        "testq %[c], %[c]\n\t"
        "jz .Lcnt_done_%=\n\t"
        ".Lcnt_loop_%=:\n\t"
        "cmpq %[ws], %c[wsoff](%[c])\n\t"
        "jne .Lcnt_next_%=\n\t"
        "cmpl $0, %c[floff](%[c])\n\t"
        "jne .Lcnt_next_%=\n\t"
        "cmpl $0, %c[fsoff](%[c])\n\t"
        "jne .Lcnt_next_%=\n\t"
        "incq %[res]\n\t"
        ".Lcnt_next_%=:\n\t"
        "movq %c[noff](%[c]), %[c]\n\t"
        "testq %[c], %[c]\n\t"
        "jnz .Lcnt_loop_%=\n\t"
        ".Lcnt_done_%=:\n\t"
        : [c] "+r"(c), [res] "=&r"(count)
        : [ws] "r"(ws),
          [wsoff] "i"(offsetof(Client, ws)),
          [floff] "i"(offsetof(Client, floating)),
          [fsoff] "i"(offsetof(Client, fullscrn)),
          [noff] "i"(offsetof(Client, next))
        : "cc", "memory"
    );
    return (int)count;
#else
    int n = 0;

    for (; c != NULL; c = c->next) {
        if (c->ws == ws && !c->floating && !c->fullscrn) {
            n++;
        }
    }
    return n;
#endif
}

void
focusworkspace(Workspace * ws)
{
    Client *c = NULL;

    if (ws == NULL) {
        return;
    }

    if (ws->focused != None) {
        c = findclient(ws->focused);
        if (c != NULL && c->ws != ws) {
            c = NULL;
        }
    }
    if (c == NULL) {
        for (c = clients; c != NULL; c = c->next) {
            if (c->ws == ws) {
                break;
            }
        }
    }
    if (c != NULL) {
        focus(c);
        return;
    }

    if (ws == &workspaces[activews]) {
        activewin = None;
        ewmh_set_active_window(None);
        updateborders();
        XSetInputFocus(Displ, PointerRoot, RevertToPointerRoot, CurrentTime);
    }
}

void
viewworkspace(const Arg *arg)
{
    Client *c;
    Workspace *cur, *target;
    int idx;

    if (arg == NULL || workspaces == NULL) {
        return;
    }
    idx = arg->i;
    if (idx < 0 || idx >= nworkspaces || idx == activews) {
        return;
    }

    cur = &workspaces[activews];
    target = &workspaces[idx];

    for (c = clients; c != NULL; c = c->next) {
        if (c->ws == cur) {
            XUnmapWindow(Displ, c->win);
        } else if (c->ws == target) {
            XMapWindow(Displ, c->win);
        }
    }

    activews = idx;
    activewin = None;
    ewmh_set_current_desktop(activews);
    tile();
    focusworkspace(target);
}

void
sendtoworkspace(const Arg *arg)
{
    Client *c = getfocused();
    int idx;

    if (arg == NULL || c == NULL || workspaces == NULL) {
        return;
    }
    idx = arg->i;
    if (idx < 0 || idx >= nworkspaces || idx == activews) {
        return;
    }

    if (c->ws != NULL && c->ws->focused == c->win) {
        c->ws->focused = None;
    }
    XUnmapWindow(Displ, c->win);
    c->ws = &workspaces[idx];
    ewmh_set_window_desktop(c->win, idx);

    detach(c);
    attach(c);

    if (activewin == c->win) {
        activewin = None;
        ewmh_set_active_window(None);
        focusworkspace(&workspaces[activews]);
    }
    tile();
}

void
updatenumlockmask(void)
{
    unsigned int i, j;
    KeyCode numlock = XKeysymToKeycode(Displ, XK_Num_Lock);
    XModifierKeymap *modmap = XGetModifierMapping(Displ);

    numlockmask = 0;
    for (i = 0; i < 8; i++) {
        for (j = 0; j < (unsigned int)modmap->max_keypermod; j++) {
            if (modmap->modifiermap[i * modmap->max_keypermod + j] == numlock) {
                numlockmask = (1 << i);
            }
        }
    }
    XFreeModifiermap(modmap);
}

void
grabkeys(Display * Displ)
{
    unsigned int i, j;
    const unsigned int modifiers[] = { 0, LockMask, numlockmask, numlockmask | LockMask };

    XUngrabKey(Displ, AnyKey, AnyModifier, ROOT);
    for (i = 0; i < LENGTH(keys); i++) {
        KeyCode code = XKeysymToKeycode(Displ, keys[i].ksym);
        if (code == 0) {
            fprintf(stderr, "LuckyWM: Cannot map keysym 0x%lx\n", keys[i].ksym);
            continue;
        }
        for (j = 0; j < LENGTH(modifiers); j++) {
            XGrabKey(Displ, code, keys[i].modif | modifiers[j], ROOT,
                     True, GrabModeAsync, GrabModeAsync);
        }
    }
}

void
keypress(XEvent * ev)
{
    unsigned int i;
    KeySym ksym = XLookupKeysym(&ev->xkey, 0);
    unsigned int state = ev->xkey.state & ~(numlockmask | LockMask);

    for (i = 0; i < LENGTH(keys); i++) {
        if (keys[i].ksym == ksym && keys[i].modif == state) {
            keys[i].func(&keys[i].arg);
            return;
        }
    }
}

void
spawn(const Arg *arg)
{
    if (fork() == 0) {
        sigset_t set;
        if (Displ) {
            close(ConnectionNumber(Displ));
        }
        setsid();

        sigemptyset(&set);
        sigprocmask(SIG_SETMASK, &set, NULL);
        signal(SIGCHLD, SIG_DFL);
        execvp(((char **)arg->v)[0], (char **)arg->v);

        if (errno == ENOENT && strchr(((char **)arg->v)[0], '/') == NULL) {
            char exe[PATH_MAX], path[PATH_MAX];
            ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);

            if (n > 0) {
                char *slash;

                exe[n] = '\0';
                slash = strrchr(exe, '/');
                if (slash != NULL) {
                    *slash = '\0';
                    if (snprintf(path, sizeof(path), "%s/%s", exe,
                                 ((char **)arg->v)[0]) < (int)sizeof(path)) {
                        execv(path, (char **)arg->v);
                    }
                }
            }
        }
        fprintf(stderr, "LuckyWM: execvp %s failed\n", ((char **)arg->v)[0]);
        _exit(1);
    }
}

void
setfullscreen(Client * c, int on)
{
    int isactive;

    if (c == NULL) {
        return;
    }
    on = on ? 1 : 0;
    if (on == c->fullscrn) {
        ewmh_set_fullscreen(c->win, on);
        return;
    }
    isactive = workspaces != NULL && c->ws == &workspaces[activews];

    if (on) {
        c->fullscrn = 1;
        c->bw = 0;
        XSetWindowBorderWidth(Displ, c->win, 0);
        XMoveResizeWindow(Displ, c->win, 0, 0,
                          (unsigned int)screenw, (unsigned int)screenh);
        ewmh_set_fullscreen(c->win, 1);
        if (isactive) {
            activewin = c->win;
            if (c->ws != NULL) {
                c->ws->focused = c->win;
            }
            XSetInputFocus(Displ, c->win, RevertToPointerRoot, CurrentTime);
            ewmh_set_active_window(c->win);
            tile();
            restack();
            updateborders();
            drawbar();
        }
    } else {
        c->fullscrn = 0;
        ewmh_set_fullscreen(c->win, 0);
        if (c->floating) {
            place(c, c->x, c->y, (int)c->w, (int)c->h);
        } else {
            tile();
        }
        if (isactive) {
            restack();
            updateborders();
            drawbar();
        }
    }
    XFlush(Displ);
}

void
togglefullscreen(const Arg *arg)
{
    Client *c = getfocused();

    (void)arg;
    if (c == NULL) {
        return;
    }
    setfullscreen(c, !c->fullscrn);
}

void
forcekill(const Arg* arg)
{
    Client *c = getfocused();
    (void)arg;
    if (c == NULL) { return; }
    XKillClient(Displ, c->win);
    XFlush(Displ);
}

void 
astart(const char* command)
{
    if (command == NULL || command[0] == '\0') { return; }
    if (fork() == 0)
    {
        sigset_t set;
        char path[PATH_MAX];
        char *argv[] = { (char *)command, NULL };
        if (Displ) { close(ConnectionNumber(Displ)); }
        setsid();
        sigemptyset(&set);
        sigprocmask(SIG_SETMASK, &set, NULL);
        execvp(command, argv);
        if (strchr(command, '/') == NULL) {
            if (snprintf(path, sizeof(path), "/usr/local/bin/%s", command) < (int)sizeof(path)) {
                execv(path, argv);
            }
            if (snprintf(path, sizeof(path), "/bin/%s", command) < (int)sizeof(path)) {
                execv(path, argv);
            }
        }

        fprintf(stderr, "LuckyWM: autostart %s failed\n", command);
        _exit(1);
    }
}

void 
launch_astart()
{
    for (size_t idx = 0; idx < LENGTH(astart_command); idx++)
    {
        astart(astart_command[idx]);
    }
}

void
quit(const Arg *arg)
{
    (void)arg;
    ewmh_cleanup();
    XUngrabKey(Displ, AnyKey, AnyModifier, ROOT);
    XCloseDisplay(Displ);
    exit(0);
}
