#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdlib.h>
#include <string.h>
#include "ewmh.h"

#define WM_NAME "Lucky Window Manager"

static Display *dpy = NULL;
static Window root = None;
static Window checkwin = None;
static int num_desktops = 1;

static Atom a_supported;
static Atom a_wm_check;
static Atom a_wm_name;
static Atom a_client_list;
static Atom a_active_window;
static Atom a_num_desktops;
static Atom a_cur_desktop;
static Atom a_desktop_names;
static Atom a_workarea;
static Atom a_wm_desktop;
static Atom a_utf8_string;
static Atom a_window_type;
static Atom a_window_type_dock;
static Atom a_float_types[11];
static Atom a_net_wm_state;
static Atom a_fullscreen;
static Atom a_strut;
static Atom a_strut_partial;

static int
get_cardinals(Window w, Atom prop, int max, unsigned long *vals)
{
    Atom rtype;
    int rformat, i;
    unsigned long nitems, after;
    unsigned char *data = NULL;

    if (XGetWindowProperty(dpy, w, prop, 0, max, False, XA_CARDINAL,
                           &rtype, &rformat, &nitems, &after, &data) != Success
        || data == NULL) {
        return -1;
    }
    if (rtype != XA_CARDINAL || rformat != 32) {
        XFree(data);
        return -1;
    }
    if ((int)nitems > max) {
        nitems = (unsigned long)max;
    }

    for (i = 0; i < (int)nitems; i++) {
        vals[i] = (unsigned long)((long *)data)[i];
    }
    XFree(data);
    return (int)nitems;
}

