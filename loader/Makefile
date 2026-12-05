# loader.elf: linkado em 0x90000, pilha propria em 0xF0000 (a imagem com newlib passa de 200 KB; tudo fica abaixo de 0x100000)
LOADADDR  = 0x90000
STACKADDR = 0xF0000
STACKSIZE = 0x08000
EE_BIN = loader.elf
EE_OBJS = loader.o
EE_CFLAGS += -G0 -O2 -Wall -ffunction-sections -fdata-sections
EE_LDFLAGS += -Wl,--gc-sections -Wl,-Ttext -Wl,$(LOADADDR) -s -Wl,--defsym -Wl,_stack_size=$(STACKSIZE) -Wl,--defsym -Wl,_stack=$(STACKADDR)
EE_LIBS += -lfileXio -lpatches -ldebug
all: $(EE_BIN)
clean:
	rm -f $(EE_OBJS) $(EE_BIN)
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
