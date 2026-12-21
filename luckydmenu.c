
#define _POSIX_C_SOURCE 200809L

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <sys/types.h>
#include <unistd.h>

#define UNICODE_FONT "-misc-fixed-medium-r-semicondensed--13-120-75-75-c-60-iso10646-1"

#define DEF_NB     "#002b36"
#define DEF_NF     "#93a1a1"
#define DEF_SB     "#38aecf"
#define DEF_SF     "#002b36"
#define DEF_BORDER "#586e75"
#define DEF_PROMPT "#b58900"
#define DEF_INPUT  "#eee8d5"

#define PIX        2
#define FRAME      1
#define PAD_X      10
#define PAD_Y      6
#define ROW_PAD_Y  4
#define MARGIN     4
#define BOTTOM_PAD PIX

typedef struct {
    const char *prompt;
    int prompt_set;
    int case_sensitive;
    int max_lines;
    int width;
    const char *font;
    int run_mode;
    const char *nb;
    const char *nf;
    const char *sb;
    const char *sf;
} Options;

typedef struct {
    char *text;
    char *lower;
} Item;

typedef struct {
    Item *items;
    int nitems;
    int *filtered;
    int nfiltered;
    uint32_t *query;
    int qlen;
    int qcap;
    int cursor;
    int selected;
    int top;
    int max_lines;
    int case_sensitive;
} Ui;

typedef struct {
    unsigned long bg, fg, sel_bg, sel_fg, border, prompt, input;
} Colors;

typedef struct {
    Display *dpy;
    int screen;
    Window root;
    Window win;
    GC gc;
    XFontStruct *font;
    int font_h;
    int input_h;
    int row_h;
    int sep_h;
    int w, h;
    Colors col;
    const Options *opt;
    Ui *ui;
} Menu;

static void *
xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);

    if (p == NULL) {
        fprintf(stderr, "luckydmenu: out of memory\n");
        exit(2);
    }
    return p;
}

static void *
xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);

    if (q == NULL) {
        fprintf(stderr, "luckydmenu: out of memory\n");
        exit(2);
    }
    return q;
}

static char *
xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);

    memcpy(p, s, n);
    return p;
}

static int
utf8_decode(const char *s, uint32_t * cp)
{
    const unsigned char *u = (const unsigned char *)s;

    if (u[0] < 0x80) {
        *cp = u[0];
        return 1;
    }
    if ((u[0] & 0xe0) == 0xc0 && (u[1] & 0xc0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x1f) << 6) | (uint32_t)(u[1] & 0x3f);
        return 2;
    }
    if ((u[0] & 0xf0) == 0xe0 && (u[1] & 0xc0) == 0x80
        && (u[2] & 0xc0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x0f) << 12)
            | ((uint32_t)(u[1] & 0x3f) << 6) | (uint32_t)(u[2] & 0x3f);
        return 3;
    }
    if ((u[0] & 0xf8) == 0xf0 && (u[1] & 0xc0) == 0x80
        && (u[2] & 0xc0) == 0x80 && (u[3] & 0xc0) == 0x80) {
        *cp = ((uint32_t)(u[0] & 0x07) << 18)
            | ((uint32_t)(u[1] & 0x3f) << 12)
            | ((uint32_t)(u[2] & 0x3f) << 6) | (uint32_t)(u[3] & 0x3f);
        return 4;
    }
    *cp = 0xfffd;
    return 1;
}

static int
utf8_encode(uint32_t cp, char *out)
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xc0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3f));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xe0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3f));
        out[2] = (char)(0x80 | (cp & 0x3f));
        return 3;
    }
    if (cp <= 0x10ffff) {
        out[0] = (char)(0xf0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3f));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3f));
        out[3] = (char)(0x80 | (cp & 0x3f));
        return 4;
    }
    out[0] = '?';
    return 1;
}

static uint32_t
cp_lower(uint32_t c)
{
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    if (c >= 0x0410 && c <= 0x042f) {
        return c + 0x20;
    }
    if (c == 0x0401) {
        return 0x0451;
    }
    if (c >= 0x00c0 && c <= 0x00de && c != 0x00d7) {
        return c + 0x20;
    }
    return c;
}

static char *
utf8_lower(const char *s)
{
    char *out = xmalloc(strlen(s) + 1);
    char *p = out;

    while (*s) {
        uint32_t cp;
        int adv = utf8_decode(s, &cp);

        s += adv;
        p += utf8_encode(cp_lower(cp), p);
    }
    *p = '\0';
    return out;
}

static int
is_space_cp(uint32_t c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x00a0;
}

static void
add_item(Ui *u, const char *s, size_t len)
{
    char *text;

    if (len == 0) {
        return;
    }
    text = xmalloc(len + 1);
    memcpy(text, s, len);
    text[len] = '\0';
    u->items = xrealloc(u->items, (size_t)(u->nitems + 1) * sizeof(*u->items));
    u->items[u->nitems].text = text;
    u->items[u->nitems].lower = utf8_lower(text);
    u->nitems++;
}

static void
read_stdin_items(Ui *u)
{
    size_t cap = 65536, len = 0, start = 0;
    char *buf = xmalloc(cap);

    for (;;) {
        size_t n;

        if (len == cap) {
            cap *= 2;
            buf = xrealloc(buf, cap);
        }
        n = fread(buf + len, 1, cap - len, stdin);
        len += n;
        if (n == 0) {
            if (ferror(stdin)) {
                perror("luckydmenu: stdin");
                exit(2);
            }
            break;
        }
    }

    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            size_t end = i;

            if (end > start && buf[end - 1] == '\r') {
                end--;
            }
            if (end > start) {
                add_item(u, buf + start, end - start);
            }
            start = i + 1;
        }
    }
    free(buf);
}

