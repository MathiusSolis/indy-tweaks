# IndyTweaks: build with the i686 MinGW-w64 toolchain (Arch/CachyOS: pacman -S mingw-w64-gcc)
CC      = i686-w64-mingw32-gcc
CFLAGS  = -O2 -Wall -Wextra
LDFLAGS = -shared -s -static-libgcc

VERSION = 0.2

all: IndyTweaks.asi

IndyTweaks.asi: src/indytweaks.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

dist: IndyTweaks.asi
	@mkdir -p dist
	python3 -c "import zipfile; z=zipfile.ZipFile('dist/IndyTweaks-$(VERSION).zip','w',zipfile.ZIP_DEFLATED); [z.write(f) for f in ('IndyTweaks.asi','IndyTweaks.ini','README.md','README.es.md','LICENSE')]; z.close()"

clean:
	rm -rf IndyTweaks.asi dist

.PHONY: all dist clean
