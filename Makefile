# Makefile for Feature-Rich RTOS
# Target: ARM Cortex-M4 (STM32F4)

# Project name
PROJECT = feature_rich_rtos

# Toolchain
PREFIX = arm-none-eabi-
CC = $(PREFIX)gcc
AS = $(PREFIX)as
LD = $(PREFIX)ld
OBJCOPY = $(PREFIX)objcopy
OBJDUMP = $(PREFIX)objdump
SIZE = $(PREFIX)size

# Directories
SRC_DIR = src
INC_DIR = include
STARTUP_DIR = startup
BUILD_DIR = build

# Source files
C_SOURCES = \
    $(SRC_DIR)/main.c \
    $(SRC_DIR)/kernel.c \
    $(SRC_DIR)/sync.c \
    $(SRC_DIR)/timer.c \
    $(SRC_DIR)/mempool.c \
    $(SRC_DIR)/device.c \
    $(SRC_DIR)/workqueue.c \
    $(SRC_DIR)/power_shell.c \
    $(SRC_DIR)/port.c \
    $(STARTUP_DIR)/startup.c

# Include paths
INCLUDES = -I$(INC_DIR)

# Compiler flags
CPU = -mcpu=cortex-m4
FPU = -mfpu=fpv4-sp-d16
FLOAT_ABI = -mfloat-abi=hard
MCU = $(CPU) -mthumb $(FPU) $(FLOAT_ABI)

CFLAGS = $(MCU)
CFLAGS += $(INCLUDES)
CFLAGS += -Wall -Wextra -Wno-unused-parameter
CFLAGS += -fdata-sections -ffunction-sections
CFLAGS += -g -O2  # Optimized build
CFLAGS += -std=c11

# Linker flags
LDFLAGS = $(MCU)
LDFLAGS += -T$(STARTUP_DIR)/stm32f4.ld
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Wl,-Map=$(BUILD_DIR)/$(PROJECT).map
LDFLAGS += --specs=nosys.specs
LDFLAGS += --specs=nano.specs
LDFLAGS += -u _printf_float  # Enable float printf support

# Object files
OBJECTS = $(addprefix $(BUILD_DIR)/, $(notdir $(C_SOURCES:.c=.o)))

# Default target
all: $(BUILD_DIR)/$(PROJECT).elf $(BUILD_DIR)/$(PROJECT).bin $(BUILD_DIR)/$(PROJECT).hex
	@echo ""
	@echo "=========================================="
	@echo "Feature-Rich RTOS Build Complete!"
	@echo "=========================================="
	@$(SIZE) $(BUILD_DIR)/$(PROJECT).elf
	@echo ""
	@echo "Advanced Features Included:"
	@echo "  ✓ Software Timers (one-shot & periodic)"
	@echo "  ✓ Memory Pools (fixed-size allocation)"
	@echo "  ✓ Device Driver Framework"
	@echo "  ✓ Work Queues (deferred processing)"
	@echo "  ✓ Mailboxes (pointer messaging)"
	@echo "  ✓ Power Management"
	@echo "  ✓ Shell/CLI"
	@echo "  ✓ Advanced Statistics"
	@echo "=========================================="

# Create build directory
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Compile C files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(STARTUP_DIR)/%.c | $(BUILD_DIR)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# Link
$(BUILD_DIR)/$(PROJECT).elf: $(OBJECTS)
	@echo "Linking..."
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

# Generate binary file
$(BUILD_DIR)/$(PROJECT).bin: $(BUILD_DIR)/$(PROJECT).elf
	@echo "Creating binary..."
	$(OBJCOPY) -O binary $< $@

# Generate hex file
$(BUILD_DIR)/$(PROJECT).hex: $(BUILD_DIR)/$(PROJECT).elf
	@echo "Creating hex..."
	$(OBJCOPY) -O ihex $< $@

# Disassembly
disasm: $(BUILD_DIR)/$(PROJECT).elf
	$(OBJDUMP) -d $< > $(BUILD_DIR)/$(PROJECT).asm
	@echo "Disassembly created: $(BUILD_DIR)/$(PROJECT).asm"

# Clean
clean:
	rm -rf $(BUILD_DIR)

# Debug info
info:
	@echo "Source files: $(C_SOURCES)"
	@echo "Object files: $(OBJECTS)"
	@echo ""
	@echo "Feature-Rich RTOS Modules:"
	@echo "  - Core Kernel: task management, scheduler"
	@echo "  - Synchronization: semaphores, mutexes, queues, events"
	@echo "  - Timers: software timers with callbacks"
	@echo "  - Memory: fixed-size memory pools"
	@echo "  - Devices: driver framework with abstraction"
	@echo "  - Workqueues: deferred work processing"
	@echo "  - Power: power state management"
	@echo "  - Shell: command line interface"

# Size comparison
size-compare:
	@echo "Size Comparison:"
	@echo "  Minimal RTOS: ~2 KB"
	@echo "  Small RTOS:   ~8 KB"
	@echo "  Feature-Rich: ~15 KB (estimated)"

# Phony targets
.PHONY: all clean disasm info size-compare