static int
cmp_strp(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void
load_path_items(Ui *u)
{
    const char *path = getenv("PATH");
    char **names = NULL;
    size_t n = 0, cap = 0;
    char *copy, *save = NULL, *dir;

    if (path == NULL || *path == '\0') {
        return;
    }
    copy = xstrdup(path);
    for (dir = strtok_r(copy, ":", &save); dir != NULL;
         dir = strtok_r(NULL, ":", &save)) {
        DIR *d;
        struct dirent *de;

        if (*dir == '\0') {
            dir = ".";
        }
        d = opendir(dir);
        if (d == NULL) {
            continue;
        }
        while ((de = readdir(d)) != NULL) {
            size_t plen;
            char *full;
            struct stat st;

            if (de->d_name[0] == '.') {
                continue;
            }
            plen = strlen(dir) + 1 + strlen(de->d_name) + 1;
            full = xmalloc(plen);
            snprintf(full, plen, "%s/%s", dir, de->d_name);
            if (stat(full, &st) == 0 && S_ISREG(st.st_mode)
                && (st.st_mode & 0111) != 0) {
                if (n == cap) {
                    cap = cap ? cap * 2 : 256;
                    names = xrealloc(names, cap * sizeof(*names));
                }
                names[n++] = xstrdup(de->d_name);
            }
            free(full);
        }
        closedir(d);
    }
    free(copy);

    if (n > 0) {
        qsort(names, n, sizeof(*names), cmp_strp);
    }
    for (size_t i = 0; i < n; i++) {
        if (i == 0 || strcmp(names[i], names[i - 1]) != 0) {
            add_item(u, names[i], strlen(names[i]));
        }
    }
    for (size_t i = 0; i < n; i++) {
        free(names[i]);
    }
    free(names);
}

static void
q_insert(Ui *u, uint32_t cp)
{
    if (u->qlen == u->qcap) {
        u->qcap = u->qcap ? u->qcap * 2 : 64;
        u->query = xrealloc(u->query, (size_t)u->qcap * sizeof(uint32_t));
    }
    if (u->cursor < 0) {
        u->cursor = 0;
    }
    if (u->cursor > u->qlen) {
        u->cursor = u->qlen;
    }
    memmove(&u->query[u->cursor + 1], &u->query[u->cursor],
            (size_t)(u->qlen - u->cursor) * sizeof(uint32_t));
    u->query[u->cursor++] = cp;
    u->qlen++;
}

static void
q_delete_before(Ui *u)
{
    if (u->cursor <= 0) {
        return;
    }
    memmove(&u->query[u->cursor - 1], &u->query[u->cursor],
            (size_t)(u->qlen - u->cursor) * sizeof(uint32_t));
    u->cursor--;
    u->qlen--;
}

static void
q_delete_at(Ui *u)
{
    if (u->cursor >= u->qlen) {
        return;
    }
    memmove(&u->query[u->cursor], &u->query[u->cursor + 1],
            (size_t)(u->qlen - u->cursor - 1) * sizeof(uint32_t));
    u->qlen--;
}

static void
refilter(Ui *u)
{
    char **tokens = NULL;
    size_t ntokens = 0, tcap = 0;
    int i = 0;

    u->nfiltered = 0;
    u->selected = 0;
    u->top = 0;

    while (i < u->qlen) {
        int start;
        char *b, *p;

        while (i < u->qlen && is_space_cp(u->query[i])) {
            i++;
        }
        if (i >= u->qlen) {
            break;
        }
        start = i;
        while (i < u->qlen && !is_space_cp(u->query[i])) {
            i++;
        }
        if (ntokens == tcap) {
            tcap = tcap ? tcap * 2 : 8;
            tokens = xrealloc(tokens, tcap * sizeof(*tokens));
        }
        b = xmalloc((size_t)(i - start) * 4 + 1);
        p = b;
        for (int j = start; j < i; j++) {
            uint32_t cp = u->query[j];

            if (!u->case_sensitive) {
                cp = cp_lower(cp);
            }
            p += utf8_encode(cp, p);
        }
        *p = '\0';
        tokens[ntokens++] = b;
    }

    for (int k = 0; k < u->nitems; k++) {
        const char *hay = u->case_sensitive ? u->items[k].text
            : u->items[k].lower;
        int ok = 1;

        for (size_t t = 0; t < ntokens; t++) {
            if (strstr(hay, tokens[t]) == NULL) {
                ok = 0;
                break;
            }
        }
        if (ok) {
            u->filtered[u->nfiltered++] = k;
        }
    }

    for (size_t t = 0; t < ntokens; t++) {
        free(tokens[t]);
    }
    free(tokens);
}

static int
ui_rows_shown(const Ui *u)
{
    if (u->nfiltered == 0) {
        return 1;
    }
    return u->nfiltered < u->max_lines ? u->nfiltered : u->max_lines;
}

static void
ensure_visible(Ui *u)
{
    int rows = u->nfiltered < u->max_lines ? u->nfiltered : u->max_lines;
    int max_top;

    if (rows <= 0) {
        u->top = 0;
        return;
    }
    if (u->selected < u->top) {
        u->top = u->selected;
    }
    if (u->selected >= u->top + rows) {
        u->top = u->selected - rows + 1;
    }
    max_top = u->nfiltered - rows;
    if (max_top < 0) {
        max_top = 0;
    }
    if (u->top > max_top) {
        u->top = max_top;
    }
    if (u->top < 0) {
        u->top = 0;
    }
}

static void
move_sel(Ui *u, int delta)
{
    int n = u->nfiltered;
    int cur, next;

    if (n <= 0) {
        return;
    }
    cur = u->selected;
    if (cur < 0) {
        cur = 0;
    }
    if (cur >= n) {
        cur = n - 1;
    }
    next = (cur + delta) % n;
    if (next < 0) {
        next += n;
    }
    u->selected = next;
    ensure_visible(u);
}

static int
choose_current(Ui *u, char **out)
{
    int sel;

    if (u->nfiltered <= 0) {
        return 0;
    }
    sel = u->selected;
    if (sel < 0) {
        sel = 0;
    }
    if (sel >= u->nfiltered) {
        sel = u->nfiltered - 1;
    }
    *out = xstrdup(u->items[u->filtered[sel]].text);
    return 1;
}

static void
free_ui(Ui *u)
{
    for (int i = 0; i < u->nitems; i++) {
        free(u->items[i].text);
        free(u->items[i].lower);
    }
    free(u->items);
    free(u->filtered);
    free(u->query);
    memset(u, 0, sizeof(*u));
}

static uint32_t
cyrillic_keysym(uint32_t ks)
{
    switch (ks) {
    case 0x06a3: return 0x0451;
    case 0x06a8: return 0x0458;
    case 0x06a9: return 0x0459;
    case 0x06aa: return 0x045a;
    case 0x06af: return 0x045f;
    case 0x06b3: return 0x0401;
    case 0x06b8: return 0x0408;
    case 0x06b9: return 0x0409;
    case 0x06ba: return 0x040a;
    case 0x06bf: return 0x040f;
    case 0x06c0: return 0x044e;
    case 0x06c1: return 0x0430;
    case 0x06c2: return 0x0431;
    case 0x06c3: return 0x0446;
    case 0x06c4: return 0x0434;
    case 0x06c5: return 0x0435;
    case 0x06c6: return 0x0444;
    case 0x06c7: return 0x0433;
    case 0x06c8: return 0x0445;
    case 0x06c9: return 0x0438;
    case 0x06ca: return 0x0439;
    case 0x06cb: return 0x043a;
    case 0x06cc: return 0x043b;
    case 0x06cd: return 0x043c;
    case 0x06ce: return 0x043d;
    case 0x06cf: return 0x043e;
    case 0x06d0: return 0x043f;
    case 0x06d1: return 0x044f;
    case 0x06d2: return 0x0440;
    case 0x06d3: return 0x0441;
    case 0x06d4: return 0x0442;
    case 0x06d5: return 0x0443;
    case 0x06d6: return 0x0436;
    case 0x06d7: return 0x0432;
    case 0x06d8: return 0x044c;
    case 0x06d9: return 0x044b;
    case 0x06da: return 0x0437;
    case 0x06db: return 0x0448;
    case 0x06dc: return 0x044d;
    case 0x06dd: return 0x0449;
    case 0x06de: return 0x0447;
    case 0x06df: return 0x044a;
    case 0x06e0: return 0x042e;
    case 0x06e1: return 0x0410;
    case 0x06e2: return 0x0411;
    case 0x06e3: return 0x0426;
    case 0x06e4: return 0x0414;
    case 0x06e5: return 0x0415;
    case 0x06e6: return 0x0424;
    case 0x06e7: return 0x0413;
    case 0x06e8: return 0x0425;
    case 0x06e9: return 0x0418;
    case 0x06ea: return 0x0419;
    case 0x06eb: return 0x041a;
    case 0x06ec: return 0x041b;
    case 0x06ed: return 0x041c;
    case 0x06ee: return 0x041d;
    case 0x06ef: return 0x041e;
    case 0x06f0: return 0x041f;
    case 0x06f1: return 0x042f;
    case 0x06f2: return 0x0420;
    case 0x06f3: return 0x0421;
    case 0x06f4: return 0x0422;
    case 0x06f5: return 0x0423;
    case 0x06f6: return 0x0416;
    case 0x06f7: return 0x0412;
    case 0x06f8: return 0x042c;
    case 0x06f9: return 0x042b;
    case 0x06fa: return 0x0417;
    case 0x06fb: return 0x0428;
    case 0x06fc: return 0x042d;
    case 0x06fd: return 0x0429;
    case 0x06fe: return 0x0427;
    case 0x06ff: return 0x042a;
    default: return 0;
    }
}

static uint32_t
keysym_to_ucs4(KeySym ks)
{
    if ((ks >= 0x20 && ks <= 0x7e) || (ks >= 0xa0 && ks <= 0xff)) {
        return (uint32_t)ks;
    }
    if (ks >= 0x01000000 && ks <= 0x0110ffff) {
        return (uint32_t)(ks - 0x01000000);
    }
    if (ks >= 0x06a3 && ks <= 0x06ff) {
        return cyrillic_keysym((uint32_t)ks);
    }
    if (ks >= XK_KP_0 && ks <= XK_KP_9) {
        return (uint32_t)('0' + (ks - XK_KP_0));
    }
    switch (ks) {
    case XK_KP_Space:    return ' ';
    case XK_KP_Multiply: return '*';
    case XK_KP_Add:      return '+';
    case XK_KP_Separator:return ',';
    case XK_KP_Subtract: return '-';
    case XK_KP_Decimal:  return '.';
    case XK_KP_Divide:   return '/';
    case XK_KP_Equal:    return '=';
    default:             return 0;
    }
}

static int
ctrl_char_from_keysym(KeySym ks)
{
    uint32_t c = (uint32_t)ks;

    if (c >= 'A' && c <= 'Z') {
        return (int)(c + 32);
    }
    if (c >= 'a' && c <= 'z') {
        return (int)c;
    }
    if (c == 0x06b3) {
        c = 0x06a3;
    } else if (c >= 0x06e0 && c <= 0x06ff) {
        c -= 0x20;
    }
    switch (c) {
    case 0x06c1: return 'f';
    case 0x06c2: return ',';
    case 0x06c3: return 'w';
    case 0x06c4: return 'l';
    case 0x06c5: return 't';
    case 0x06c6: return 'a';
    case 0x06c7: return 'u';
    case 0x06c8: return '[';
    case 0x06c9: return 'b';
    case 0x06ca: return 'q';
    case 0x06cb: return 'r';
    case 0x06cc: return 'k';
    case 0x06cd: return 'v';
    case 0x06ce: return 'y';
    case 0x06cf: return 'j';
    case 0x06d0: return 'g';
    case 0x06d1: return 'z';
    case 0x06d2: return 'h';
    case 0x06d3: return 'c';
    case 0x06d4: return 'n';
    case 0x06d5: return 'e';
    case 0x06d6: return ';';
    case 0x06d7: return 'd';
    case 0x06d8: return 'm';
    case 0x06d9: return 's';
    case 0x06da: return 'p';
    case 0x06db: return 'i';
    case 0x06dc: return '\'';
    case 0x06dd: return 'o';
    case 0x06de: return 'x';
    case 0x06df: return ']';
    case 0x06e0: return '.';
    case 0x06a3: return '`';
    default:
        if (c >= 0x20 && c <= 0x7e) {
            return (int)c;
        }
        return 0;
    }
}

static unsigned long
hexpixel(Display *dpy, const char *spec)
{
    XColor col;
    int screen = DefaultScreen(dpy);
    Colormap cmap = DefaultColormap(dpy, screen);

    if (spec == NULL || !XParseColor(dpy, cmap, spec, &col)
        || !XAllocColor(dpy, cmap, &col)) {
        return BlackPixel(dpy, screen);
    }
    return col.pixel;
}

static void
fill_rect(Menu *m, int x, int y, int w, int h, unsigned long color)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    XSetForeground(m->dpy, m->gc, color);
    XFillRectangle(m->dpy, m->win, m->gc, x, y,
                   (unsigned int)w, (unsigned int)h);
}

