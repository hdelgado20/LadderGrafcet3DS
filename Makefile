.RECIPEPREFIX := >
ifeq ($(strip $(DEVKITARM)),)
$(error "Define DEVKITARM (usa la imagen devkitpro/devkitarm)")
endif
export PATH := $(DEVKITARM)/bin:$(DEVKITPRO)/tools/bin:$(PATH)

TARGET  := LadderGrafcet
TITLE   := Ladder y GRAFCET
DESC    := Editor y simulador Ladder + GRAFCET
AUTHOR  := Yo
CTRULIB := $(DEVKITPRO)/libctru
ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -g -Wall -O2 -mword-relocations -ffunction-sections -fdata-sections $(ARCH) -D__3DS__ \
           -I$(CTRULIB)/include -I$(DEVKITPRO)/portlibs/3ds/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -L$(CTRULIB)/lib -L$(DEVKITPRO)/portlibs/3ds/lib
LIBS    := -lcitro2d -lcitro3d -lctru -lm
SRCS    := $(wildcard source/*.c)

all: $(TARGET).3dsx

$(TARGET).elf: $(SRCS)
> arm-none-eabi-gcc $(CFLAGS) $(SRCS) $(LDFLAGS) $(LIBS) -o $@

$(TARGET).smdh: icon.png
> smdhtool --create "$(TITLE)" "$(DESC)" "$(AUTHOR)" icon.png $@

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
> 3dsxtool $(TARGET).elf $@ --smdh=$(TARGET).smdh

clean:
> rm -f $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh $(TARGET).cia banner.bnr icon.icn
