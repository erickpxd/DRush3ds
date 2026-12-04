# Diagnostic application using devkitPro's 3DS rules.
.DEFAULT_GOAL := all
.SUFFIXES:
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))

ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set. See docs/BUILD.md)
endif
DEVKITARM ?= $(DEVKITPRO)/devkitARM
export DEVKITARM
include $(DEVKITARM)/3ds_rules

APP ?= diagnostic
NANOJAVA := $(ROOT)/private/Nano-Java
ifeq ($(APP),diagnostic)
TARGET := DiamondRush3DS
SOURCES := $(ROOT)/source
else ifeq ($(APP),runtime)
TARGET := DiamondRush3DS-runtime
SOURCES := $(ROOT)/source/runtime $(foreach dir,vm util midp audio,$(NANOJAVA)/src/$(dir))
else
$(error Unknown APP '$(APP)'. Use diagnostic or runtime)
endif
PROFILE ?= release
ifeq ($(PROFILE),release)
OPT := -O2 -DNDEBUG
else ifeq ($(PROFILE),debug)
OPT := -Og -g3 -DDRUSH_DEBUG
else
$(error Unknown PROFILE '$(PROFILE)'. Use release or debug)
endif

BUILD := build/$(if $(filter runtime,$(APP)),runtime-)$(PROFILE)
APP_TITLE := $(TARGET)
APP_DESCRIPTION := Java ME $(APP) ($(PROFILE))
APP_AUTHOR := DiamondRush3DS
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := $(OPT) -Wall -Wextra -mword-relocations -ffunction-sections -fdata-sections $(ARCH) $(INCLUDE) -D__3DS__
ifeq ($(APP),runtime)
CFLAGS += -std=gnu99
endif
LDFLAGS = -specs=3dsx.specs $(ARCH) -Wl,--gc-sections,-Map,$(notdir $*.map)
ifeq ($(APP),runtime)
LDFLAGS += -Wl,--wrap=native_register,--wrap=gfx_fill_rect,--wrap=gfx_blit
endif
LIBS := -lcitro2d -lcitro3d -lctru -lm
LIBDIRS := $(CTRULIB) $(PORTLIBS)
LD = $(CC)

ifeq ($(CURDIR),$(ROOT))
ifeq ($(APP),runtime)
ifeq ($(wildcard $(NANOJAVA)/src/pal/pal.h),)
$(error Nano Java checkout missing. See docs/BUILD.md)
endif
endif
export OUTPUT := $(ROOT)/$(BUILD)/$(TARGET)
export VPATH := $(SOURCES) $(ROOT)/source
export DEPSDIR := $(ROOT)/$(BUILD)
export INCLUDE := -I$(ROOT)/source -I$(NANOJAVA)/src $(foreach dir,$(LIBDIRS),-I$(dir)/include)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export OFILES := $(sort portrait.o $(patsubst %.c,%.o,$(notdir $(wildcard $(addsuffix /*.c,$(SOURCES))))))
.PHONY: all clean
all: $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(ROOT)/Makefile PROFILE=$(PROFILE) APP=$(APP)
$(BUILD):
	@mkdir -p $@
clean:
	@rm -rf -- build/release build/debug build/runtime-release build/runtime-debug
else
DEPENDS := $(OFILES:.o=.d)
_3DSXFLAGS += --smdh=$(OUTPUT).smdh
.PHONY: all
all: $(OUTPUT).3dsx
$(OUTPUT).3dsx: $(OUTPUT).elf $(OUTPUT).smdh
$(OUTPUT).elf: $(OFILES)
$(OFILES): $(ROOT)/Makefile
-include $(DEPENDS)
endif
