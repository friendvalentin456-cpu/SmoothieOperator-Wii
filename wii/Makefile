ifeq ($(strip $(DEVKITPPC)),)
$(error "Set DEVKITPPC using the devkitPro Wii development environment")
endif

include $(DEVKITPPC)/wii_rules

TARGET := smoothie
BUILD := build
SOURCES := source
INCLUDES := ../smoothie3ds/source
CFLAGS = -g -O2 -Wall $(MACHDEP) $(INCLUDE) -std=gnu11 -DWII_APP -DBLEND_TICKS_PER_FRAME=2
LDFLAGS = -g $(MACHDEP) -Wl,-Map,$(notdir $@).map
LIBS := -lwiiuse -lbte -lfat -lasnd -logc -lm

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(CURDIR)/$(SOURCES)
export DEPSDIR := $(CURDIR)/$(BUILD)
export OFILES := main.o media.o
export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                  -I$(CURDIR)/$(BUILD) -I$(LIBOGC_INC)
export LIBPATHS := -L$(LIBOGC_LIB)
export LD := $(CC)

.PHONY: all clean package $(BUILD)
all: $(BUILD)

$(BUILD):
	@mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

package: all
	rm -rf dist
	mkdir -p dist/apps/smoothie
	cp $(TARGET).dol dist/apps/smoothie/boot.dol
	cp meta.xml README.md dist/apps/smoothie/
	cp -R ../smoothie3ds/romfs dist/apps/smoothie/
	cd dist && zip -qr ../SmoothieOperator-Wii.zip apps

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).dol $(TARGET).elf.map dist SmoothieOperator-Wii.zip

else

$(OUTPUT).dol: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPSDIR)/*.d

endif
