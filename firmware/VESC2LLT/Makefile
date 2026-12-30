# Command-line build for the VESC2LLT bridge (no STM32CubeIDE needed).
# Requires arm-none-eabi-gcc (Debian/Ubuntu: apt install gcc-arm-none-eabi libnewlib-arm-none-eabi).
#
#   make            -> build/VESC2LLT.elf, .bin, .hex
#   make clean
#
# Flash build/VESC2LLT.bin at 0x08000000 with STM32CubeProgrammer or st-flash.

TARGET  := VESC2LLT
BUILD   := build
PREFIX  := arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

HAL := Drivers/STM32F1xx_HAL_Driver/Src
C_SRCS := $(wildcard Core/Src/*.c) \
          $(HAL)/stm32f1xx_hal.c $(HAL)/stm32f1xx_hal_can.c $(HAL)/stm32f1xx_hal_cortex.c \
          $(HAL)/stm32f1xx_hal_dma.c $(HAL)/stm32f1xx_hal_exti.c $(HAL)/stm32f1xx_hal_flash.c \
          $(HAL)/stm32f1xx_hal_flash_ex.c $(HAL)/stm32f1xx_hal_gpio.c $(HAL)/stm32f1xx_hal_gpio_ex.c \
          $(HAL)/stm32f1xx_hal_pwr.c $(HAL)/stm32f1xx_hal_rcc.c $(HAL)/stm32f1xx_hal_rcc_ex.c \
          $(HAL)/stm32f1xx_hal_tim.c $(HAL)/stm32f1xx_hal_tim_ex.c $(HAL)/stm32f1xx_hal_uart.c
ASM_SRCS := Core/Startup/startup_stm32f103c8tx.s

MCU    := -mcpu=cortex-m3 -mthumb
DEFS   := -DUSE_HAL_DRIVER -DSTM32F103xB
INCS   := -ICore/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
          -IDrivers/CMSIS/Device/ST/STM32F1xx/Include -IDrivers/CMSIS/Include
CFLAGS := $(MCU) $(DEFS) $(INCS) -Os -g3 -std=gnu11 -Wall -Wextra -Wno-unused-parameter \
          -ffunction-sections -fdata-sections
LDFLAGS := $(MCU) -TSTM32F103C8TX_FLASH.ld --specs=nano.specs --specs=nosys.specs \
           -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map -Wl,--no-warn-rwx-segments

OBJS := $(addprefix $(BUILD)/,$(C_SRCS:.c=.o) $(ASM_SRCS:.s=.o))

all: $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex
	$(SIZE) $(BUILD)/$(TARGET).elf

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(MCU) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