static void
pixel_box(Menu *m, int x, int y, int w, int h, int s, unsigned long color)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    XSetForeground(m->dpy, m->gc, color);
    if (s > 0) {
        if (2 * s > w) {
            s = w / 2;
        }
        if (2 * s > h) {
            s = h / 2;
        }
    }
    if (s <= 0) {
        XFillRectangle(m->dpy, m->win, m->gc, x, y,
                       (unsigned int)w, (unsigned int)h);
        return;
    }
    XFillRectangle(m->dpy, m->win, m->gc, x + s, y,
                   (unsigned int)(w - 2 * s), (unsigned int)h);
    XFillRectangle(m->dpy, m->win, m->gc, x, y + s,
                   (unsigned int)s, (unsigned int)(h - 2 * s));
    XFillRectangle(m->dpy, m->win, m->gc, x + w - s, y + s,
                   (unsigned int)s, (unsigned int)(h - 2 * s));
}

static void
frame_notched(Menu *m, int x, int y, int w, int h, int s, unsigned long color)
{
    fill_rect(m, x + s, y, w - 2 * s, 1, color);
    fill_rect(m, x + s, y + h - 1, w - 2 * s, 1, color);
    fill_rect(m, x, y + s, 1, h - 2 * s, color);
    fill_rect(m, x + w - 1, y + s, 1, h - 2 * s, color);
}

