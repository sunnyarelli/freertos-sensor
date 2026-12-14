# freertos-sensor-pipeline
#
#   make BOARD=mps2_an385       Cortex-M3 image for QEMU            (default)
#   make BOARD=nucleo_f401re    Cortex-M4F image for the Nucleo-F401RE (.elf, .bin, .hex)
#   make BOARD=posix            host program on the FreeRTOS POSIX port (Linux / WSL)
#   make run                    run the image: QEMU for mps2_an385, the host program for posix
#   make test                   host unit tests of the filter and alarm logic
#   make SELFTEST=10 ...        run 10 s, check the pipeline, print PASS/FAIL and exit
#
# ARM builds need arm-none-eabi-gcc on PATH, or CROSS=<path prefix>; on Windows tools add EXE=.exe.

BOARD    ?= mps2_an385
SELFTEST ?= 0
CROSS    ?= arm-none-eabi-
EXE      ?=
QEMU     ?= qemu-system-arm

K        := third_party/FreeRTOS-Kernel
OUT      := build/$(BOARD)$(if $(filter-out 0,$(SELFTEST)),-selftest$(SELFTEST))

KERNEL   := $(K)/tasks.c $(K)/queue.c $(K)/list.c $(K)/timers.c $(K)/event_groups.c \
            $(K)/portable/MemMang/heap_4.c
APP      := app/main.c app/app.c app/filter.c app/sim_sensor.c
INC      := -Iapp -Iconfig -I$(K)/include
DEFS     := -DAPP_SELFTEST_SECONDS=$(SELFTEST)
WARN     := -Wall -Wextra -Wno-unused-parameter

ifeq ($(BOARD),mps2_an385)
  CPU      := -mcpu=cortex-m3 -mthumb
  PORT     := $(K)/portable/GCC/ARM_CM3
  DEFS     += -DBOARD_CPU_CLOCK_HZ=25000000UL -DBOARD_PRIO_BITS=3
else ifeq ($(BOARD),nucleo_f401re)
  CPU      := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
  PORT     := $(K)/portable/GCC/ARM_CM4F
  DEFS     += -DBOARD_CPU_CLOCK_HZ=16000000UL -DBOARD_PRIO_BITS=4
else ifeq ($(BOARD),posix)
  PORT     := $(K)/portable/ThirdParty/GCC/Posix
  DEFS     += -DBOARD_POSIX
else
  $(error BOARD must be mps2_an385, nucleo_f401re or posix)
endif

ifeq ($(BOARD),posix)
  CC       := gcc
  SRC      := $(APP) $(KERNEL) $(PORT)/port.c $(PORT)/utils/wait_for_event.c boards/posix/bsp.c
  CFLAGS   := -O2 -g $(WARN) $(DEFS) $(INC) -I$(PORT) -I$(PORT)/utils -pthread
  LDFLAGS  := -pthread
  TARGET   := $(OUT)/sensor_pipeline
else
  CC       := $(CROSS)gcc$(EXE)
  OBJCOPY  := $(CROSS)objcopy$(EXE)
  SIZE     := $(CROSS)size$(EXE)
  SRC      := $(APP) $(KERNEL) $(PORT)/port.c boards/cortex_m_startup.c \
              boards/$(BOARD)/bsp.c boards/$(BOARD)/vectors.c
  CFLAGS   := $(CPU) -Os -g3 -std=gnu11 -ffunction-sections -fdata-sections $(WARN) $(DEFS) $(INC) -I$(PORT)
  LDFLAGS  := $(CPU) -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections \
              -Lboards -T boards/$(BOARD)/link.ld -Wl,-Map=$(OUT)/sensor_pipeline.map
  TARGET   := $(OUT)/sensor_pipeline.elf
endif

OBJ := $(patsubst %.c,$(OUT)/obj/%.o,$(SRC))

all: $(TARGET)
ifeq ($(BOARD),nucleo_f401re)
all: $(OUT)/sensor_pipeline.bin $(OUT)/sensor_pipeline.hex
endif

$(OUT)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) $(OBJ) -o $@
ifneq ($(BOARD),posix)
	$(SIZE) $@
endif

$(OUT)/sensor_pipeline.bin: $(TARGET)
	$(OBJCOPY) -O binary $< $@

$(OUT)/sensor_pipeline.hex: $(TARGET)
	$(OBJCOPY) -O ihex $< $@

run: $(TARGET)
ifeq ($(BOARD),posix)
	$(TARGET)
else ifeq ($(BOARD),mps2_an385)
	$(QEMU) -M mps2-an385 -nographic -semihosting-config enable=on,target=native -kernel $(TARGET)
else
	@echo "Flash $(OUT)/sensor_pipeline.bin to the board (see README.md)"
endif

test: build/test/test_filter
	build/test/test_filter

build/test/test_filter: tests/test_filter.c app/filter.c app/sim_sensor.c
	@mkdir -p $(dir $@)
	gcc -std=c99 $(WARN) -Werror -Iapp $^ -o $@

clean:
	rm -rf build

-include $(OBJ:.o=.d)

.PHONY: all run test clean
