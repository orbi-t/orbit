TITLE := ORBIT
VERSION := 01.04
TITLE_ID := ORBT00001
CONTENT_ID := IV0000-ORBT00001_00-ORBIT00000000001

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
COMMONDIR := $(TOOLCHAIN)/samples/_common
INTDIR := build
SCE_SYSDIR := sce_sys
SCE_MODULEDIR := sce_module
PKG_TOOL := $(TOOLCHAIN)/bin/linux/PkgTool.Core
CREATE_FSELF := $(TOOLCHAIN)/bin/linux/create-fself
CREATE_GP4 := $(TOOLCHAIN)/bin/linux/create-gp4
LIBC_MODULE := $(TOOLCHAIN)/src/modules/libc.prx
FIOS_MODULE := $(TOOLCHAIN)/src/modules/libSceFios2.prx
RIGHT_MODULE := $(TOOLCHAIN)/src/modules/right.sprx

CFILES := $(wildcard src/*.c)
CPPFILES := $(wildcard src/*.cpp)
COMMONFILES := $(wildcard $(COMMONDIR)/*.cpp)
OBJS := $(patsubst src/%.c,$(INTDIR)/%.o,$(CFILES)) \
        $(patsubst src/%.cpp,$(INTDIR)/%.o,$(CPPFILES)) \
        $(patsubst $(COMMONDIR)/%.cpp,$(INTDIR)/common_%.o,$(COMMONFILES))

CFLAGS := --target=x86_64-pc-freebsd12-elf -D_BSD_SOURCE -fPIC -funwind-tables -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -I$(COMMONDIR)
CXXFLAGS := $(CFLAGS) -std=c++11 -isystem $(TOOLCHAIN)/include/c++/v1
LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib -lc -lkernel -lc++ -lSceVideoOut -lSceSysmodule -lSceFreeType -lSceNet -lSceSsl -lSceHttp -lScePad -lSceUserService $(TOOLCHAIN)/lib/crt1.o

CC := clang-18
CXX := clang++-18
LD := ld.lld-18

.PHONY: all pkg clean check
all: pkg

check:
	@test -n "$(OO_PS4_TOOLCHAIN)" || (echo "Set OO_PS4_TOOLCHAIN first"; exit 1)
	@command -v "$(CC)" >/dev/null || (echo "OpenOrbis clang not found: $(CC)"; exit 1)
	@command -v "$(LD)" >/dev/null || (echo "OpenOrbis linker not found: $(LD)"; exit 1)
	@test -x "$(CREATE_FSELF)" || (echo "create-fself not found: $(CREATE_FSELF)"; exit 1)
	@test -x "$(CREATE_GP4)" || (echo "create-gp4 not found: $(CREATE_GP4)"; exit 1)
	@test -x "$(PKG_TOOL)" || (echo "PkgTool.Core not found: $(PKG_TOOL)"; exit 1)
	@test -f "$(COMMONDIR)/graphics.cpp" || (echo "OpenOrbis graphics sample support missing"; exit 1)
	@test -f "$(LIBC_MODULE)" || (echo "OpenOrbis libc.prx not found: $(LIBC_MODULE)"; exit 1)
	@test -f "$(FIOS_MODULE)" || (echo "OpenOrbis libSceFios2.prx not found: $(FIOS_MODULE)"; exit 1)
	@test -f "$(RIGHT_MODULE)" || (echo "OpenOrbis right.sprx not found: $(RIGHT_MODULE)"; exit 1)

$(INTDIR):
	mkdir -p $(INTDIR)

$(SCE_SYSDIR):
	mkdir -p $(SCE_SYSDIR)

$(SCE_MODULEDIR):
	mkdir -p $(SCE_MODULEDIR)

$(INTDIR)/%.o: src/%.cpp | $(INTDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(INTDIR)/%.o: src/%.c | $(INTDIR)
	$(CC) $(CFLAGS) -o $@ $<

$(INTDIR)/common_%.o: $(COMMONDIR)/%.cpp | $(INTDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

sce_sys/param.sfo: Makefile | $(SCE_SYSDIR) check
	$(PKG_TOOL) sfo_new $@
	$(PKG_TOOL) sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKG_TOOL) sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKG_TOOL) sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(PKG_TOOL) sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(PKG_TOOL) sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKG_TOOL) sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKG_TOOL) sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKG_TOOL) sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKG_TOOL) sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKG_TOOL) sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

sce_module/libc.prx: $(LIBC_MODULE) | $(SCE_MODULEDIR) check
	cp $< $@

sce_module/libSceFios2.prx: $(FIOS_MODULE) | $(SCE_MODULEDIR) check
	cp $< $@

sce_sys/about/right.sprx: $(RIGHT_MODULE) | check
	mkdir -p $(dir $@)
	cp $< $@

eboot.bin: check $(OBJS)
	$(LD) $(OBJS) -o $(INTDIR)/orbit.elf $(LDFLAGS)
	$(CREATE_FSELF) -in=$(INTDIR)/orbit.elf -out=$(INTDIR)/orbit.oelf --eboot "eboot.bin" --paid 0x3800000000000011

pkg.gp4: eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx
	$(CREATE_GP4) -out $@ --content-id=$(CONTENT_ID) --files "$^"

$(CONTENT_ID).pkg: pkg.gp4 check
	$(PKG_TOOL) pkg_build $< .

pkg: $(CONTENT_ID).pkg

clean:
	rm -rf $(INTDIR) eboot.bin pkg.gp4 "$(CONTENT_ID).pkg" $(SCE_SYSDIR)/param.sfo $(SCE_SYSDIR)/about $(SCE_MODULEDIR)
