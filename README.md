# LuckyWM

Minimal X11 tiling window manager in pure C with a built-in bar and a dmenu-like launcher (`luckydmenu` / `luckydrun`).

## Build

    make

## Install

    sudo make install

## Run

    luckwm

## Config

Edit `config.h` and rebuild. Bindings in the default config:

- `Super+Return` — terminal
- `Super+d` — launcher
- `Super+Shift+Return` — zoom
- `Super+Shift+f` — fullscreen
- `Super+arrows` / `Super+Shift+arrows` — resize / move
- `Super+1..5` / `Super+Shift+1..5` — switch / send to workspace
- `Super+q` — kill client, `Super+Shift+q` — force kill, `Super+Shift+e` — quit

## Requirements

- Xlib (`libx11-dev`)
