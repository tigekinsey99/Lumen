# Lumen XInput bridge DLL (cross-compiled with mingw-w64).
#   make          build x64 (and x86 if i686-w64-mingw32-gcc is available)
#   make test     also build the test program(s)
#   make clean

MINGW_PREFIX ?= /opt/homebrew/bin/
CC64 ?= $(MINGW_PREFIX)x86_64-w64-mingw32-gcc
CC32 ?= $(MINGW_PREFIX)i686-w64-mingw32-gcc

HAVE_CC32 := $(shell command -v $(CC32) >/dev/null 2>&1 && echo yes)

CFLAGS  ?= -O2 -Wall -Wextra
# Freestanding: no C runtime, so the DLL imports only KERNEL32 and WS2_32.
CFLAGS  += -D_WIN32_WINNT=0x0600 -fno-ident -ffreestanding -fno-builtin \
           -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-asynchronous-unwind-tables
LDFLAGS += -shared -nostdlib -static -s -Wl,--kill-at -Wl,--enable-stdcall-fixup
LIBS     = -lws2_32 -lkernel32 -lgcc

NAMES  = xinput1_4.dll xinput1_3.dll xinput9_1_0.dll
ARCHES = x64
ifeq ($(HAVE_CC32),yes)
ARCHES += x86
endif

all: $(foreach a,$(ARCHES),$(addprefix out/$(a)/,$(NAMES)))
test: all $(foreach a,$(ARCHES),out/$(a)/xitest.exe)

out/x64/lumen_xinput.dll: xinput_bridge.c xinput_bridge.def | out/x64
	$(CC64) $(CFLAGS) -o $@ xinput_bridge.c xinput_bridge.def $(LDFLAGS) -Wl,-e,DllMain $(LIBS)

out/x86/lumen_xinput.dll: xinput_bridge.c xinput_bridge.def | out/x86
	$(CC32) $(CFLAGS) -o $@ xinput_bridge.c xinput_bridge.def $(LDFLAGS) -Wl,-e,_DllMain@12 $(LIBS)

out/%/xinput1_4.dll: out/%/lumen_xinput.dll
	cp $< $@
out/%/xinput1_3.dll: out/%/lumen_xinput.dll
	cp $< $@
out/%/xinput9_1_0.dll: out/%/lumen_xinput.dll
	cp $< $@

out/x64/xitest.exe: test/xitest.c | out/x64
	$(CC64) -O2 -Wall -static -s -o $@ $<

out/x86/xitest.exe: test/xitest.c | out/x86
	$(CC32) -O2 -Wall -static -s -o $@ $<

out/x64 out/x86:
	mkdir -p $@

clean:
	rm -rf out

.PHONY: all test clean
