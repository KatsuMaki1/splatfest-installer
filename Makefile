TARGET := SplatfestInstaller

DEVKITPRO ?= /opt/devkitpro
DEVKITPPC ?= $(DEVKITPRO)/devkitPPC
WUT_ROOT  ?= $(DEVKITPRO)/wut
PORTLIBS  := $(DEVKITPRO)/portlibs
CXX       := $(DEVKITPPC)/bin/powerpc-eabi-g++

MACHDEP  := -mcpu=750 -meabi -mhard-float
CXXFLAGS := -g -O2 -Wall -Wno-misleading-indentation -std=c++17 $(MACHDEP) -DESPRESSO -D__WIIU__ -D__WUT__ \
            -I$(PORTLIBS)/wiiu/include -I$(PORTLIBS)/wiiu/include/SDL2 -I$(PORTLIBS)/ppc/include \
            -I$(WUT_ROOT)/include -I$(WUT_ROOT)/usr/include
LDFLAGS  := -specs=$(WUT_ROOT)/share/wut.specs $(MACHDEP) -L$(PORTLIBS)/wiiu/lib -L$(PORTLIBS)/ppc/lib -L$(WUT_ROOT)/lib
LIBS     := -lSDL2_ttf -lSDL2 -lharfbuzz -lfreetype -lpng16 -lbz2 -lbrotlidec -lbrotlicommon \
            -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lwut -lm

all: $(TARGET).wuhb

$(TARGET).elf: src/main.cpp src/core.h
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS) $(LIBS)

$(TARGET).rpx: $(TARGET).elf
	$(DEVKITPRO)/tools/bin/elf2rpl $< $@

$(TARGET).wuhb: $(TARGET).rpx $(wildcard content/*) icon.png tv.png drc.png
	$(DEVKITPRO)/tools/bin/wuhbtool $< $@ --name="Splatfest Installer" --short-name="Splatfest" \
		--author="KatsuMaki1" --icon=icon.png --tv-image=tv.png --drc-image=drc.png --content=content

clean:
	rm -f $(TARGET).elf $(TARGET).rpx $(TARGET).wuhb
