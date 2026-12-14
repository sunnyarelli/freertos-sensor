# FreeRTOS sensor pipeline on ARM Cortex-M

A small proof of concept of a FreeRTOS application on ARM Cortex-M. A timer interrupt samples
a sensor 10 times a second. A pipeline of tasks then filters each sample, raises an alarm with
hysteresis, blinks an LED and reports over the UART, while a software-timer watchdog checks
that the pipeline keeps running.

The same application builds for three targets:

| Target | CPU | Runs on | Sensor |
|---|---|---|---|
| `mps2_an385` | Cortex-M3, 25 MHz | QEMU (`-M mps2-an385`), no hardware needed | simulated |
| `nucleo_f401re` | Cortex-M4F (STM32F401RE), 16 MHz | ST Nucleo-F401RE board | ADC on pin A0 |
| `posix` | host PC | Linux or WSL (FreeRTOS POSIX port) | simulated |

The kernel is FreeRTOS V11.3.3, included as a git submodule. The board code uses registers
directly, with no vendor HAL or CMSIS.

## How it works

```
 sample timer IRQ (10 Hz)
        │ task notification (FromISR)
        ▼
   ┌─────────┐   queue (16)   ┌───────────┐  event group (ALARM bit)  ┌─────┐
   │ sampler │ ─────────────▶ │ processor │ ────────────────────────▶ │ led │  1 Hz normal, 5 Hz on alarm
   └─────────┘                └───────────┘                           └─────┘
     prio 4                     prio 3  moving average (8 samples), min/max,
                                │       alarm on at >= 2500 mV, off at <= 2000 mV
                                ▼  mutex-protected statistics
                          ┌──────────┐
                          │ reporter │ ── once per second, UART log (mutex) ──▶  console
                          └──────────┘
                            prio 2
   watchdog: a software timer every 2 s checks that samples are still taken and processed
```

FreeRTOS features used:
- tasks with priorities
- `vTaskDelayUntil`
- task notifications from an ISR
- a queue
- mutexes
- an event group
- a software timer
- `heap_4`
- stack-overflow checking
- malloc-failed and assert hooks

## Folder layout

```
app/                     application (board independent)
  app.c                  tasks, queue, event group, mutexes, watchdog, self-test
  filter.c               moving average, min/max, alarm with hysteresis (no RTOS calls)
  sim_sensor.c           simulated sensor: triangle wave 0-3300 mV, 8 s period
  bsp.h                  board interface implemented by each board
config/FreeRTOSConfig.h  kernel configuration, shared by all boards
boards/
  cortex_m_startup.c     reset handler, fault handlers (both ARM boards)
  cortex_m_sections.ld   linker sections (both ARM boards)
  mps2_an385/            QEMU board: bsp.c, vectors.c, link.ld
  nucleo_f401re/         Nucleo board: bsp.c, vectors.c, link.ld
  posix/                 host build: bsp.c
tests/test_filter.c      host unit tests of the filter and alarm logic
third_party/FreeRTOS-Kernel   submodule, FreeRTOS V11.3.3 (MIT licence)
```

## Pins (Nucleo-F401RE)

| Function | STM32 pin | Nucleo connector | Notes |
|---|---|---|---|
| UART TX (USART2, AF7) | PA2 | to the ST-LINK USB virtual COM port | 115200 baud, 8N1 |
| UART RX (USART2, AF7) | PA3 | to the ST-LINK USB virtual COM port | not used by the application |
| Status LED (LD2) | PA5 | Arduino D13 | on-board green LED |
| Sensor input (ADC1 channel 0) | PA0 | Arduino A0 | 0 to 3.3 V, 12-bit |
| Sample timer | TIM2, IRQ 28 | – | 10 Hz |

To try the alarm, connect a 10 kΩ potentiometer: one end to 3V3, the other to GND and the wiper
to A0. Turning it above about 2.5 V switches the alarm on and the LED to fast blinking. Turning
it back below 2.0 V switches the alarm off.

On the QEMU board, the console is CMSDK UART0 (0x40004000), the sample tick is CMSDK TIMER0
(IRQ 8) and the LED is the FPGA IO LED register (0x40028000).

## Requirements

- **Linux or WSL** with GNU make and gcc, for the host build and the unit tests.
- **ARM builds:** the Arm GNU toolchain `arm-none-eabi-gcc`.
- **Running the Cortex-M3 image:** `qemu-system-arm`.

On Ubuntu:

```sh
sudo apt install build-essential gcc-arm-none-eabi qemu-system-arm
```

Clone with the kernel submodule:

