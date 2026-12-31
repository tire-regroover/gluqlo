CXX?=g++
FONTDIR=$(DESTDIR)/usr/share/gluqlo
DATE_FONT_PATH=/usr/share/gluqlo/ChakraPetch-Bold.ttf
DATE_FONT_INSTALL_PATH=$(FONTDIR)/ChakraPetch-Bold.ttf
DATE_FONT_PRIMARY_PATH=/usr/share/gluqlo/Audiowide-Regular.ttf
DATE_FONT_PRIMARY_INSTALL_PATH=$(FONTDIR)/Audiowide-Regular.ttf
# Build version: git describe when a checkout is available (e.g. 1.2.8 exactly
# on the release tag, 1.2.8-11-g609009b between releases, -dirty with local
# edits); tarball/no-git builds fall back to GLUQLO_VERSION in src/gluqlo.h.
# Android tags are excluded so the desktop line is always described.
GIT_VERSION=$(shell git describe --tags --match 'v[0-9]*' --exclude '*android*' --dirty 2>/dev/null | sed 's/^v//')
VERSION_FLAGS=$(if $(GIT_VERSION),-DGLUQLO_VERSION='"$(GIT_VERSION)"',)
# Source files use C++ features (bool, mixed declarations), so compile with -x c++.
CXXFLAGS?=-O2
CXXFLAGS+=-Wall -MMD -MP $(VERSION_FLAGS) $(shell pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo) \
	-DFONT='"$(FONTDIR)/gluqlo.ttf"' -DDATE_FONT_PATH='"$(DATE_FONT_PATH)"' -DDATE_FONT_PRIMARY_PATH='"$(DATE_FONT_PRIMARY_PATH)"'