void
ewmh_init(Display *d, Window r, int width, int height,
          int ndesktops, const char **names)
{
    Atom supported[16];
    long ndesk;
    long curdesktop = 0;

    dpy = d;
    root = r;
    num_desktops = ndesktops > 0 ? ndesktops : 1;
    ndesk = (long)num_desktops;

    a_supported = XInternAtom(dpy, "_NET_SUPPORTED", False);
    a_wm_check = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
    a_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    a_client_list = XInternAtom(dpy, "_NET_CLIENT_LIST", False);
    a_active_window = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    a_num_desktops = XInternAtom(dpy, "_NET_NUMBER_OF_DESKTOPS", False);
    a_cur_desktop = XInternAtom(dpy, "_NET_CURRENT_DESKTOP", False);
    a_desktop_names = XInternAtom(dpy, "_NET_DESKTOP_NAMES", False);
    a_workarea = XInternAtom(dpy, "_NET_WORKAREA", False);
    a_wm_desktop = XInternAtom(dpy, "_NET_WM_DESKTOP", False);
    a_utf8_string = XInternAtom(dpy, "UTF8_STRING", False);
    a_window_type = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    a_window_type_dock = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
    {
        static const char *float_names[11] = {
            "_NET_WM_WINDOW_TYPE_DIALOG",
            "_NET_WM_WINDOW_TYPE_UTILITY",
            "_NET_WM_WINDOW_TYPE_SPLASH",
            "_NET_WM_WINDOW_TYPE_TOOLBAR",
            "_NET_WM_WINDOW_TYPE_MENU",
            "_NET_WM_WINDOW_TYPE_DROPDOWN_MENU",
            "_NET_WM_WINDOW_TYPE_POPUP_MENU",
            "_NET_WM_WINDOW_TYPE_TOOLTIP",
            "_NET_WM_WINDOW_TYPE_NOTIFICATION",
            "_NET_WM_WINDOW_TYPE_COMBO",
            "_NET_WM_WINDOW_TYPE_DND",
        };
        int i;

        for (i = 0; i < 11; i++) {
            a_float_types[i] = XInternAtom(dpy, float_names[i], False);
        }
    }
    a_net_wm_state = XInternAtom(dpy, "_NET_WM_STATE", False);
    a_fullscreen = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    a_strut = XInternAtom(dpy, "_NET_WM_STRUT", False);
    a_strut_partial = XInternAtom(dpy, "_NET_WM_STRUT_PARTIAL", False);

    checkwin = XCreateSimpleWindow(dpy, root, -1, -1, 1, 1, 0, 0, 0);

    XChangeProperty(dpy, checkwin, a_wm_name, a_utf8_string, 8,
                    PropModeReplace, (const unsigned char *)WM_NAME,
                    (int)strlen(WM_NAME));
    XStoreName(dpy, checkwin, WM_NAME);
    XChangeProperty(dpy, checkwin, a_wm_check, XA_WINDOW, 32,
                    PropModeReplace, (const unsigned char *)&checkwin, 1);

    XChangeProperty(dpy, root, a_wm_check, XA_WINDOW, 32,
                    PropModeReplace, (const unsigned char *)&checkwin, 1);

    supported[0] = a_supported;
    supported[1] = a_wm_check;
    supported[2] = a_wm_name;
    supported[3] = a_client_list;
    supported[4] = a_active_window;
    supported[5] = a_num_desktops;
    supported[6] = a_cur_desktop;
    supported[7] = a_workarea;
    supported[8] = a_window_type;
    supported[9] = a_strut;
    supported[10] = a_strut_partial;
    supported[11] = a_desktop_names;
    supported[12] = a_wm_desktop;
    supported[13] = a_net_wm_state;
    supported[14] = a_fullscreen;
    supported[15] = a_window_type_dock;
    XChangeProperty(dpy, root, a_supported, XA_ATOM, 32,
                    PropModeReplace, (const unsigned char *)supported, 16);

    XChangeProperty(dpy, root, a_num_desktops, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&ndesk, 1);
    XChangeProperty(dpy, root, a_cur_desktop, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&curdesktop, 1);

    if (names != NULL) {
        size_t total = 0, off = 0;
        int i;
        char *buf;

        for (i = 0; i < num_desktops; i++) {
            total += strlen(names[i] != NULL ? names[i] : "") + 1;
        }
        buf = malloc(total);
        if (buf != NULL) {
            for (i = 0; i < num_desktops; i++) {
                const char *s = names[i] != NULL ? names[i] : "";
                size_t len = strlen(s) + 1;
                memcpy(buf + off, s, len);
                off += len;
            }
            XChangeProperty(dpy, root, a_desktop_names, a_utf8_string, 8,
                            PropModeReplace, (const unsigned char *)buf,
                            (int)total);
            free(buf);
        }
    }

    ewmh_set_workarea(0, 0, width, height);
    ewmh_set_client_list(NULL, 0);
    ewmh_set_active_window(None);
}

void
ewmh_cleanup(void)
{
    if (dpy == NULL) {
        return;
    }

    XDeleteProperty(dpy, root, a_supported);
    XDeleteProperty(dpy, root, a_wm_check);
    XDeleteProperty(dpy, root, a_client_list);
    XDeleteProperty(dpy, root, a_active_window);
    XDeleteProperty(dpy, root, a_num_desktops);
    XDeleteProperty(dpy, root, a_cur_desktop);
    XDeleteProperty(dpy, root, a_desktop_names);
    XDeleteProperty(dpy, root, a_workarea);

    if (checkwin != None) {
        XDestroyWindow(dpy, checkwin);
        checkwin = None;
    }
    XFlush(dpy);
}

void
ewmh_set_client_list(const Window *wins, unsigned long count)
{
    Window dummy = None;

    if (dpy == NULL) {
        return;
    }

    XChangeProperty(dpy, root, a_client_list, XA_WINDOW, 32,
                    PropModeReplace,
                    (const unsigned char *)(wins != NULL ? wins : &dummy),
                    (int)count);
    XFlush(dpy);
}

void
ewmh_set_active_window(Window w)
{
    if (dpy == NULL) {
        return;
    }

    XChangeProperty(dpy, root, a_active_window, XA_WINDOW, 32,
                    PropModeReplace, (const unsigned char *)&w, 1);
    XFlush(dpy);
}