static void
hdots(Menu *m, int x, int y, int w, int s, unsigned long color)
{
    if (s <= 0 || w <= 0) {
        return;
    }
    XSetForeground(m->dpy, m->gc, color);
    for (int xx = x + s; xx + s <= x + w - s; xx += 3 * s) {
        XFillRectangle(m->dpy, m->win, m->gc, xx, y,
                       (unsigned int)s, (unsigned int)s);
    }
}

static XChar2b *
str_to_xchar2b(const char *s, int *out_n)
{
    size_t len = strlen(s);
    XChar2b *arr = xmalloc((len + 1) * sizeof(XChar2b));
    int n = 0;

    while (*s) {
        uint32_t cp;
        int adv = utf8_decode(s, &cp);

        s += adv;
        if (cp == '\t' || cp == '\n' || cp == '\r') {
            cp = ' ';
        }
        if (cp > 0xffff) {
            cp = '?';
        }
        arr[n].byte1 = (unsigned char)(cp >> 8);
        arr[n].byte2 = (unsigned char)(cp & 0xff);
        n++;
    }
    *out_n = n;
    return arr;
}

static int
font_width(XFontStruct *font, const XChar2b *arr, int n)
{
    if (font == NULL || arr == NULL || n <= 0) {
        return 0;
    }
    return XTextWidth16(font, arr, n);
}

