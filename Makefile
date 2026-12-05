# XMB para PS2 (alfa). Precisa de PS2DEV/PS2SDK/GSKIT no ambiente (ps2dev v2.0.0).
EE_BIN = xmb.elf
EE_OBJS = src/main.o src/video.o src/gfx.o src/procgen.o src/storage.o src/input.o src/audio.o src/xmb.o src/intro.o src/boot.o src/ps1.o src/ps2g.o src/apps.o src/kv.o src/loader_elf.o \
          $(patsubst %.c,%.o,$(wildcard src/irx/*.c))
EE_INCS += -Isrc -I$(GSKIT)/include
EE_CFLAGS += -std=gnu11 -O2 -w
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS += -laudsrv -lfileXio -lmc -lpatches -lgskit -ldmakit -lpadx -ldebug -lm

all: $(EE_BIN)

# mini-ELF residente (0x90000) embutido no programa, como o loader do wLaunchELF
loader/loader.elf: loader/loader.c loader/Makefile
	$(MAKE) -C loader
src/loader_elf.c: loader/loader.elf
	$(PS2SDK)/bin/bin2c $< $@ loader_elf

clean:
	rm -f $(EE_BIN) src/*.o src/irx/*.o src/loader_elf.c
	$(MAKE) -C loader clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
