# Command line build, independent of STM32CubeIDE.
#
#   make         firmware -> build/stm32-command-console.elf/.bin
#   make test    unit tests of the logic, run on the computer
#   make clean
#
# If the compiler is not in PATH: make TOOLCHAIN=/path/to/bin/arm-none-eabi-

TARGET    := stm32-command-console
BUILD     := build
TOOLCHAIN ?= arm-none-eabi-
HOST_CC   ?= cc
OPT       ?= -Og

LDSCRIPT := STM32G491RETX_FLASH.ld
CPU      := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFINES  := -DUSE_HAL_DRIVER -DSTM32G491xx
INCLUDES := -ICore/Inc \
	-isystem Drivers/STM32G4xx_HAL_Driver/Inc \
	-isystem Drivers/CMSIS/Device/ST/STM32G4xx/Include \
	-isystem Drivers/CMSIS/Include
CFLAGS   := $(CPU) $(DEFINES) $(INCLUDES) $(OPT) -std=gnu11 -g3 -Wall -Wextra \
	-ffunction-sections -fdata-sections -MMD -MP --specs=nano.specs
LDFLAGS  := $(CPU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs \
	-static -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

SOURCES := $(wildcard Core/Src/*.c) \
	$(wildcard Drivers/STM32G4xx_HAL_Driver/Src/*.c)
STARTUP := Core/Startup/startup_stm32g491retx.s
OBJECTS := $(SOURCES:%.c=$(BUILD)/%.o) $(STARTUP:%.s=$(BUILD)/%.o)

# Modules without hardware access
TEST_SOURCES := tests/test_logic.c $(addprefix Core/Src/, \
	button.c commands.c errors.c led.c led_pattern.c scheduler.c settings.c)

.PHONY: all test clean

all: $(BUILD)/$(TARGET).bin

$(BUILD)/$(TARGET).elf: $(OBJECTS) $(LDSCRIPT)
	$(TOOLCHAIN)gcc $(OBJECTS) $(LDFLAGS) -o $@
	$(TOOLCHAIN)size $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(TOOLCHAIN)objcopy -O binary $< $@

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(TOOLCHAIN)gcc $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(@D)
	$(TOOLCHAIN)gcc $(CPU) -g3 -c $< -o $@

test: $(TEST_SOURCES)
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=gnu11 -Wall -Wextra -ICore/Inc $(TEST_SOURCES) \
		-o $(BUILD)/test_logic
	$(BUILD)/test_logic

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
