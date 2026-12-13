# DynamiX — Shock Absorber Dynamometer

DynamiX is the software of a shock absorber dynamometer ("shock dyno"). A motor drives a scotch yoke that strokes the
shock up and down at a set speed while a load cell and a position sensor measure it. The result is a shock's
**force / velocity** curve, the curve suspension tuners work from.

The repository holds the three pieces of the system:

| Folder | What it is | Language |
|---|---|---|
| [`DynamiX_Firmware/`](DynamiX_Firmware) | The machine's controller: an ESP32 that drives the motor (TD350 drive, RS-485 Modbus), reads the sensors, enforces the safety limits and streams the measurements | C++ (Arduino / FreeRTOS) |
| [`DynamiX_HMI/`](DynamiX_HMI) | The operator's program on the PC (the HMI): connection, test sequences, live view, analysis, graphs, exports | C# (.NET 9, WinForms) |
| [`DynamiX_Simulator/`](DynamiX_Simulator) | The machine without the machine: the firmware's own logic running on the PC against a simulated drive, yoke, shock and sensors, loaded by the HMI as a DLL | C++ (MSVC) |

![The HMI during a run](docs/images/run-running.png)

📖 **The complete user manual is in [`docs/USER_MANUAL.md`](docs/USER_MANUAL.md).** It covers every screen of the HMI, the
simulator, the firmware's `config.h` and how to deploy the firmware.

---

## Contents

