#ifndef LUCKYWM_EWMH_H
#define LUCKYWM_EWMH_H

#include <X11/Xlib.h>

void ewmh_init(Display *dpy, Window root, int width, int height,
               int ndesktops, const char **names);

void ewmh_cleanup(void);

void ewmh_set_client_list(const Window *wins, unsigned long count);

void ewmh_set_active_window(Window w);

void ewmh_set_workarea(int x, int y, int w, int h);

void ewmh_set_current_desktop(int desktop);

void ewmh_set_window_desktop(Window w, int desktop);

int ewmh_window_is_dock(Window w);

int ewmh_get_window_strut(Window w, int *left, int *right, int *top, int *bottom);

int ewmh_is_strut_atom(Atom atom);

int ewmh_is_title_atom(Atom atom);

char *ewmh_get_window_title(Window w);

int ewmh_window_is_floating_type(Window w);

int ewmh_window_is_fullscreen(Window w);

void ewmh_set_fullscreen(Window w, int on);

int ewmh_client_message_fullscreen(const XClientMessageEvent *ev, int *action);

#endif