void
ewmh_set_workarea(int x, int y, int w, int h)
{
    unsigned long *workarea;
    int i;

    if (dpy == NULL) {
        return;
    }

    workarea = calloc((size_t)num_desktops * 4, sizeof(unsigned long));
    if (workarea == NULL) {
        return;
    }
    for (i = 0; i < num_desktops; i++) {
        workarea[i * 4 + 0] = (unsigned long)x;
        workarea[i * 4 + 1] = (unsigned long)y;
        workarea[i * 4 + 2] = (unsigned long)w;
        workarea[i * 4 + 3] = (unsigned long)h;
    }
    XChangeProperty(dpy, root, a_workarea, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)workarea,
                    num_desktops * 4);
    free(workarea);
    XFlush(dpy);
}

void
ewmh_set_current_desktop(int desktop)
{
    long d = (long)desktop;

    if (dpy == NULL) {
        return;
    }

    XChangeProperty(dpy, root, a_cur_desktop, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&d, 1);
    XFlush(dpy);
}

void
ewmh_set_window_desktop(Window w, int desktop)
{
    long d = (long)desktop;

    if (dpy == NULL) {
        return;
    }

    XChangeProperty(dpy, w, a_wm_desktop, XA_CARDINAL, 32,
                    PropModeReplace, (const unsigned char *)&d, 1);
}

int
ewmh_window_is_dock(Window w)
{
    Atom rtype;
    int rformat, isdock = 0;
    unsigned long nitems, after, i;
    unsigned char *data = NULL;

    if (dpy == NULL) {
        return 0;
    }

    if (XGetWindowProperty(dpy, w, a_window_type, 0, 8, False, XA_ATOM,
                           &rtype, &rformat, &nitems, &after, &data) != Success
        || data == NULL) {
        return 0;
    }
    if (rtype == XA_ATOM && rformat == 32) {
        for (i = 0; i < nitems; i++) {
            if (((Atom *)data)[i] == a_window_type_dock) {
                isdock = 1;
                break;
            }
        }
    }
    XFree(data);
    return isdock;
}

int
ewmh_get_window_strut(Window w, int *left, int *right, int *top, int *bottom)
{
    unsigned long vals[12];
    int n;

    if (dpy == NULL) {
        return 0;
    }

    n = get_cardinals(w, a_strut_partial, 12, vals);
    if (n < 4) {
        n = get_cardinals(w, a_strut, 4, vals);
    }
    if (n < 4) {
        return 0;
    }

    *left = (int)vals[0];
    *right = (int)vals[1];
    *top = (int)vals[2];
    *bottom = (int)vals[3];
    return 1;
}

int
ewmh_is_strut_atom(Atom atom)
{
    return atom == a_strut || atom == a_strut_partial;
}

int
ewmh_is_title_atom(Atom atom)
{
    return atom == a_wm_name || atom == XA_WM_NAME;
}

char *
ewmh_get_window_title(Window w)
{
    Atom rtype;
    int rformat;
    unsigned long nitems, after;
    unsigned char *data = NULL;
    char *res, *name = NULL;

    if (dpy == NULL) {
        return NULL;
    }

    if (XGetWindowProperty(dpy, w, a_wm_name, 0, 1024, False, AnyPropertyType,
                           &rtype, &rformat, &nitems, &after, &data) == Success
        && data != NULL) {
        if (rformat == 8 && nitems > 0) {
            res = malloc((size_t)nitems + 1);
            if (res != NULL) {
                memcpy(res, data, (size_t)nitems);
                res[nitems] = '\0';
                XFree(data);
                return res;
            }
        }
        XFree(data);
    }

    if (XFetchName(dpy, w, &name) && name != NULL) {
        return name;
    }
    return NULL;
}