static int
fit_count(XFontStruct *font, const XChar2b *arr, int n, int maxw)
{
    int lo = 0, hi = n;

    if (font == NULL || arr == NULL || n <= 0 || maxw <= 0) {
        return 0;
    }
    if (XTextWidth16(font, arr, n) <= maxw) {
        return n;
    }
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;

        if (XTextWidth16(font, arr, mid) <= maxw) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

static int
utf8_width_fit(Menu *m, const char *s, int maxw)
{
    int n, cnt, w;
    XChar2b *arr;

    if (m->font == NULL || s == NULL || *s == '\0' || maxw <= 0) {
        return 0;
    }
    arr = str_to_xchar2b(s, &n);
    cnt = fit_count(m->font, arr, n, maxw);
    w = font_width(m->font, arr, cnt);
    free(arr);
    return w;
}

static int
draw_utf8_fit(Menu *m, int x, int baseline, const char *s, int maxw,
              unsigned long color)
{
    int n, cnt, w = 0;
    XChar2b *arr;

    if (m->font == NULL || s == NULL || *s == '\0') {
        return 0;
    }
    arr = str_to_xchar2b(s, &n);
    cnt = maxw >= 0 ? fit_count(m->font, arr, n, maxw) : n;
    if (cnt > 0) {
        w = font_width(m->font, arr, cnt);
        XSetForeground(m->dpy, m->gc, color);
        XDrawString16(m->dpy, m->win, m->gc, x, baseline, arr, cnt);
    }
    free(arr);
    return w;
}

static XChar2b *
query_to_xchar2b(const Ui *u)
{
    XChar2b *arr = xmalloc((size_t)(u->qlen + 1) * sizeof(XChar2b));

    for (int i = 0; i < u->qlen; i++) {
        uint32_t cp = u->query[i];

        if (cp > 0xffff) {
            cp = '?';
        }
        arr[i].byte1 = (unsigned char)(cp >> 8);
        arr[i].byte2 = (unsigned char)(cp & 0xff);
    }
    return arr;
}

static int
row_baseline(const Menu *m, int row_y, int row_h)
{
    int ascent = m->font != NULL ? m->font->ascent : 10;
    int descent = m->font != NULL ? m->font->descent : 3;
    int y = row_y + (row_h + ascent - descent) / 2;

    if (y < row_y + ascent) {
        y = row_y + ascent;
    }
    if (y < row_y + 1) {
        y = row_y + 1;
    }
    return y;
}

static int
ui_height(const Menu *m)
{
    int rows = ui_rows_shown(m->ui);

    return 2 * FRAME + m->input_h + m->sep_h + rows * m->row_h + BOTTOM_PAD;
}

static int
menu_sync_height(Menu *m)
{
    int nh = ui_height(m);

    if (nh != m->h) {
        m->h = nh;
        XResizeWindow(m->dpy, m->win, (unsigned int)m->w, (unsigned int)m->h);
        return 1;
    }
    return 0;
}

static void
menu_draw(Menu *m)
{
    Display *dpy = m->dpy;
    Ui *u = m->ui;
    int w = m->w, h = m->h;
    int font_h = m->font_h, input_h = m->input_h;
    int row_h = m->row_h, sep_h = m->sep_h;
    int content_x = FRAME + MARGIN;
    int content_right = w - FRAME - MARGIN;
    int inner_w = content_right - content_x;
    int rows = ui_rows_shown(u);
    int list_y0 = FRAME + input_h + sep_h;
    int base_in = row_baseline(m, FRAME, input_h);
    int cursor_w = m->font != NULL ? m->font->max_bounds.width : 6;
    int prompt_x = content_x + PAD_X;
    int prompt_max = inner_w / 3;
    int prompt_w, input_x, input_right, input_w;
    int has_scroll, scroll_reserve, list_right, box_x, box_w;
    int text_x, text_max;
    XChar2b *qc = query_to_xchar2b(u);

    if (cursor_w < 4) {
        cursor_w = 4;
    }
    if (prompt_max < 0) {
        prompt_max = 0;
    }
    prompt_w = utf8_width_fit(m, m->opt->prompt, prompt_max);
    input_x = prompt_x + prompt_w + (prompt_w > 0 ? PIX * 2 : 0);
    input_right = content_right - PAD_X;
    input_w = input_right - input_x;

    fill_rect(m, 0, 0, w, h, m->col.bg);
    frame_notched(m, 0, 0, w, h, PIX, m->col.border);

    draw_utf8_fit(m, prompt_x, base_in, m->opt->prompt, prompt_max,
                  m->col.prompt);
    if (input_w > 0) {
        int start = 0, prew, cx, cy, after_x, after_w;

        while (start < u->cursor) {
            prew = font_width(m->font, qc + start, u->cursor - start);
            if (prew + cursor_w <= input_w) {
                break;
            }
            start++;
        }
        prew = font_width(m->font, qc + start, u->cursor - start);
        if (u->cursor > start) {
            XSetForeground(dpy, m->gc, m->col.input);
            XDrawString16(dpy, m->win, m->gc, input_x, base_in,
                          qc + start, u->cursor - start);
        }
        cx = input_x + prew;
        cy = FRAME + (input_h - font_h) / 2;
        if (cy < FRAME + 1) {
            cy = FRAME + 1;
        }
        fill_rect(m, cx, cy, cursor_w, font_h, m->col.sel_bg);
        if (u->cursor < u->qlen) {
            XSetForeground(dpy, m->gc, m->col.sel_fg);
            XDrawString16(dpy, m->win, m->gc, cx, base_in,
                          qc + u->cursor, 1);
        }
        after_x = cx + cursor_w;
        after_w = input_x + input_w - after_x;
        if (u->cursor + 1 < u->qlen && after_w > 0) {
            int cnt = fit_count(m->font, qc + u->cursor + 1,
                                u->qlen - u->cursor - 1, after_w);

            if (cnt > 0) {
                XSetForeground(dpy, m->gc, m->col.input);
                XDrawString16(dpy, m->win, m->gc, after_x, base_in,
                              qc + u->cursor + 1, cnt);
            }
        }
    }

    hdots(m, prompt_x, FRAME + input_h + (sep_h - PIX) / 2,
          (content_right - PAD_X) - prompt_x, PIX, m->col.border);

    has_scroll = u->nfiltered > rows;
    scroll_reserve = has_scroll ? PIX + 6 : 0;
    list_right = content_right - scroll_reserve;
    box_x = content_x;
    box_w = list_right - box_x;
    text_x = box_x + PAD_X;
    text_max = list_right - 6 - text_x;
    if (text_max < 0) {
        text_max = 0;
    }

    for (int r = 0; r < rows; r++) {
        int row_y = list_y0 + r * row_h;
        int base = row_baseline(m, row_y, row_h);
        int idx;
        const Item *it;

        if (u->nfiltered == 0) {
            draw_utf8_fit(m, text_x, base, "no matches", text_max,
                          m->col.border);
            break;
        }
        idx = u->top + r;
        if (idx >= u->nfiltered) {
            break;
        }
        it = &u->items[u->filtered[idx]];
        if (idx == u->selected) {
            pixel_box(m, box_x, row_y + 1, box_w, row_h - 2, PIX,
                      m->col.sel_bg);
            draw_utf8_fit(m, text_x, base, it->text, text_max,
                          m->col.sel_fg);
        } else {
            draw_utf8_fit(m, text_x, base, it->text, text_max, m->col.fg);
        }
    }

    if (has_scroll) {
        int track_x = content_right - PIX;
        int track_top = list_y0 + 4;
        int track_bottom = list_y0 + rows * row_h - 4;
        int track_h = track_bottom - track_top;

        if (track_h > 0) {
            XSetForeground(dpy, m->gc, m->col.border);
            for (int yy = track_top; yy + PIX <= track_bottom;
                 yy += PIX * 2) {
                XFillRectangle(dpy, m->win, m->gc, track_x, yy,
                               PIX, PIX);
            }
            int thumb_h = (int)((long long)track_h * rows / u->nfiltered);
            int denom = u->nfiltered - rows;
            int thumb_y;

            if (thumb_h < PIX * 2) {
                thumb_h = PIX * 2;
            }
            if (thumb_h > track_h) {
                thumb_h = track_h;
            }
            thumb_y = track_top + (denom > 0
                                   ? (int)((long long)(track_h - thumb_h)
                                           * u->top / denom)
                                   : 0);
            fill_rect(m, track_x, thumb_y, PIX, thumb_h, m->col.sel_bg);
        }
    }

    free(qc);
    XFlush(dpy);
}

static void
delete_word_before(Ui *u, int *changed)
{
    int old = u->cursor;

    while (u->cursor > 0 && is_space_cp(u->query[u->cursor - 1])) {
        q_delete_before(u);
    }
    while (u->cursor > 0 && !is_space_cp(u->query[u->cursor - 1])) {
        q_delete_before(u);
    }
    if (u->cursor != old) {
        *changed = 1;
    }
}

static int
handle_keypress(Menu *m, XKeyEvent *kev, char **choice_out)
{
    Ui *u = m->ui;
    char buf[32];
    KeySym ks;
    int ctrl = (kev->state & ControlMask) != 0;
    int alt = (kev->state & Mod1Mask) != 0;
    int super = (kev->state & Mod4Mask) != 0;
    int changed = 0;
    int redraw = 1;

    XLookupString(kev, buf, sizeof(buf), &ks, NULL);

    if (ks == XK_Escape) {
        return 1;
    }

    if (ctrl || alt || super) {
        if (super || (ctrl && alt)) {
            return 0;
        }
        if (alt) {
            if (ks == XK_BackSpace) {
                delete_word_before(u, &changed);
            } else if (ks == XK_Left) {
                while (u->cursor > 0 && is_space_cp(u->query[u->cursor - 1])) {
                    u->cursor--;
                }
                while (u->cursor > 0
                       && !is_space_cp(u->query[u->cursor - 1])) {
                    u->cursor--;
                }
            } else if (ks == XK_Right) {
                while (u->cursor < u->qlen
                       && is_space_cp(u->query[u->cursor])) {
                    u->cursor++;
                }
                while (u->cursor < u->qlen
                       && !is_space_cp(u->query[u->cursor])) {
                    u->cursor++;
                }
            } else {
                return 0;
            }
        } else {
            int c = ctrl_char_from_keysym(ks);

            switch (c) {
            case 'c': case 'g': case '[':
                return 1;
            case 'j': case 'm':
                if (choose_current(u, choice_out)) {
                    return 1;
                }
                return 0;
            case 'u':
                if (u->qlen > 0) {
                    u->qlen = 0;
                    u->cursor = 0;
                    changed = 1;
                }
                break;
            case 'w':
                delete_word_before(u, &changed);
                break;
            case 'a':
                u->cursor = 0;
                break;
            case 'e':
                u->cursor = u->qlen;
                break;
            case 'k':
                if (u->qlen > u->cursor) {
                    u->qlen = u->cursor;
                    changed = 1;
                }
                break;
            case 'd':
                if (u->cursor < u->qlen) {
                    q_delete_at(u);
                    changed = 1;
                }
                break;
            case 'h':
                if (u->cursor > 0) {
                    q_delete_before(u);
                    changed = 1;
                }
                break;
            case 'b':
                if (u->cursor > 0) {
                    u->cursor--;
                }
                break;
            case 'f':
                if (u->cursor < u->qlen) {
                    u->cursor++;
                }
                break;
            case 'p':
                move_sel(u, -1);
                break;
            case 'n':
                move_sel(u, 1);
                break;
            default:
                return 0;
            }
        }
        if (changed) {
            refilter(u);
        }
        menu_sync_height(m);
        menu_draw(m);
        return 0;
    }

    switch (ks) {
    case XK_Return:
    case XK_KP_Enter:
    case XK_Linefeed:
        if (choose_current(u, choice_out)) {
            return 1;
        }
        return 0;
    case XK_BackSpace:
        if (u->cursor > 0) {
            q_delete_before(u);
            changed = 1;
        }
        break;
    case XK_Delete:
    case XK_KP_Delete:
        if (u->cursor < u->qlen) {
            q_delete_at(u);
            changed = 1;
        }
        break;
    case XK_Left:
    case XK_KP_Left:
        if (u->cursor > 0) {
            u->cursor--;
        }
        break;
    case XK_Right:
    case XK_KP_Right:
        if (u->cursor < u->qlen) {
            u->cursor++;
        }
        break;
    case XK_Home:
    case XK_KP_Home:
        u->cursor = 0;
        break;
    case XK_End:
    case XK_KP_End:
        u->cursor = u->qlen;
        break;
    case XK_Up:
    case XK_KP_Up:
        move_sel(u, -1);
        break;
    case XK_Down:
    case XK_KP_Down:
        move_sel(u, 1);
        break;
    case XK_Page_Up:
    case XK_KP_Page_Up: {
        int page = ui_rows_shown(u) - 1;

        move_sel(u, -(page > 0 ? page : 1));
        break;
    }
    case XK_Page_Down:
    case XK_KP_Page_Down: {
        int page = ui_rows_shown(u) - 1;

        move_sel(u, page > 0 ? page : 1);
        break;
    }
    case XK_Tab:
    case XK_ISO_Left_Tab:
    case XK_KP_Tab:
        if (u->nfiltered > 0) {
            int idx = u->selected;
            const char *s;

            if (idx < 0) {
                idx = 0;
            }
            if (idx >= u->nfiltered) {
                idx = u->nfiltered - 1;
            }
            s = u->items[u->filtered[idx]].text;
            u->qlen = 0;
            u->cursor = 0;
            while (*s) {
                uint32_t cp;
                int adv = utf8_decode(s, &cp);

                s += adv;
                if (u->qlen == u->qcap) {
                    u->qcap = u->qcap ? u->qcap * 2 : 64;
                    u->query = xrealloc(u->query,
                                        (size_t)u->qcap * sizeof(uint32_t));
                }
                u->query[u->qlen++] = cp;
            }
            u->cursor = u->qlen;
            changed = 1;
        }
        break;
    default: {
        uint32_t cp = keysym_to_ucs4(ks);

        if (cp >= 0x20 && cp != 0x7f && cp != 0x00a0) {
            q_insert(u, cp);
            changed = 1;
        } else {
            redraw = 0;
        }
        break;
    }
    }

    if (changed) {
        refilter(u);
    }
    if (redraw) {
        menu_sync_height(m);
        menu_draw(m);
    }
    return 0;
}

static int
handle_buttonpress(Menu *m, XButtonEvent *be, char **choice_out)
{
    Ui *u = m->ui;
    int rows = ui_rows_shown(u);
    int list_y0 = FRAME + m->input_h + m->sep_h;

    if (be->button == Button1) {
        if (be->y >= list_y0) {
            int r = (be->y - list_y0) / m->row_h;

            if (r >= 0 && r < rows) {
                int idx = u->top + r;

                if (idx >= 0 && idx < u->nfiltered) {
                    u->selected = idx;
                    if (choose_current(u, choice_out)) {
                        return 1;
                    }
                }
            }
        }
        return 0;
    }
    if (be->button == Button4) {
        move_sel(u, -3);
        menu_draw(m);
    } else if (be->button == Button5) {
        move_sel(u, 3);
        menu_draw(m);
    }
    return 0;
}

static void
menu_loop(Menu *m, char **choice_out)
{
    Display *dpy = m->dpy;

    *choice_out = NULL;
    for (;;) {
        XEvent ev;

        XNextEvent(dpy, &ev);
        switch (ev.type) {
        case Expose:
            if (ev.xexpose.count == 0) {
                menu_draw(m);
            }
            break;
        case KeyPress:
            if (handle_keypress(m, &ev.xkey, choice_out)) {
                return;
            }
            break;
        case ButtonPress:
            if (handle_buttonpress(m, &ev.xbutton, choice_out)) {
                return;
            }
            break;
        case MappingNotify:
            XRefreshKeyboardMapping(&ev.xmapping);
            break;
        default:
            break;
        }
    }
}

static Window
get_active_window(Display *dpy, Window root)
{
    Atom atom = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;
    Window w = None;

    if (XGetWindowProperty(dpy, root, atom, 0, 1, False, XA_WINDOW,
                           &type, &format, &n, &after, &data) == Success
        && data != NULL) {
        if (format == 32 && n >= 1) {
            w = (Window)((unsigned long *)data)[0];
        }
        XFree(data);
    }
    return w;
}

static void
get_workarea(Display *dpy, Window root, int sw, int sh,
             int *wx, int *wy, int *ww, int *wh)
{
    Atom atom = XInternAtom(dpy, "_NET_WORKAREA", False);
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;

    *wx = 0;
    *wy = 0;
    *ww = sw;
    *wh = sh;
    if (XGetWindowProperty(dpy, root, atom, 0, 4, False, XA_CARDINAL,
                           &type, &format, &n, &after, &data) == Success
        && data != NULL) {
        if (format == 32 && n >= 4) {
            unsigned long *v = (unsigned long *)data;

            if (v[2] > 0 && v[3] > 0 && v[0] < (unsigned long)sw
                && v[1] < (unsigned long)sh) {
                *wx = (int)v[0];
                *wy = (int)v[1];
                *ww = (int)v[2];
                *wh = (int)v[3];
            }
        }
        XFree(data);
    }
}

static int
xerror(Display *dpy, XErrorEvent *ee)
{
    (void)dpy;
    (void)ee;
    return 0;
}

static void
menu_close(Menu *m, Window prev_active)
{
    Display *dpy = m->dpy;

    if (dpy == NULL) {
        return;
    }
    XUngrabKeyboard(dpy, CurrentTime);
    if (prev_active != None && prev_active != m->win
        && prev_active != m->root) {
        XWindowAttributes wa;

        if (XGetWindowAttributes(dpy, prev_active, &wa)
            && wa.map_state == IsViewable) {
            XSetInputFocus(dpy, prev_active, RevertToPointerRoot, CurrentTime);
        }
    }
    if (m->win != None) {
        XDestroyWindow(dpy, m->win);
    }
    if (m->gc != None) {
        XFreeGC(dpy, m->gc);
    }
    if (m->font != NULL) {
        XFreeFont(dpy, m->font);
        m->font = NULL;
    }
    XCloseDisplay(dpy);
    m->dpy = NULL;
}

static void
usage(FILE *out, const char *prog)
{
    fprintf(out,
            "usage: %s [options] < items\n"
            "       luckydrun [options]   (or: %s -run [options])\n"
            "\n"
            "options:\n"
            "  -p PROMPT    prompt text\n"
            "  -i           case-insensitive matching (default)\n"
            "  -case, -s    case-sensitive matching\n"
            "  -l N         maximum visible lines (default 10)\n"
            "  -w PX        window width in pixels (default auto)\n"
            "  -fn FONT     X core font (default: 6x13 ISO10646-1)\n"
            "  -nb COLOR    normal background (#RRGGBB)\n"
            "  -nf COLOR    normal foreground (#RRGGBB)\n"
            "  -sb COLOR    selected background (#RRGGBB)\n"
            "  -sf COLOR    selected foreground (#RRGGBB)\n"
            "  -run         read $PATH commands and execute selection\n"
            "  -h           show this help\n",
            prog, prog);
}

static int
parse_int(const char *s, const char *opt, int min)
{
    char *end = NULL;
    long v;

    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < min || v > INT_MAX) {
        fprintf(stderr, "luckydmenu: invalid value for %s: %s\n", opt, s);
        exit(2);
    }
    return (int)v;
}

