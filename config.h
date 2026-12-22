/* LuckyWM config. */

#define MODKEY Mod4Mask

/* Window borders */
static const unsigned int borderpx = 2;
static const char *border_active   = "#38aecf";
static const char *border_inactive = "#91cbdb";

/* Gaps */
static const int gaps_out = 8;
static const int gaps_in = 8;

/* Bar: height = 0 disables it */

static const BarConfig bar = {
    .height          = 22,
    .font            = "6x13",
    .padding         = 10,          
    .gap             = 12,          
    .bottom          = 0,
    .pixel_size      = 2,           
    .show_workspaces = 1,
    .show_title      = 1,
    .show_layout     = 1,
    .show_clock      = 1,
    .clock_format    = "%H:%M",
    .fg              = "#93a1a1",
    .bg              = "#002b36",
    .border_fg       = "#586e75",
    .active_fg       = "#002b36",
    .active_bg       = "#38aecf",
    .occupied_fg     = "#eee8d5",
    .title_fg        = "#93a1a1",
    .layout_fg       = "#b58900",
    .clock_fg        = "#93a1a1",
};

/* Workspaces */
static const char *workspace_names[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" };

#define RESIZE_STEP 0.05f

/* Commands */
static const char *termcmd[]  = { "ct", NULL };
static const char *dmenucmd[] = { "luckydrun", NULL };
static const char * const astart_command[] = {
    /* "firefox" */
    /* pipewire */
    /* something */
};

/* Keys */
static const Key keys[] = {
    { MODKEY,             XK_Return, spawn,              { .v = termcmd  } },
    { MODKEY,             XK_d,      spawn,              { .v = dmenucmd } },
    { MODKEY | ShiftMask, XK_Return, zoom,               { 0 } },
    { MODKEY | ShiftMask, XK_f,      togglefullscreen,   { 0 } },
    { MODKEY,             XK_Left,   resizetiled,        { .i = DIR_LEFT  } },
    { MODKEY,             XK_Right,  resizetiled,        { .i = DIR_RIGHT } },
    { MODKEY,             XK_Up,     resizetiled,        { .i = DIR_UP    } },
    { MODKEY,             XK_Down,   resizetiled,        { .i = DIR_DOWN  } },
    { MODKEY | ShiftMask, XK_Left,   movetiled,          { .i = DIR_LEFT  } },
    { MODKEY | ShiftMask, XK_Right,  movetiled,          { .i = DIR_RIGHT } },
    { MODKEY | ShiftMask, XK_Up,     movetiled,          { .i = DIR_UP    } },
    { MODKEY | ShiftMask, XK_Down,   movetiled,          { .i = DIR_DOWN  } },
    { MODKEY,             XK_1,      viewworkspace,      { .i = 0 } },
    { MODKEY,             XK_2,      viewworkspace,      { .i = 1 } },
    { MODKEY,             XK_3,      viewworkspace,      { .i = 2 } },
    { MODKEY,             XK_4,      viewworkspace,      { .i = 3 } },
    { MODKEY,             XK_5,      viewworkspace,      { .i = 4 } },
    { MODKEY,             XK_6,      viewworkspace,      { .i = 5 } },
    { MODKEY,             XK_7,      viewworkspace,      { .i = 6 } },
    { MODKEY,             XK_8,      viewworkspace,      { .i = 7 } },
    { MODKEY,             XK_9,      viewworkspace,      { .i = 8 } },
    { MODKEY,             XK_0,      viewworkspace,      { .i = 9 } },
    { MODKEY | ShiftMask, XK_1,      sendtoworkspace,    { .i = 0 } },
    { MODKEY | ShiftMask, XK_2,      sendtoworkspace,    { .i = 1 } },
    { MODKEY | ShiftMask, XK_3,      sendtoworkspace,    { .i = 2 } },
    { MODKEY | ShiftMask, XK_4,      sendtoworkspace,    { .i = 3 } },
    { MODKEY | ShiftMask, XK_5,      sendtoworkspace,    { .i = 4 } },
    { MODKEY | ShiftMask, XK_6,      sendtoworkspace,    { .i = 5 } },
    { MODKEY | ShiftMask, XK_7,      sendtoworkspace,    { .i = 6 } },
    { MODKEY | ShiftMask, XK_8,      sendtoworkspace,    { .i = 7 } },
    { MODKEY | ShiftMask, XK_9,      sendtoworkspace,    { .i = 8 } },
    { MODKEY | ShiftMask, XK_0,      sendtoworkspace,    { .i = 9 } },
    { MODKEY,             XK_q,      killclient,         { 0 } },
    { MODKEY | ShiftMask, XK_q,      forcekill,          { 0 } },
    { MODKEY | ShiftMask, XK_e,      quit,               { 0 } },
};