LDFLAGS=$(shell pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm

SRCS=src/gluqlo.c src/menu.c src/effect_info.c src/gfx_primitives.c src/scene_core.c src/ships_battles.c \
	src/hill_events_01.c src/hill_events_02.c src/sky_events_01.c \
	src/sky_events_02.c src/backdrop.c src/clock_render.c src/scene_gallery.c src/life_gallery.c \
	src/retro_gallery.c src/trees_gallery.c src/trees_2d.c src/trees_3d.c src/fish_gallery.c \
	src/fish_photo.c src/moon_gallery.c src/i18n.c
OBJS=$(SRCS:.c=.o)
DEPS=$(OBJS:.o=.d)

# Translations: .po (human-editable) compiled to .mo (runtime binary).
# English is the built-in fallback; only non-English locales ship a .mo.
# The compiled .mo files are committed, so msgfmt (gettext) is only needed
# when a .po is actually newer than its .mo — a fresh checkout or a box
# without gettext still builds, using the shipped catalogues as-is.
PO_FILES=$(wildcard translations/*.po)
MO_FILES=$(PO_FILES:.po=.mo)
STALE_MO=$(shell for po in $(PO_FILES); do mo=$${po%.po}.mo; \
	if [ ! -f "$$mo" ] || [ "$$po" -nt "$$mo" ]; then echo $$mo; fi; done)

all: gluqlo translations

translations: $(STALE_MO)
	@touch $(MO_FILES)

translations/%.mo: translations/%.po
	@if command -v msgfmt >/dev/null 2>&1; then \
		msgfmt -o $@ $<; \
	elif [ -f $@ ]; then \
		echo "warning: msgfmt not found (install gettext to rebuild translations); using the committed $@"; \
		touch $@; \
	elif git checkout -- $@ >/dev/null 2>&1; [ -f $@ ]; then \
		echo "warning: msgfmt not found; restored the committed $@ from git"; \
		touch $@; \
	else \
		echo "error: msgfmt not found and no committed $@ to fall back on; install gettext"; \
		exit 1; \
	fi

test: gluqlo
	$(CXX) $(CXXFLAGS) dev/tools/test_effect_info.cpp $(filter-out src/gluqlo.o src/menu.o,$(OBJS)) -o dev/tools/test_effect_info $(LDFLAGS)
	SDL_VIDEODRIVER=dummy dev/tools/test_effect_info
	python3 dev/tools/gen_effect_info.py --check
	python3 dev/tools/test_diagnostics.py
	$(CXX) -std=c++11 -O2 -Wall -o dev/tools/test_fling_physics dev/tools/test_fling_physics.cpp -lm
	dev/tools/test_fling_physics
	mkdir -p dev/build/scene_step
	objcopy --redefine-sym main=gluqlo_main src/gluqlo.o dev/build/scene_step/gluqlo_nomain.o
	$(CXX) $(CXXFLAGS) dev/tools/test_scene_step.cpp dev/build/scene_step/gluqlo_nomain.o $(filter-out src/gluqlo.o,$(OBJS)) -o dev/tools/test_scene_step $(LDFLAGS)
	SDL_VIDEODRIVER=dummy dev/tools/test_scene_step
	$(CXX) $(CXXFLAGS) dev/tools/test_cine_ttf.cpp dev/build/scene_step/gluqlo_nomain.o $(filter-out src/gluqlo.o src/retro_gallery.o,$(OBJS)) -o dev/tools/test_cine_ttf $(LDFLAGS)
	SDL_VIDEODRIVER=dummy dev/tools/test_cine_ttf
	python3 dev/tools/test_cli_docs.py

gluqlo: $(OBJS)
	$(CXX) -o gluqlo $(OBJS) $(LDFLAGS)

# The retro scenes' font is embedded in the binary: regenerate the header
# whenever the TTF is newer (after dev/font/tools/gen_cine_ttf.py).
src/cine_ttf_data.inc: assets/LSpaceCine5x7.ttf dev/font/tools/embed_cine_ttf.py
	python3 dev/font/tools/embed_cine_ttf.py

src/retro_gallery.o: src/cine_ttf_data.inc

%.o: %.c src/gluqlo.h
	$(CXX) -x c++ $(CXXFLAGS) -c $< -o $@

-include $(DEPS)

install:
	strip gluqlo
	install -o root -m 0755 -D gluqlo $(DESTDIR)/usr/libexec/xscreensaver/gluqlo
	ln -sf /usr/libexec/xscreensaver/gluqlo $(DESTDIR)/usr/local/bin/gluqlo
	install -o root -m 0644 -D assets/gluqlo.ttf $(FONTDIR)/gluqlo.ttf
	install -o root -m 0644 -D assets/ChakraPetch-Bold.ttf $(DATE_FONT_INSTALL_PATH)
	install -o root -m 0644 -D assets/ChakraPetch-OFL.txt $(FONTDIR)/ChakraPetch-OFL.txt
	install -o root -m 0644 -D assets/Audiowide-Regular.ttf $(DATE_FONT_PRIMARY_INSTALL_PATH)
	install -o root -m 0644 -D assets/Audiowide-OFL.txt $(FONTDIR)/Audiowide-OFL.txt
	install -o root -m 0644 -D assets/gluqlo.png $(DESTDIR)/usr/share/pixmaps/gluqlo.png
	install -o root -m 0644 -D assets/gluqlo.xml $(DESTDIR)/usr/share/xscreensaver/config/gluqlo.xml
	install -o root -m 0644 -D assets/gluqlo.desktop $(DESTDIR)/usr/share/applications/screensavers/gluqlo.desktop
	install -o root -m 0644 -D assets/gluqlo.1 $(DESTDIR)/usr/share/man/man1/gluqlo.1
	gzip -f $(DESTDIR)/usr/share/man/man1/gluqlo.1
	install -o root -m 0644 -D assets/gluqlo.bash $(DESTDIR)/usr/share/bash-completion/completions/gluqlo
	install -o root -m 0644 -D assets/_gluqlo $(DESTDIR)/usr/share/zsh/site-functions/_gluqlo
	install -o root -m 0644 -D assets/LSpaceCine5x7.ttf $(FONTDIR)/LSpaceCine5x7.ttf
	for mo in $(MO_FILES); do \
		lang=$$(basename $$mo .mo); \
		install -o root -m 0644 -D $$mo $(FONTDIR)/locale/$$lang.mo; \
	done

uninstall:
	rm -f $(DESTDIR)/usr/share/xscreensaver/config/gluqlo.xml $(DESTDIR)/usr/share/applications/screensavers/gluqlo.desktop \
		$(DESTDIR)/usr/libexec/xscreensaver/gluqlo $(FONTDIR)/gluqlo.ttf $(DATE_FONT_INSTALL_PATH) \
		$(FONTDIR)/ChakraPetch-OFL.txt $(DATE_FONT_PRIMARY_INSTALL_PATH) $(FONTDIR)/Audiowide-OFL.txt $(DESTDIR)/usr/share/pixmaps/gluqlo.png \
		$(FONTDIR)/LSpaceCine5x7.ttf \
		$(DESTDIR)/usr/share/man/man1/gluqlo.1.gz \
		$(DESTDIR)/usr/share/bash-completion/completions/gluqlo $(DESTDIR)/usr/share/zsh/site-functions/_gluqlo \
		$(DESTDIR)/usr/local/bin/gluqlo

clean:
	rm -f gluqlo $(OBJS) $(DEPS) dev/tools/test_effect_info dev/tools/test_effect_info.d dev/tools/test_fling_physics dev/tools/test_scene_step dev/tools/test_scene_step.d dev/tools/test_cine_ttf dev/tools/test_cine_ttf.d dev/build/scene_step/gluqlo_nomain.o
	@# The .mo catalogues are committed build artifacts for boxes without
	@# gettext (e.g. a Raspberry Pi); clean must not delete them.