int
main(int argc, char **argv)
{
    Options opt;
    Ui ui;
    Menu m;
    Display *dpy;
    XFontStruct *font = NULL;
    Window prev_active;
    char *choice = NULL;
    const char *base = strrchr(argv[0], '/');
    const char *font_cand[6];
    int nfont = 0, screen, sw, sh, width, x, y;
    int wx, wy, ww, wh, grab;
    Window root;

    base = base != NULL ? base + 1 : argv[0];
    memset(&opt, 0, sizeof(opt));
    opt.max_lines = 10;
    opt.nb = DEF_NB;
    opt.nf = DEF_NF;
    opt.sb = DEF_SB;
    opt.sf = DEF_SF;
    opt.run_mode = strstr(base, "run") != NULL;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];

        if (!strcmp(a, "-p")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -p requires an argument\n", base);
                return 2;
            }
            opt.prompt = argv[i];
            opt.prompt_set = 1;
        } else if (!strcmp(a, "-i")) {
            opt.case_sensitive = 0;
        } else if (!strcmp(a, "-case") || !strcmp(a, "-s")) {
            opt.case_sensitive = 1;
        } else if (!strcmp(a, "-l")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -l requires an argument\n", base);
                return 2;
            }
            opt.max_lines = parse_int(argv[i], "-l", 1);
        } else if (!strcmp(a, "-w")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -w requires an argument\n", base);
                return 2;
            }
            opt.width = parse_int(argv[i], "-w", 1);
        } else if (!strcmp(a, "-font") || !strcmp(a, "-fn")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: %s requires an argument\n", base, a);
                return 2;
            }
            opt.font = argv[i];
        } else if (!strcmp(a, "-nb")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -nb requires an argument\n", base);
                return 2;
            }
            opt.nb = argv[i];
        } else if (!strcmp(a, "-nf")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -nf requires an argument\n", base);
                return 2;
            }
            opt.nf = argv[i];
        } else if (!strcmp(a, "-sb")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -sb requires an argument\n", base);
                return 2;
            }
            opt.sb = argv[i];
        } else if (!strcmp(a, "-sf")) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -sf requires an argument\n", base);
                return 2;
            }
            opt.sf = argv[i];
        } else if (!strcmp(a, "-run") || !strcmp(a, "--run")) {
            opt.run_mode = 1;
        } else if (!strcmp(a, "-h") || !strcmp(a, "-help")
                   || !strcmp(a, "--help")) {
            usage(stdout, base);
            return 0;
        } else {
            fprintf(stderr, "%s: unknown option '%s'\n", base, a);
            usage(stderr, base);
            return 2;
        }
    }
    if (!opt.prompt_set) {
        opt.prompt = opt.run_mode ? "Run: " : "> ";
    }

    memset(&ui, 0, sizeof(ui));
    ui.max_lines = opt.max_lines;
    ui.case_sensitive = opt.case_sensitive;
    if (opt.run_mode) {
        load_path_items(&ui);
    } else {
        if (isatty(STDIN_FILENO)) {
            fprintf(stderr,
                    "%s: no input on stdin (pipe lines or use luckydrun)\n",
                    base);
            return 2;
        }
        read_stdin_items(&ui);
    }
    ui.filtered = xmalloc((size_t)(ui.nitems ? ui.nitems : 1)
                          * sizeof(int));
    refilter(&ui);

    dpy = XOpenDisplay(NULL);
    if (dpy == NULL) {
        fprintf(stderr, "%s: cannot open display\n", base);
        free_ui(&ui);
        return 2;
    }
    XSetErrorHandler(xerror);
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);
    sw = DisplayWidth(dpy, screen);
    sh = DisplayHeight(dpy, screen);

    memset(&m, 0, sizeof(m));
    m.dpy = dpy;
    m.screen = screen;
    m.root = root;
    m.opt = &opt;
    m.ui = &ui;
    m.col.bg = hexpixel(dpy, opt.nb);
    m.col.fg = hexpixel(dpy, opt.nf);
    m.col.sel_bg = hexpixel(dpy, opt.sb);
    m.col.sel_fg = hexpixel(dpy, opt.sf);
    m.col.border = hexpixel(dpy, DEF_BORDER);
    m.col.prompt = hexpixel(dpy, DEF_PROMPT);
    m.col.input = hexpixel(dpy, DEF_INPUT);

    if (opt.font != NULL && strcmp(opt.font, "6x13") != 0) {
        font_cand[nfont++] = opt.font;
    }
    font_cand[nfont++] = UNICODE_FONT;
    if (opt.font != NULL) {
        font_cand[nfont++] = opt.font;
    }
    font_cand[nfont++] = "6x13";
    font_cand[nfont++] = "fixed";
    for (int i = 0; i < nfont && font == NULL; i++) {
        font = XLoadQueryFont(dpy, font_cand[i]);
    }
    if (font == NULL) {
        fprintf(stderr, "%s: cannot load any X font\n", base);
        XCloseDisplay(dpy);
        free_ui(&ui);
        return 2;
    }
    m.font = font;
    m.font_h = font->ascent + font->descent;
    if (m.font_h < 1) {
        m.font_h = 13;
    }
    m.input_h = m.font_h + 2 * PAD_Y;
    m.row_h = m.font_h + 2 * ROW_PAD_Y;
    m.sep_h = PIX * 3;

    get_workarea(dpy, root, sw, sh, &wx, &wy, &ww, &wh);
    prev_active = get_active_window(dpy, root);

    width = opt.width > 0 ? opt.width : sw / 3;
    if (opt.width <= 0) {
        if (width < 420) {
            width = 420;
        }
        if (width > 720) {
            width = 720;
        }
    }
    if (width > sw - 16) {
        width = sw - 16;
    }
    if (width < 1) {
        width = 1;
    }
    m.w = width;
    m.h = ui_height(&m);
    x = wx + (ww - m.w) / 2;
    if (x < 0) {
        x = 0;
    }
    if (x + m.w > sw) {
        x = sw - m.w;
    }
    if (x < 0) {
        x = 0;
    }
    y = wy + 16;
    if (y + m.h > sh) {
        y = sh - m.h;
    }
    if (y < 0) {
        y = 0;
    }

    {
        XSetWindowAttributes swa;

        memset(&swa, 0, sizeof(swa));
        swa.override_redirect = True;
        swa.background_pixel = m.col.bg;
        swa.border_pixel = 0;
        swa.event_mask = ExposureMask | KeyPressMask | ButtonPressMask
            | StructureNotifyMask;
        m.win = XCreateWindow(dpy, root, x, y, (unsigned int)m.w,
                              (unsigned int)m.h, 0, CopyFromParent,
                              InputOutput, CopyFromParent,
                              CWOverrideRedirect | CWBackPixel
                              | CWBorderPixel | CWEventMask, &swa);
    }
    if (m.win == None) {
        fprintf(stderr, "%s: cannot create window\n", base);
        menu_close(&m, None);
        free_ui(&ui);
        return 2;
    }
    XStoreName(dpy, m.win, "luckydmenu");
    m.gc = XCreateGC(dpy, m.win, 0, NULL);
    if (m.gc == None) {
        fprintf(stderr, "%s: cannot create GC\n", base);
        menu_close(&m, prev_active);
        free_ui(&ui);
        return 2;
    }
    XSetFont(dpy, m.gc, font->fid);

    XMapRaised(dpy, m.win);
    XSetInputFocus(dpy, m.win, RevertToPointerRoot, CurrentTime);
    XSync(dpy, False);
    menu_draw(&m);

    for (int tries = 0; tries < 200; tries++) {
        struct timespec ts = { 0, 10000000 };

        grab = XGrabKeyboard(dpy, m.win, False, GrabModeAsync,
                             GrabModeAsync, CurrentTime);
        if (grab == GrabSuccess || grab != AlreadyGrabbed) {
            break;
        }
        nanosleep(&ts, NULL);
    }
    if (grab != GrabSuccess) {
        fprintf(stderr, "%s: cannot grab keyboard (%d)\n", base, grab);
    }

    menu_loop(&m, &choice);
    menu_close(&m, prev_active);
    free_ui(&ui);

    if (choice == NULL) {
        return 1;
    }
    if (opt.run_mode) {
        const char *shell = getenv("SHELL");
        pid_t pid;

        if (shell == NULL || *shell == '\0') {
            shell = "/bin/sh";
        }
        pid = fork();
        if (pid < 0) {
            perror("luckydmenu: fork");
            free(choice);
            return 2;
        }
        if (pid == 0) {
            execl(shell, shell, "-c", choice, (char *)NULL);
            execl("/bin/sh", "sh", "-c", choice, (char *)NULL);
            perror("luckydmenu: exec");
            _exit(127);
        }
        free(choice);
        return 0;
    }
    puts(choice);
    fflush(stdout);
    free(choice);
    return 0;
}
