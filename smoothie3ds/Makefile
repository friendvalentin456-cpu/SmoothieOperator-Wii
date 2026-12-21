# Builds smoothie.3dsx with devkitARM + libctru (no other libraries needed).
ifeq ($(strip $(DEVKITARM)),)
$(error "Set DEVKITARM (devkitPro) before running make")
endif
ifeq ($(strip $(DEVKITPRO)),)
$(error "Set DEVKITPRO before running make")
endif

TARGET   := smoothie
APP_TITLE       := Smoothie Operator
APP_DESCRIPTION := Ruff's smoothie blending stage
APP_AUTHOR      := fan port
ICON     := assets_src/icon.png
ROMFS    := romfs

CTRULIB  := $(DEVKITPRO)/libctru
CC       := $(DEVKITARM)/bin/arm-none-eabi-gcc
ARCH     := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS   := -g -Wall -O2 -mword-relocations -ffunction-sections -std=gnu11 $(ARCH) -D__3DS__ -I$(CTRULIB)/include
LDFLAGS  := -specs=3dsx.specs -g $(ARCH) -L$(CTRULIB)/lib
LIBS     := -lctru -lm

SRCS := $(wildcard source/*.c)
OBJS := $(SRCS:.c=.o)

all: $(TARGET).3dsx

%.o: %.c source/game.h source/gfx.h source/stb_image.h
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) $(LIBS) -o $@

$(TARGET).smdh: $(ICON)
	smdhtool --create "$(APP_TITLE)" "$(APP_DESCRIPTION)" "$(APP_AUTHOR)" $(ICON) $@

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh $(wildcard $(ROMFS)/*)
	3dsxtool $(TARGET).elf $@ --smdh=$(TARGET).smdh --romfs=$(ROMFS)

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).smdh $(TARGET).3dsx

.PHONY: all clean