- [Features](#features)
- [Quick start](#quick-start)
  - [Download and launch a release](#download-and-launch-a-release)
  - [Try it without the machine (simulator)](#try-it-without-the-machine-simulator)
  - [First test on the machine](#first-test-on-the-machine)
- [How a test works](#how-a-test-works)
- [Configuration](#configuration)
- [Building from source](#building-from-source)
- [Tests](#tests)
- [Repository layout](#repository-layout)
- [Architecture](#architecture)
- [Hardware](#hardware)
- [Safety](#safety)
- [Contributing](#contributing)
- [Known limitations](#known-limitations)
- [License](#license)

---

## Features

**HMI (PC program)**
- One-click connection to the machine over USB, or to the built-in **simulator** (no hardware needed).
- **Sequence builder:** speed steps in mm/s, m/s, drive Hz or yoke RPM, each for a number of cycles or seconds. Each step is
  checked as you type, and sequences are saved to `.seq` files.
- **Automatic run calibration:** before each run the machine measures the stroke and the shock's static force (preload
  plus gas spring).
- **Live view** of force and position, with noise statistics, plus a live data bar (position, stroke, force,
  temperature).
- **Analysis:** zero-phase filtering, the speed from the position, cycles cut out at each bottom dead centre, and
  optional removal of the static force.
- **Graphs:** Force/Position, Force/Speed (average or every cycle), Force at peak speed, and the whole run against time.
  Each graph zooms, pans and shows the nearest value under the cursor.
- **Projects:** every run is saved automatically as a raw CSV in the project folder and can be analysed again later
  with other settings. You can compare runs, give each a colour, and import runs from another project.
- **Export:** a summary table (peak speeds and the forces at them) as a formatted Excel `.xlsx` or a CSV.
- **Sensor calibration tools:** zero, a gain from a known force, and a two-point position calibration, with a history
  file.
- **SI or imperial units**, and every setting documented in the Options page itself.

**Firmware (ESP32)**
- A 2 ms (500 Hz) control loop with sampling at about 650 force/position pairs per second from an ADS1256 24-bit ADC.
- A state machine shared by the real machine, the host tests and the simulator: Idle, Armed, Calibration, Operating,
  BottomOut and Panic (the safety stop).
- Speed control that waits for the yoke's own cycle time to settle before it counts cycles.
- Safety stops for: the safety circuit (e-stop, door, drive fault), the force limit, sensor stall or saturation, drive
  errors, no cycles detected, and ADC faults. There are watchdogs on the PC link and on the drive link.
- An IR temperature reading of the damper body (MLX90614).

---

## Quick start

### Download and launch a release

The HMI is published as a **self-contained** Windows x64 program, so you don't need to install .NET.

1. Get the published folder, in either of these ways:
   - from the repository's **Releases** page on GitHub, if a release is attached: download the zip and extract it; or
   - from the repository itself: [`DynamiX_HMI/publish/`](DynamiX_HMI/publish) holds the latest published build. Download
     the repository (green **Code** button → *Download ZIP*, or `git clone`) and copy that folder anywhere.
2. Run **`DynamiX_HMI.exe`**. Windows SmartScreen may warn about an unsigned program the first time: click *More info* →
   *Run anyway*.
3. The program stores its files here:
   - settings: `%AppData%\DynamiX\settings.xml`;
   - sequences and the sensor calibration history: `Documents\DynamiX\` (the *Data folder* setting);
   - runs: the folder of the active project, which you choose.

> **Requirements:** Windows 10 or 11, 64-bit. A screen of 1600×900 or larger is recommended. Talking to the machine
> needs the ESP32's USB driver (CP210x or CH340, depending on the board), which Windows usually installs by itself.

### Try it without the machine (simulator)

The published folder contains `DynamiX_Simulator.dll`, which runs the real firmware logic against a simulated machine
with a 25 mm stroke shock.

1. Start `DynamiX_HMI.exe` and click **New Project** (or **Load Project**) to choose a folder for the runs.
2. In the connection panel (top left), pick **Simulator** in *COM Port* and press **Connect**. The live graphs start
   moving.
3. Press **Bottom Out**: the simulated yoke finds its stroke (25 mm) and parks at the bottom.
4. In the *Sequence Builder*, type a few speeds (for example 50, 100, 200 and 400 mm/s, 3 cycles each) and press
   **Start Run**.
5. When the run is done, it appears at the top of the run list and is saved in the project folder. Open the
   **Force/Speed** tab to see its curve.

### First test on the machine

1. Plug the machine's USB cable into the PC and power the machine on. Release the e-stop, close the door, and press the
   yellow reset button if the drive shows a fault.
2. Open or create a project, select the machine's COM port (the highest-numbered port is selected by default, which is
   usually the machine) and press **Connect**.
3. With **no shock mounted**, wait two seconds and press **TAR**. This records the empty load.
4. Mount the shock, then press **Bottom Out** to measure the stroke and park the yoke at the bottom.
5. Build the sequence, name the run, and press **Start Run**. The machine calibrates (one cycle to find the stroke, one
   slow cycle for the static force), runs each step, bottoms out, and the HMI saves and analyses the run.

The [user manual](docs/USER_MANUAL.md) explains each of these steps, what the messages mean, and what to do when the
machine stops for safety.

---

## How a test works

```
 Start Run
    │  HMI checks the sequence ──────────────────────────────► error in the log, nothing moves
    ▼
 Requesting ── GUI_run_request ──► ESP32: Idle → Armed
    ▼
 Calibrating ── GUI_calibrate ───► ESP32: 1+ cycle at 2 Hz (stroke), 1 slow cycle at 1 Hz (static force line)
    │                       ◄─── ESP_calibration_data (stroke ends, force at bottom and top)
    ▼
 Starting ── the HMI turns each step into a drive frequency with the stroke just measured,
    │        sends the steps (GUI_send_sequence ×N), then GUI_run_start
    ▼
 Running ── for each step: the drive ramps, the ESP32 waits for a steady cycle time, counts the cycles,
    │       streams the points (~650/s) and sends a separator (start/end time of the counted cycles)
    │       after the last step: slow down, park the yoke at the bottom
    │                       ◄─── ESP_run_finished
    ▼
 Finished ── the HMI cuts each step into cycles, analyses them, saves the run (CSV) → Idle
```

The speed of a scotch yoke is a sine. The **target speed** of a step is its peak speed, `π × stroke × yoke frequency`.
The yoke turns at one tenth of the drive frequency (2:1 gearbox, then a 5:1 belt).

---

## Configuration

| What | Where | How |
|---|---|---|
| Units, filters, analysis, force limit, sensor calibration, display | HMI → **Options** page | Every setting is described at the bottom of the page and saved at once to `%AppData%\DynamiX\settings.xml` |
| Load cell and position sensor scale | HMI → Options → **Sensor calibration** | Zero, gain from a known force, and two-point position calibration; each change is appended to `sensor_calibration_history.csv` |
| Pins, ADC, timings, safety thresholds, speeds of the calibration and bottom out | [`DynamiX_Firmware/config.h`](DynamiX_Firmware/config.h) | Edit it, rebuild and upload the firmware (see the [manual](docs/USER_MANUAL.md#part-iv--firmware-configuration-configh)) |
| Simulated machine (stroke, damping, noise, temperature) | top of the `Plant` section of [`DynamiX_Simulator/sim.cpp`](DynamiX_Simulator/sim.cpp) | Edit it and rebuild the DLL |

A few values must match between the firmware and the HMI:

| Firmware (`config.h` / headers) | HMI | Meaning |
|---|---|---|
| `BOTTOM_AT_HIGH_POSITION` | Options → *Bottom is at high position* | Which end of the position sensor is the bottom |
| `DRIVE_TO_YOKE_RATIO` (10) | `SequenceMath.DriveToYokeRatio` | Drive Hz per yoke revolution per second |
| `MAX_SEQUENCE_STEPS` (32, `state_machine.h`) | `SequenceMath.MaxSteps` | Most steps in a sequence |
| `GUI_TIMEOUT_MS`, `HEARTBEAT_PERIOD_MS` | `MasterForm.EspTimeoutMs`, `HeartbeatPeriodMs` | Link watchdogs |
| `command_flags.h`, `protocol.h` | `Serial/SerialDecoder.cs` | Wire protocol |
| `INVERT_FORCE` | sign of *Force (N per count)* | Compression reads as a positive force |

---

## Building from source

### Prerequisites

| Part | Tools |
|---|---|
| HMI | **.NET 9 SDK**, and optionally Visual Studio 2022 (17.12 or newer) with the *.NET desktop development* workload |
| Simulator and firmware host tests | **Visual Studio 2022** with the *Desktop development with C++* workload (MSVC x64) |
| Firmware | **Arduino IDE 2** (or `arduino-cli`) with the **esp32 by Espressif** boards package (tested with 3.2.0) |

### HMI

```powershell
cd DynamiX_HMI\DynamiX_HMI
dotnet build -c Release
```

Or open `DynamiX_HMI/DynamiX_HMI.sln` in Visual Studio and press F5.

To make the deployable, self-contained version, run **`DynamiX_HMI/DynamiX_HMI/publish.bat`**. It writes to
`DynamiX_HMI/publish/`, without emptying the folder first, and copies `DynamiX_Simulator.dll` into it if the simulator
was built.

### Simulator

```powershell
DynamiX_Simulator\build.bat
```

It writes `DynamiX_Simulator\bin\DynamiX_Simulator.dll` and `bin\selftest.exe`. If your Visual Studio is not in the
path the script expects, set `VCVARS` to your `vcvars64.bat` first. Build the simulator **before** the HMI: the HMI
project copies the DLL next to its exe when the DLL exists.

### Firmware

Open `DynamiX_Firmware/DynamiX_Firmware.ino` in the Arduino IDE, pick **ESP32 Dev Module**, choose the port and press
**Upload**. The command-line equivalent:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 DynamiX_Firmware
arduino-cli upload  --fqbn esp32:esp32:esp32 -p COM5 DynamiX_Firmware
```

The firmware uses only the libraries bundled with the ESP32 core (`SPI`, `Wire`, FreeRTOS). The manual has the full
[deployment procedure](docs/USER_MANUAL.md#part-v--deploying-the-firmware).

---

## Tests

| Test | Command | What it checks |
|---|---|---|
| Firmware host tests | `DynamiX_Firmware\host_tests\run_tests.bat` | The firmware's logic compiled on the PC: Modbus frames, frame decoding, filters, cycle counting, stroke finding, static force fit, speed settling, the MLX90614 checksum, and the whole state machine (connection, bottom out, calibration, runs, aborts, failsafes, timeouts, live data) against a fake machine. Prints each check and a summary. |
| Simulator self-test | `DynamiX_Simulator\bin\selftest.exe` (after `build.bat`) | Drives the DLL the way the HMI does (handshake, bottom out, calibration, a two-speed run, reboot) at 4× speed and ends with `SIM OK` |
| HMI | manual, against the simulator | See [the simulator walkthrough](#try-it-without-the-machine-simulator) |

---

## Repository layout

```
DynamiX_source/
├── README.md                     this file
├── docs/
│   ├── USER_MANUAL.md            the complete manual
│   └── images/                   screenshots used by the docs
├── DynamiX_Firmware/             ESP32 sketch (open DynamiX_Firmware.ino)
│   ├── DynamiX_Firmware.ino      setup(), the 2 ms main loop, task creation
│   ├── config.h                  pins, link speeds, ADC, timings, safety and motion tuning
│   ├── state_machine.h/.cpp      every decision: states, commands, calibration, runs, bottom out, safety
│   ├── stroke_tools.h            stroke finders, end approach, static force fit, speed settling
│   ├── cycle_counter.h           counts cycles from the position (hysteresis band)
│   ├── signal_filters.h          median-of-5, averages, "n in a row" counters
│   ├── motor_drive.h/.cpp        TD350 commands (start, stop, frequency, fault reset, keep-alive)
│   ├── drive_protocol.h/.cpp     Modbus RTU frames and CRC
│   ├── drive_link.h/.cpp         RS-485 task (UART2)
│   ├── gui_link.h/.cpp           USB serial tasks to the HMI (send and receive queues)
│   ├── protocol.h/.cpp           HMI frame format: encoder and decoder
│   ├── command_flags.h           every command of the HMI link, with its payload
│   ├── sensor_reader.h/.cpp      ADS1256 task (DRDY interrupt), register checks and repair
│   ├── ads1256.h/.cpp            ADS1256 driver
│   ├── temperature_reader.h/.cpp MLX90614 task (I²C), mlx90614.h: checksum and conversion
│   ├── data_buffer.h/.cpp        ring buffer of points waiting to be sent
│   ├── sensor_sample.h, sequence_step.h, bytes.h, printf_format.h, boot_report.h/.cpp
│   └── host_tests/               tests.cpp, fakes.h/.cpp, run_tests.bat
├── DynamiX_HMI/
│   ├── DynamiX_HMI.sln
│   ├── publish/                  the published, self-contained build (DynamiX_HMI.exe)
│   └── DynamiX_HMI/
│       ├── Program.cs, MasterForm.cs   main window, state transitions, live data, heartbeat
│       ├── Serial/               SerialController, SerialDecoder (protocol), DynoPort (COM or simulator),
│       │                         SerialPanel (connection UI), DriveCommands (Modbus frames)
│       ├── Sequencer/            MachineController (HMI state machine), SequencePanel, SequenceMath, TareBuffer
│       ├── Analysis/             TestRun (run + CSV file), Analyzer (cycles, filtering, peaks), Signal (filters)
│       ├── Grapher/              GraphController, GraphPanel (tabs), PlotControl (the plot), RunPanel (run list),
│       │                         LiveBuffer, SummaryExport (.xlsx/.csv), RunEntry, ColorMath, CheckTreeView
│       ├── Menus/                OptionPanel (Options page and calibration tools), Logger (message feed)
│       ├── Config/AppSettings.cs every setting, its default and its description
│       └── publish.bat           builds DynamiX_HMI/publish
└── DynamiX_Simulator/
    ├── sim.cpp                   simulated drive, yoke, shock, sensors; C API for the HMI
    ├── selftest.cpp              stand-alone test of the DLL
    ├── build.bat                 MSVC build
    └── README.md                 simulator notes
```

---

## Architecture

```
┌──────────────────────── PC ─────────────────────────┐        ┌─────────────────── ESP32 ───────────────────┐
│ DynamiX_HMI                                         │        │ core 0                                      │
│  SerialPanel ─► SerialController ─► DynoPort ───────┼─ USB ──┤  gui_link (send/recv tasks) ◄─┐             │
│                   ▲   SerialDecoder   │ "Simulator" │115200  │  sensor_reader (ADS1256) ──────┤             │
│  MachineController│(HMI states)       ▼             │        │  temperature_reader (MLX90614) ┤             │
│  MasterForm ──────┘   DynamiX_Simulator.dll         │        │  drive_link (RS-485 Modbus) ◄──┤             │
│  GraphController ─► Analyzer, TestRun (CSV)         │        │ core 1                         │             │
│  GraphPanel, RunPanel, OptionPanel, Logger          │        │  loop() every 2 ms ─► StateMachine ──────────┤
└─────────────────────────────────────────────────────┘        └──────────────────────────┬──────────────────┘
                                                                                RS-485 9600 8E1
                                                                                ┌──────────┴──────────┐
                                                                                │ TD350 drive ─ motor │
                                                                                │ ─ 2:1 ─ 5:1 belt ─  │
                                                                                │ scotch yoke ─ shock │
                                                                                └─────────────────────┘
```

- **The ESP32 decides, the HMI asks.** Every motion, and every safety decision, is taken by the firmware's
  `StateMachine`. The HMI has a matching state machine (`MachineController`) that follows the ESP32's answers and
  enables or disables its buttons accordingly.
- **Wire format** (USB serial, 115200 baud): `FF 00 [AA|55] [size] [body]`. `AA` frames carry up to 25 points of
  10 bytes each (position int24, force int24, time µs uint32). `55` frames carry one command: a flag byte and a payload.
  Multi-byte values are big-endian. Every command and its payload is documented in
  [`command_flags.h`](DynamiX_Firmware/command_flags.h), and the same values are in `SerialDecoder.cs`.
- **Raw counts on the wire, units in the HMI.** The ESP32 sends raw ADC counts. The HMI converts them with its sensor
  calibration as they arrive, so the calibration can change without touching the firmware. The one exception is the
  force limit, which the HMI turns into raw counts and sends with `GUI_set_failsafe`.
- **Heartbeats.**
  - The HMI sends `GUI_heartbeat` every 200 ms from its UI thread. After 1 s of silence the ESP32 stops the motor.
  - The ESP32 sends `ESP_live_data` every 200 ms. After 1 s of silence the HMI disconnects.
  - The ESP32 also keeps the drive's RS-485 timeout (P14.04) armed. If the ESP32 itself dies, the drive faults and
    coasts to a stop.
- **One codebase, three targets.** `state_machine.cpp`, `motor_drive.cpp`, `drive_protocol.cpp` and `protocol.cpp`
  contain no Arduino code. The same unmodified files are compiled into the ESP32 firmware, the host tests and the
  simulator DLL.

---

## Hardware

| Part | Connection | ESP32 pins |
|---|---|---|
| ESP32 dev board | USB to the PC (power and HMI link, UART0) | — |
| ADS1256 24-bit ADC (one board reads both sensors) | VSPI | SCK 18, MISO 19, MOSI 23, CS 25, DRDY 5, RESET 26, SYNC 27 |
| Load cell | ADS1256 AIN0/AIN1 (board terminals AIN1/AIN2), PGA 64 | — |
| LVIT position sensor | ADS1256 AIN2/AIN3 (board terminals AIN3/AIN4), PGA 1 | — |
| Second ADS1256 (old position board, unused) | held in power-down | CS 33, RESET 21, SYNC 22 |
| TD350 motor drive | RS-485 converter on UART2, Modbus address 3, 9600 baud 8E1 | RX 16, TX 17, DE/RE 4 |
| Drive "ready" relay (P06.03/P06.04 = 12) | contact to GND, board pull-up; LOW = ready | 35 (input only) |
| MLX90614 IR thermometer (GY-906) | I²C at 50 kHz | SDA 15, SCL 0 |

The drivetrain runs from the drive, through a 2:1 gearbox and a 5:1 belt, to the scotch yoke. The yoke turns at
`drive Hz / 10` revolutions per second. The drive's maximum output frequency (P00.03) is 60 Hz as shipped.

---

## Safety

> ⚠️ This is a machine with a motor, a crank and a shock under load. The software stops the motor on many faults, but it
> is **not** a safety device. The hardware e-stop, the door interlock and the drive's own safety functions (STO) are
> the safety system. Never reach into the machine while it is powered.

The firmware stops the motor and enters the **safety stop** (`Panic`) when any of these happens:

- the safety circuit opens: e-stop, door, STO, a drive fault, or the RS-485 timeout;
- the force leaves the force limit window (3000 N by default, set in the HMI);
- a sensor input saturates, or the samples stop coming while the motor turns;
- the drive answers with an error, or never reaches or leaves a speed;
- the position stops cycling while the motor turns;
- the stroke can't be found;
- the ADC loses its configuration during a measurement.

The HMI then shows **Safety** and enables **Rearm**. Rearm resets the drive's fault and clears the stop once the safety
circuit is closed again. The yellow reset button on the machine does the same. The
[manual's safety chapter](docs/USER_MANUAL.md#11-safety-stops-and-rearm) lists the messages and what to do about each.

---

## Contributing

- Keep the firmware's logic files free of Arduino code (no `Arduino.h` in `state_machine.*`, `motor_drive.*`,
  `drive_protocol.*`, `protocol.*`, `stroke_tools.h` and the other headers), so the host tests and the simulator still
  build.
- A new command needs the same flag value in `command_flags.h` and `SerialDecoder.cs`, a line in each, a case in
  `StateMachine::handleCommand`, and a host test.
- Run `host_tests\run_tests.bat` and the simulator's `selftest.exe` before committing firmware changes. Then try the HMI
  against the simulator.
- Settings belong in `AppSettings.cs`, with a category, a display name, a description and a range in `Sanitize()`. The
  Options page builds itself from those attributes.

---

## Known limitations

- The HMI runs on Windows only (WinForms).
- The simulator does not simulate drive faults, the RS-485 timeout, the e-stop or door, or ADC faults. Its safety
  circuit is always closed.
- Values marked `TUNE` in `config.h` still have to be checked on the machine.
- `ESP_door_open` / `ESP_door_close` and `GUI_wave_format` are reserved but not used.

---

## License

No license has been chosen for this project yet. Until one is added, all rights are reserved by the authors.