int
ewmh_window_is_floating_type(Window w)
{
    Atom rtype;
    int rformat, i, res = 0;
    unsigned long nitems, after, k;
    unsigned char *data = NULL;

    if (dpy == NULL) {
        return 0;
    }
    if (XGetWindowProperty(dpy, w, a_window_type, 0, 8, False, XA_ATOM,
                           &rtype, &rformat, &nitems, &after, &data) != Success
        || data == NULL) {
        return 0;
    }
    if (rtype == XA_ATOM && rformat == 32) {
        for (k = 0; k < nitems && !res; k++) {
            Atom t = ((Atom *)data)[k];

            for (i = 0; i < 11; i++) {
                if (t == a_float_types[i]) {
                    res = 1;
                    break;
                }
            }
        }
    }
    XFree(data);
    return res;
}

int
ewmh_window_is_fullscreen(Window w)
{
    Atom rtype;
    int rformat, res = 0;
    unsigned long nitems, after, i;
    unsigned char *data = NULL;

    if (dpy == NULL) {
        return 0;
    }
    if (XGetWindowProperty(dpy, w, a_net_wm_state, 0, 64, False, XA_ATOM,
                           &rtype, &rformat, &nitems, &after, &data) != Success
        || data == NULL) {
        return 0;
    }
    if (rtype == XA_ATOM && rformat == 32) {
        for (i = 0; i < nitems; i++) {
            if (((Atom *)data)[i] == a_fullscreen) {
                res = 1;
                break;
            }
        }
    }
    XFree(data);
    return res;
}

void
ewmh_set_fullscreen(Window w, int on)
{
    Atom rtype;
    int rformat, i, n = 0, has = 0;
    unsigned long nitems, after;
    unsigned char *data = NULL;
    Atom *states = NULL, *next;

    if (dpy == NULL) {
        return;
    }
    if (XGetWindowProperty(dpy, w, a_net_wm_state, 0, 64, False, XA_ATOM,
                           &rtype, &rformat, &nitems, &after, &data) == Success
        && data != NULL) {
        if (rtype == XA_ATOM && rformat == 32) {
            states = (Atom *)data;
            n = (int)nitems;
            for (i = 0; i < n; i++) {
                if (states[i] == a_fullscreen) {
                    has = 1;
                    break;
                }
            }
        } else {
            XFree(data);
            data = NULL;
        }
    }
    if (on && !has) {
        next = malloc((size_t)(n + 1) * sizeof(Atom));
        if (next != NULL) {
            for (i = 0; i < n; i++) {
                next[i] = states[i];
            }
            next[n++] = a_fullscreen;
            XChangeProperty(dpy, w, a_net_wm_state, XA_ATOM, 32,
                            PropModeReplace, (const unsigned char *)next, n);
            free(next);
        }
    } else if (!on && has) {
        next = malloc((size_t)(n > 0 ? n : 1) * sizeof(Atom));
        if (next != NULL) {
            int k = 0;

            for (i = 0; i < n; i++) {
                if (states[i] != a_fullscreen) {
                    next[k++] = states[i];
                }
            }
            if (k > 0) {
                XChangeProperty(dpy, w, a_net_wm_state, XA_ATOM, 32,
                                PropModeReplace,
                                (const unsigned char *)next, k);
            } else {
                XDeleteProperty(dpy, w, a_net_wm_state);
            }
            free(next);
        }
    }
    if (data != NULL) {
        XFree(data);
    }
    XFlush(dpy);
}

int
ewmh_client_message_fullscreen(const XClientMessageEvent *ev, int *action)
{
    if (dpy == NULL || ev == NULL || ev->message_type != a_net_wm_state
        || ev->format != 32) {
        return 0;
    }
    if ((Atom)ev->data.l[1] != a_fullscreen
        && (Atom)ev->data.l[2] != a_fullscreen) {
        return 0;
    }
    if (action != NULL) {
        *action = (int)ev->data.l[0];
    }
    return 1;
}
