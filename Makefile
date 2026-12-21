CC      ?= cc
PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin

CFLAGS  ?= -O3 -march=native -flto -pipe -fomit-frame-pointer -fno-plt \
           -fno-semantic-interposition -Wall -Wextra
LDFLAGS ?= -flto -Wl,-O1,--as-needed
LDLIBS  += -lX11

SRC    := luckwm.c ewmh.c
OBJ    := $(SRC:.c=.o)
BIN    := luckwm
DMENU  := luckydmenu
DRUN   := luckydrun

all: $(BIN) $(DMENU) $(DRUN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)

$(DMENU): luckydmenu.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

$(DRUN): $(DMENU)
	ln -sf $(DMENU) $@

%.o: %.c config.h ewmh.h
	$(CC) $(CFLAGS) -c -o $@ $<

install: all
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(BIN) $(DESTDIR)$(BINDIR)/$(BIN)
	install -m 0755 $(DMENU) $(DESTDIR)$(BINDIR)/$(DMENU)
	ln -sf $(DMENU) $(DESTDIR)$(BINDIR)/$(DRUN)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(BIN) \
	      $(DESTDIR)$(BINDIR)/$(DMENU) $(DESTDIR)$(BINDIR)/$(DRUN)

clean:
	rm -f $(BIN) $(OBJ) $(DMENU) $(DRUN)

.PHONY: all install uninstall clean