```sh
git clone --recurse-submodules <repo-url>
# or, in an existing clone:
git submodule update --init
```

## Build and run

```sh
make test                                   # unit tests: prints PASS

make BOARD=posix SELFTEST=20 run            # host: real FreeRTOS kernel, 20 s self-test

make BOARD=mps2_an385 SELFTEST=20 run       # Cortex-M3 in QEMU, 20 s self-test, exit status 0/1
make BOARD=mps2_an385 run                   # runs until you quit QEMU (Ctrl-A then X)

make BOARD=nucleo_f401re                    # build/nucleo_f401re/sensor_pipeline.{elf,bin,hex}
```

`SELFTEST=N` runs the pipeline for N seconds. It then checks the sample count, that there were
no queue overruns or watchdog stalls, and that the alarm turned on and off at least once. It
prints `selftest PASS` or `selftest FAIL` and exits with status 0 or 1. With `SELFTEST=0` (the
default) the application runs forever. Self-test builds go to their own folder
(`build/<board>-selftest<N>`).

If the ARM toolchain is not on PATH, set `CROSS` to its prefix, for example
`make BOARD=nucleo_f401re CROSS=/opt/arm-gnu-toolchain/bin/arm-none-eabi-`.

### Flashing the Nucleo-F401RE

Pick one of these:
- **Drag and drop:** copy `build/nucleo_f401re/sensor_pipeline.bin` onto the `NOD_F401RE` USB drive
  that the board shows when plugged in.
- **STM32CubeProgrammer:** program `sensor_pipeline.hex` (or the `.bin` at 0x08000000).
- **OpenOCD:**
  `openocd -f board/st_nucleo_f4.cfg -c "program build/nucleo_f401re/sensor_pipeline.elf verify reset exit"`

Then open the ST-LINK virtual COM port at 115200 baud.

## Example output

The output below is from the host build with `SELFTEST=20`. The ARM boards print the same lines.

```
freertos-sensor-pipeline on host (FreeRTOS POSIX port), FreeRTOS V11.3.3
[  1000 ms] samples 10  avg 449 mV  min 0  max 755  alarm off  overruns 0  heap free 1504864
[  2000 ms] samples 20  avg 1275 mV  min 0  max 1550  alarm off  overruns 0  heap free 1504864
[  3000 ms] samples 30  avg 2103 mV  min 0  max 2385  alarm off  overruns 0  heap free 1504864
[  3500 ms] ALARM on   average 2514 mV >= 2500 mV
[  4000 ms] samples 40  avg 2924 mV  min 0  max 3203  alarm ON  overruns 0  heap free 1504864
...
[  6100 ms] ALARM off  average 1936 mV <= 2000 mV
...
[ 20000 ms] selftest PASS: 200 samples, 3 alarms on, 2 off, min stack left 8187 words
```

## Resource use (ARM, -Os)

| Board | Flash (text + data) | RAM (data + bss) | Of which FreeRTOS heap |
|---|---|---|---|
| mps2_an385 | 14.2 KB | 21.1 KB | 20 KB |
| nucleo_f401re | 13.8 KB | 21.0 KB | 20 KB |

## What has been checked

- **Unit tests:** the moving average, its rounding and window, the running min/max, alarm
  hysteresis, and the simulated sensor's shape all pass. A run through two simulated periods
  turns the alarm on and off exactly twice.
- **Host build:** the full application runs on the real FreeRTOS kernel and the 20 s self-test
  passes. A 3 s self-test, too short for the alarm to turn off, fails with exit status 1, as it should.
- **Both ARM images:**
  - They compile and link with arm-none-eabi-gcc 14.2 with no warnings.
  - The vector tables are checked against the symbol table: initial stack pointer, reset handler,
    the FreeRTOS SVC, PendSV and SysTick handlers, and the sample-timer interrupt.

Not yet run on QEMU or on a Nucleo board.

## Porting to another Cortex-M board

1. Add `boards/<name>/` with these files:
   - `bsp.c`: UART output, LED, sensor read, and a periodic timer interrupt that calls
     `app_sample_tick_from_isr()`.
   - `vectors.c`: the vector table, with the FreeRTOS SVC, PendSV and SysTick handlers and your
     timer interrupt.
   - `link.ld`: the flash and RAM sizes.
2. Add a block for the board in the `Makefile`: the CPU flags, the FreeRTOS port (`ARM_CM0`,
   `ARM_CM3`, `ARM_CM4F`, `ARM_CM7`, ...), the clock and the number of NVIC priority bits.

`app/` and `config/` do not change.
