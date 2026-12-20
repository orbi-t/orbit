TITLE := ORBIT Native Test
VERSION := 1.00
TITLE_ID := ORBT00001
CONTENT_ID := IV0000-ORBT00001_00-ORBITNATIVETEST01

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
PROJDIR := $(shell basename $(CURDIR))
COMMONDIR := $(TOOLCHAIN)/samples/_common
INTDIR := build

CFILES := $(wildcard src/*.c)
CPPFILES := $(wildcard src/*.cpp)
COMMONFILES := $(wildcard $(COMMONDIR)/*.cpp)
OBJS := $(patsubst src/%.c,$(INTDIR)/%.o,$(CFILES)) \
        $(patsubst src/%.cpp,$(INTDIR)/%.o,$(CPPFILES)) \
        $(patsubst $(COMMONDIR)/%.cpp,$(INTDIR)/common_%.o,$(COMMONFILES))

CFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -I$(COMMONDIR)
CXXFLAGS := $(CFLAGS) -std=c++11 -isystem $(TOOLCHAIN)/include/c++/v1
LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib -lc -lkernel -lc++ -lSceVideoOut -lSceSysmodule $(TOOLCHAIN)/lib/crt1.o

CC := $(TOOLCHAIN)/bin/linux/clang
CXX := $(TOOLCHAIN)/bin/linux/clang++
LD := $(TOOLCHAIN)/bin/linux/ld.lld

.PHONY: all clean check
all: eboot.bin

check:
	@test -n "$(OO_PS4_TOOLCHAIN)" || (echo "Set OO_PS4_TOOLCHAIN first"; exit 1)
	@test -x "$(CC)" || (echo "OpenOrbis clang not found: $(CC)"; exit 1)
	@test -f "$(COMMONDIR)/graphics.cpp" || (echo "OpenOrbis graphics sample support missing"; exit 1)

$(INTDIR):
	mkdir -p $(INTDIR)

$(INTDIR)/%.o: src/%.cpp | $(INTDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(INTDIR)/%.o: src/%.c | $(INTDIR)
	$(CC) $(CFLAGS) -o $@ $<

$(INTDIR)/common_%.o: $(COMMONDIR)/%.cpp | $(INTDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

eboot.bin: check $(OBJS)
	$(LD) $(OBJS) -o $(INTDIR)/orbit.elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/linux/create-fself -in=$(INTDIR)/orbit.elf -out=$(INTDIR)/orbit.oelf --eboot "eboot.bin" --paid 0x3800000000000011

clean:
	rm -rf $(INTDIR) eboot.bin
