CC      ?= gcc
PKGCONF ?= pkg-config
CFLAGS  ?= -O2 -Wall -Wextra -std=c11 -D_GNU_SOURCE -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE_EXTENDED
NC_CFLAGS := $(shell $(PKGCONF) --cflags ncursesw panelw 2>/dev/null || echo "-DNCURSES_WIDECHAR")
NC_LIBS   := $(shell $(PKGCONF) --libs ncursesw panelw 2>/dev/null || echo "-lpanelw -lncursesw")

PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin
MANDIR  ?= $(PREFIX)/share/man/man1
MAN5DIR ?= $(PREFIX)/share/man/man5

TARGET  := os-desktop
SRCS    := src/main.c \
           src/ui.c \
           src/sysinfo.c \
           src/app_chooser.c \
           src/view_overview.c \
           src/view_files.c \
           src/view_sectools.c \
           src/view_manpages.c \
           src/view_services.c \
           src/view_packages.c \
           src/view_system.c \
           src/view_terminal.c \
           src/view_help.c
OBJS    := $(SRCS:.c=.o)

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(NC_CFLAGS) -o $@ $(OBJS) $(NC_LIBS)

src/%.o: src/%.c src/desktop.h
	$(CC) $(CFLAGS) $(NC_CFLAGS) -c -o $@ $<

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR) $(DESTDIR)$(MAN5DIR)
	install -m 755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)
	ln -sf $(TARGET) $(DESTDIR)$(BINDIR)/desktop-tui
	install -m 755 scripts/tui $(DESTDIR)$(BINDIR)/tui
	install -m 644 man/os-desktop.1 $(DESTDIR)$(MANDIR)/os-desktop.1
	install -m 644 man/desktop-tui.1 $(DESTDIR)$(MANDIR)/desktop-tui.1
	install -m 644 man/os-desktop.conf.5 $(DESTDIR)$(MAN5DIR)/os-desktop.conf.5

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET) $(DESTDIR)$(BINDIR)/desktop-tui $(DESTDIR)$(BINDIR)/tui
	rm -f $(DESTDIR)$(MANDIR)/os-desktop.1 $(DESTDIR)$(MANDIR)/desktop-tui.1
	rm -f $(DESTDIR)$(MAN5DIR)/os-desktop.conf.5

clean:
	rm -f $(OBJS) $(TARGET)
