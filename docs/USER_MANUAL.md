# DynamiX — User Manual

*Shock dyno HMI, simulator and firmware*

This manual is for:
- **operators**, who run tests and read the results (Parts I and II);
- **anyone without the machine**, who wants to try the HMI with the simulator (Part III);
- **maintainers**, who configure and update the ESP32 firmware (Parts IV and V).

The screenshots were taken with the published HMI connected to the simulator. The graph pages show runs measured on the
real machine.

---

## Table of contents

**Part I — Getting started**
1. [What DynamiX does](#1-what-dynamix-does)
2. [Installing and launching the HMI](#2-installing-and-launching-the-hmi)
3. [A tour of the main window](#3-a-tour-of-the-main-window)

**Part II — Using the HMI**

4. [Projects](#4-projects)
5. [Connecting to the machine](#5-connecting-to-the-machine)
6. [Machine states](#6-machine-states)
7. [TAR (empty load)](#7-tar-empty-load)
8. [Bottom out](#8-bottom-out)
9. [Building a test sequence](#9-building-a-test-sequence)
10. [Running a test](#10-running-a-test)
11. [Safety stops and Rearm](#11-safety-stops-and-rearm)
12. [Live view and live data](#12-live-view-and-live-data)
13. [The run list](#13-the-run-list)
14. [Graphs](#14-graphs)
15. [Exporting results](#15-exporting-results)
16. [The Options page](#16-the-options-page)
17. [The message log](#17-the-message-log)
18. [Files and folders](#18-files-and-folders)
19. [How the analysis works](#19-how-the-analysis-works)
20. [Troubleshooting](#20-troubleshooting)

**Part III — The simulator**

21. [What the simulator is](#21-what-the-simulator-is)
22. [Using the simulator](#22-using-the-simulator)
23. [The simulated machine](#23-the-simulated-machine)
24. [Building and testing the simulator](#24-building-and-testing-the-simulator)

**Part IV — Firmware configuration (config.h)**

25. [Before you edit](#25-before-you-edit)
26. [config.h reference](#26-configh-reference)
27. [Values that must match the HMI](#27-values-that-must-match-the-hmi)

**Part V — Deploying the firmware**

28. [Tools](#28-tools)
29. [Uploading with the Arduino IDE](#29-uploading-with-the-arduino-ide)
30. [Uploading with arduino-cli](#30-uploading-with-arduino-cli)
31. [Checking the new firmware](#31-checking-the-new-firmware)
32. [Motor drive settings](#32-motor-drive-settings)

**Appendices**

- [A. Command reference (HMI ↔ ESP32)](#appendix-a--command-reference-hmi--esp32)
- [B. Glossary](#appendix-b--glossary)

---

# Part I — Getting started

## 1. What DynamiX does

A shock dyno strokes a shock absorber at controlled speeds and measures the force it pushes back with. DynamiX does it
with a **scotch yoke**: a crank turns at a steady speed, and the shock moves up and down as a sine wave. For each speed
the machine records the position and the force about 650 times per second. The HMI then turns the recording into the
shock's curves:

- **Force vs. speed**, the main result. Compression is shown as positive and rebound as negative.
- **Force vs. position**, the force through the stroke. It shows the spring part (preload, gas) and any position
  sensitive effect.
- **Force at peak speed**, one point per speed. This is the curve usually given in a shock's data sheet.

A few words used throughout this manual:

| Term | Meaning |
|---|---|
| **Stroke** | The distance between the bottom and the top of the yoke's motion, measured by the machine (for example 75 mm). |
| **Peak speed / target speed** | The highest speed of the sine, in the middle of the stroke: `π × stroke × yoke revolutions per second`. A sequence step's speed is this peak speed. |
| **Cycle** | One full turn of the yoke: bottom → top → bottom. |
| **Static force** | What the shock pushes with when it doesn't move: the preload, plus the gas spring that grows through the stroke. The machine measures it before each run, and the graphs can remove it. |
| **TAR** | The empty load, read with nothing on the load cell (or only the fixture). It is recorded with the runs. |
| **Bottom out** | The machine finds the stroke and parks the yoke at the bottom, which is where a shock is mounted. |
| **Safety stop** | The machine stopped the motor because something was wrong. Only **Rearm** (or the machine's reset button) leaves it. |

## 2. Installing and launching the HMI

The HMI is a portable Windows program: nothing to install.

1. Get the published folder: the zip from the repository's Releases page, or the folder `DynamiX_HMI/publish/` from the
   repository.
2. Put the folder where you like (for example `C:\DynamiX`). Keep all its files together: `DynamiX_HMI.exe` needs the
   DLLs next to it. `DynamiX_Simulator.dll` is only needed for the simulator.
3. Double-click **`DynamiX_HMI.exe`**. If Windows SmartScreen says it protected your PC, click *More info* → *Run
   anyway*. The program is not code-signed.

**Requirements:**
- Windows 10 or 11, 64-bit. The folder is self-contained, so you don't need to install .NET.
- A screen of at least 1600×900. Maximize the window.
- For the machine: a USB port and the driver of the ESP32's USB-serial chip (CP210x or CH340). Windows normally installs
  it the first time the machine is plugged in.

**Updating:** replace the folder's content with the new version. Your settings, sequences and runs live elsewhere (see
[Files and folders](#18-files-and-folders)), so an update doesn't touch them.

## 3. A tour of the main window

![Main window, not connected](images/main-disconnected.png)

The window has three columns.

**Left column: the machine**

| Area | What it does |
|---|---|
| **Connection button** (top: *Not Connected* / *Connected: Shock Dyno*) | Shows the connection status. Click it to show or hide the connection panel under it. |
| **Connection panel** | Port, baud rate, **Connect** and **Disconnect**, plus the status of the last connection attempt. |
| **Sequence Builder** | The name of the next run, the table of speed steps, and **Add**, **Load** and **Save**. |
| **Machine Control** | **Rearm**, **TAR**, **Bottom Out**, **Start Run** and **Abort**. Its title shows the machine's status: *Not Connected*, *Armed* (connected and ready) or *Safety Active*. |

**Centre column: results**

| Area | What it does |
|---|---|
| **Message log** | The newest message at the top. The tick boxes on the right show or hide errors (red), normal messages (black) and debug messages (gray). |
| **Graph tabs** | **Live**, **Force/Pos**, **Force/Speed**, **Peak** and **Time**. The **Options** page takes their place when you open it. |
| **Live data bar** | Position, stroke, force, temperature, the stroke ends, and the static force at the bottom and at the top. |

**Right column: state and data**

| Area | What it does |
|---|---|
| **State** | The machine's current state (*Idle*, *Running*, *Safety*...). |
| **Blank button** next to Options | Starts the Windows screensaver, to protect the screen during long sessions. |
| **Options / Graphs** | Swaps the graph area and the Options page. |
| **Active Project** | The folder where runs are saved, plus **New Project**, **Load Project** and the **...** button (also Load Project). |
| **Runs** | The project's runs. Tick a run or one of its speeds to draw it. **Import Run** and **Export Selected** are above the list. |

Every button and value has a tooltip: hover over it to see what it does.

---

# Part II — Using the HMI

## 4. Projects

A **project** is a folder on disk. The folder's name is the project's name. Every run measured while a project is open
is saved there as a CSV file, and loading a project lists every run file in it.

**You need an open project before you can bottom out or start a run.** Without one, the HMI refuses with
`DENIED: no project selected (New Project or Load Project)`.

![Project and run list](images/panel-project-runs.png)

- **New Project:** a folder picker opens. Go to where the project should live, press **Make New Folder**, name it (that
  is the project's name), select it and press OK.
- **Load Project** or **...**: pick an existing project folder.
- The project is remembered. The next time the HMI starts, it opens that project again. If the folder no longer exists,
  the log says `Project folder not found: ...` and no project is open.
- When the path is too long for the box, it shows the end of the path. Hover over it to see the full path.
- You can't change project while the machine is busy (`DENIED: stop the machine before changing the project`). If some
  runs in the list were never saved (automatic saving is off), the HMI asks before it drops them.

Runs from another project, or from another PC, can be brought in with **Import Run** (see
[The run list](#13-the-run-list)).

## 5. Connecting to the machine

![Connection panel](images/panel-connection.png)

1. Plug in the machine's USB cable. The ESP32 is powered by the PC.
2. Open the connection panel by clicking the connection button if it is hidden.
3. Pick the port in **COM Port**. The list is refreshed each time you open it:
   - **Simulator** is always first (see [Part III](#part-iii--the-simulator));
   - then the COM ports, in number order;
   - the HMI selects the last port of the list, which is usually the machine, since it is often the last device
     plugged in.
4. Leave **Baud rate** at **115200**.
5. Press **Connect**.

The HMI opens the port and sends a handshake. The ESP32 answers within 2 seconds, and then:
- the connection button reads **Connected: Shock Dyno**, the state becomes **Idle**, and *Machine Control* reads
  **Armed**;
- the HMI sends the force limit (see [Safety](#16-the-options-page)) and starts the heartbeat;
- the live graphs start moving.

If nothing answers within 2 seconds, the port is closed and the status reads **Bad device**: it is not the machine, or
the firmware isn't running. Try another port.

**Switching ports:** while connected, pick another port and press **Connect**. The HMI disconnects from the first port
and connects to the new one. Pressing Connect on the port already in use does nothing
(`COMx already connected`).

**Disconnect** closes the port. The ESP32 notices that the HMI is gone and stops the motor within one second.

**The link is watched in both directions:**

| Situation | What happens |
|---|---|
| The HMI closes, crashes, freezes, or the cable is pulled | The ESP32 gets no heartbeat for 1 s and stops the motor. A safety stop stays in place. |
| The ESP32 crashes, reboots, or stops sending | The HMI gets no live data for 1 s, closes the port and shows *Disconnected*. `ESP32 stopped responding: disconnected` or `Serial port closed: disconnected` appears in the log. |
| The ESP32 rebooted, or dropped the HMI after a silence, but the port is still open | The ESP32 answers the next heartbeat with "not connected". The HMI says `ESP32 dropped the link ...: reconnecting` and repeats the handshake by itself. |

A run in progress when the link drops is closed with the points received so far, and saved.

## 6. Machine states

The **State** box (top right) shows where the machine is. The HMI and the ESP32 each have a state machine and follow
each other.

| HMI state | What the machine is doing | Buttons that work |
|---|---|---|
| **Disconnected** | No link. | Connect |
| **Connecting** | Handshake in progress (2 s at most). | — |
| **Idle** | Motor stopped, ready. *Machine Control: Armed*. | TAR, Bottom Out, Start Run, Abort |
| **Bottom out** | Finding the stroke, then parking at the bottom. | Abort |
| **Requesting** | The HMI checked the sequence and asked the ESP32 for a run. | Abort |
| **Calibrating** | The run's calibration: stroke, then static force. | Abort |
| **Starting** | The steps are being sent to the ESP32. | Abort |
| **Running** | The sequence is running, and points are streaming. | Abort |
| **Finished** | The run is over: it is analysed and saved, then the state goes back to Idle at once. | — |
| **Safety** | The ESP32 stopped the motor for safety. *Machine Control: Safety Active*. | Rearm, Abort |

![Machine Control in Idle](images/panel-machine-control.png)

A button clicked in a state that doesn't allow it is refused with a `DENIED: ...` message in the log (for example
`DENIED: TAR only from Idle`). **Abort** always works: it stops the motor and brings the machine back to Idle, except
from a safety stop, which only Rearm clears.

## 7. TAR (empty load)

**TAR** records the force on the load cell right now as the *empty load* of the next runs.

- It works only in **Idle**: the load cell must be still.
- It is instant. The HMI averages the live readings of the last 5 seconds (at least 2 seconds are needed, so right after
  connecting or after a motion, wait a moment).
- The log shows the result, for example `TAR: 113.63 N (average of the last 5.0 s, 26 readings, ±0.02 N)`. The ± is the
  standard deviation: a large one means the load cell wasn't still.
- If there isn't enough data yet: `DENIED: TAR needs 2 s of readings with the machine idle (0.8 s so far)`.

**When to TAR:** with **nothing mounted** (or only the mounting fixture), before mounting the shock. The value is saved in
each run file (`empty_force_N`). When *Remove static force* is **off**, the graphs show the measured force minus this
empty load.

TAR is not the load cell's zero calibration, and it doesn't move the force limit. Both come from the
[sensor calibration](#162-sensor-calibration).

## 8. Bottom out

**Bottom Out** does two things:
1. It turns the yoke slowly (5 Hz at the drive) until the position's range stops growing: that range is the **stroke**.
2. It slows to 2 Hz, waits until the drive reports that speed, then sends the stop as the yoke passes 98 % of the way
   down. The yoke coasts to rest at the bottom.

![Bottom out: the yoke turns, then parks at the bottom](images/bottom-out.png)

When it is done:
- the log says, for example, `Bottom out done: stopped at 99.0% of the stroke (stop sent at 98.0%, 100% = bottom)`;
- the live data bar shows **Stroke**, **Bottom** and **Top**;
- rows of the sequence in mm/s or m/s can now be checked (they need the stroke).

Use Bottom Out:
- after mounting a shock, to bring the yoke to the bottom before tightening;
- before building a sequence in mm/s, so the table can check each speed against the drive's limit.

You don't *have to* bottom out before a run: the run's own calibration measures the stroke again. If the stroke changes
by more than 10 % from the last one measured, the log shows an error (`Stroke changed to ... mm`). It is only a warning
that the shock or the setup changed; the run carries on.

Bottom Out needs an open project and the **Idle** state.

## 9. Building a test sequence

A **sequence** is the list of speeds that a run goes through, in order. Each row is a **step**.

![Sequence builder with a refused row](images/panel-sequence-error.png)

| Column | What to enter |
|---|---|
| **Speed** | A number above 0. A decimal point or a decimal comma both work. |
| unit | **mm/s** (default), **m/s**, **drive Hz** or **yoke RPM**. One click opens the list. |
| **Duration** | A number above 0. |
| unit | **cycles** (default) or **seconds**. |
| **X** | Removes the row. |

**Adding steps:** type a speed in the empty row at the bottom, or press **Add**. A new row takes the units and duration of
the row above it (3 cycles at first). Press Enter to go to the next row.

**Checking as you type:** each row is checked at once.
- A row that can't be run is shaded **pink**. Hover over it to read why.
- A valid row's tooltip shows the step in every unit: peak speed, drive frequency, yoke RPM, number of cycles and
  duration.

![A refused row's tooltip](images/sequence-row-tooltip.jpg)

The reasons a row is refused:

| Message | Meaning |
|---|---|
| `the speed is not a number` / `the speed must be above 0` | Fix the value. |
| `needs 114.6 Hz at the drive, its maximum is 60 Hz` | Too fast for the drive. The highest peak speed is `π × stroke × 6 rev/s` with the default 60 Hz maximum (about 1400 mm/s for a 75 mm stroke). |
| `too slow: ... Hz is below the drive's resolution` | Below 0.01 Hz at the drive. |
| `a speed in mm/s needs the stroke: bottom out first, or use drive Hz or yoke RPM` | Shown when the run starts and the stroke is still unknown. While you edit, such a row is accepted and checked after the run's calibration. |
| `the cycles must be 1 to 255` | One step counts at most 255 cycles. |
| `X s is Y cycles at this speed, it must be 1 to 255` | A duration in seconds is turned into whole cycles at the step's speed. |

Limits: **32 steps** at most per sequence, and **1 to 255 cycles** per step. A duration in seconds is rounded to whole
cycles.

**Choosing speeds:** the machine counts each step's cycles once the yoke's speed is steady, and the analysis averages
them. Three cycles per step is a good default. Low speeds take a long time: a 10 mm/s step on a 75 mm stroke is a 24 s
cycle. A typical sweep from low to high speed, such as 25, 50, 100, 200, 400, 800 and 1200 mm/s, gives a well-spread
Force/Speed curve.

**Run Name:** the name of the next run, which is also its file name. Leave it empty to use the date and time
(`YYMMDD_HHMMSS`). A name already used in the project gets ` 1`, ` 2`... added.

**Save / Load:**
- **Save** writes the table to a `.seq` text file, in `Documents\DynamiX\Sequences` by default.
- **Load** replaces the table with a saved sequence.
- The file format is in [Files and folders](#18-files-and-folders), so sequences can also be written by hand.

## 10. Running a test

**Before you start:**
1. A project is open, and the machine is connected and in **Idle**.
2. *(Recommended)* TAR with nothing mounted, then mount the shock and press **Bottom Out**.
3. Build or load the sequence and type the run name.
4. Close the door. Make sure nothing is in the machine's way.

**Press Start Run.** Here is what happens next:

| Phase | State | What you see |
|---|---|---|
| The sequence is checked | Requesting | `Good configuration sequence`, or `ERROR: Step n: ... Run not requested` (nothing moves) |
| The ESP32 accepts the run | Calibrating | The yoke turns a little more than one cycle at 2 Hz (the stroke), then one slow cycle at 1 Hz (the static force) |
| Calibration result | Starting | `Calibration done: stroke ... static force ... at the bottom, ... at the top`. **F Bot** and **F Top** fill in. The HMI turns each step into a drive frequency with the new stroke and sends the steps. |
| The run | Running | A new entry `<name> (running)` at the top of the run list. Each speed appears under it as soon as its cycles are counted. |
| End | Finished → Idle | The yoke slows down and parks at the bottom. Then `Run saved: <path>` and `Run finished, graph ready` |

![Calibration in progress](images/run-calibrating.png)

![A run in progress: each step is faster than the one before](images/run-running.png)

**During each step:**
1. The ESP32 sets the step's frequency.
2. It waits until the yoke's cycle time is steady and matches the step's speed. The drive's ramp is not counted.
3. It counts the step's cycles, then tells the HMI where they start and end.

The speed you see on the Live graph therefore rises in stages.

**Abort** stops the motor at any time and brings the machine back to Idle.
- The interrupted run stays in the list marked `(running)` until the next run starts or the machine disconnects. It is
  then closed and saved with the points measured so far.
- The speeds that were completely measured can be analysed like any other.

If a step can't be run with the stroke that the calibration measured (for example, the stroke is longer than expected,
so a step in mm/s needs too high a frequency), the run is stopped before the first step with
`ERROR: Step n: ... Run not started`. Nothing is measured.

## 11. Safety stops and Rearm

When the ESP32 detects a problem, it stops the motor at once and enters the **safety stop**:
- the state becomes **Safety** and *Machine Control* reads **Safety Active**;
- **Rearm** is enabled, and TAR, Bottom Out and Start Run are disabled;
- the log shows the reason in red, followed by
  `Safety active: the motor is stopped. Deal with the cause (door, e-stop), then press Rearm`.

![Safety stop](images/safety-stop.png)

![The log of a safety stop](images/safety-stop-log.png)

![Machine Control during a safety stop: only Rearm and Abort are enabled](images/safety-machine-control.png)

| Message (`Safety stop: ...`) | Cause | What to do |
|---|---|---|
| **safety circuit triggered** | The drive's "ready" relay opened: e-stop pressed, door open, STO, a drive fault, or the drive's RS-485 timeout. | Release the e-stop, close the door, check the drive's display, then press Rearm (or the yellow reset button). |
| **excessive force** (with the force and the window in counts) | The load cell read beyond the **Force limit** for 3 samples in a row. | Check the shock and the sequence (too fast for this shock?) and the force limit in Options. Then Rearm. |
| **sensor out of range** | An ADC input is saturated: overload, or a sensor wire is off. | Check the load cell and LVIT wiring. |
| **sensor stalled** | No new sample for 100 ms while the motor was driven. | ADC problem: check the ADC board and its cable. Reboot the ESP32 if it repeats. |
| **drive fault** | The drive answered with an error, or didn't reach or leave a speed in time. | Read the error just before it in the log, and check the drive's display. |
| **no cycles detected** | The motor runs but the position stopped cycling: a belt, coupling or yoke problem, or the position sensor. | Check the mechanics and the LVIT. |
| **stroke not found** | The calibration or the bottom out couldn't find the stroke (too small, or no motion). | Is a shock mounted, and does the yoke turn? Check the LVIT. |
| **internal measurement error** | The ADC lost its configuration in the middle of a measurement. The data since then is bad. | Rearm and run again. If it repeats, check the ADC board's power and cable. |

**Rearm:**
- It tells the ESP32 to reset the drive's fault. When the safety circuit is closed, the stop is cleared: `Safety cleared`,
  and the state goes back to **Idle**.
- If the circuit is still open (e-stop pressed, door open), the ESP32 waits 1.5 s for it to close, then says so. The
  machine stays stopped until the cause is gone. Press Rearm again after fixing it.
- The **yellow reset button** on the machine also clears a safety-circuit stop: once the relay closes again, the ESP32
  clears the stop by itself and the HMI goes back to Idle.

![Rearm in the log](images/rearm-log.png)

A safety stop survives reconnecting: the ESP32 keeps repeating it until it is cleared.

## 12. Live view and live data

### The Live tab

![Live tab, connected and idle](images/main-connected-idle.png)

The **Live** tab shows the force and the position for the last 10 seconds.
- **While idle**, it shows the ESP32's status readings, 5 per second.
- **During a run**, it shows every measured point, about 650 per second.

The line above the graphs gives the mean and standard deviation of the last second, for example
`force 113.63 ± 0.01 N (std)  position 20.222 ± 0.0005 mm (std)`. Use it to check the sensor noise, or that the load
cell is still before a TAR. *Live view refresh* in the Options sets how often the graphs are redrawn.

### The live data bar

![Live data bar](images/panel-live-data.png)

| Field | Meaning |
|---|---|
| **Position** | Position now (mm). |
| **Stroke** | Stroke length from the last bottom out or calibration. `-` before the first one. |
| **Bottom** / **Top** | Positions of the two ends of the stroke. |
| **Force** | Force now (N), from the sensor calibration. TAR is not subtracted. |
| **F Bot** / **F Top** | The static force at the bottom and at the top, from the last run calibration. |
| **Temp** | The damper's temperature from the IR sensor (°C). `0` means no valid reading for a second (sensor missing or unreadable). |

The values use the sensor calibration. If *Convert to units* is off in the Options, they are raw ADC counts.

## 13. The run list

![The run list with a run expanded](images/panel-runs-expanded.png)

The list shows every run of the project, newest first. Each run is a branch, and its speeds are the leaves (for example
`50 mm/s`, or the drive frequency for a run without a known stroke).

- **Tick a speed** to draw it. **Tick a run** to draw all its speeds (or none). A run stays ticked while at least one of
  its speeds is.
- Runs loaded with a project start unticked. A new run, or an imported one, starts ticked.
- Hover over a run to see its file. Hover over a speed to see its drive frequency, number of cycles and temperature.
- **Colours:** every run gets a colour from the palette and keeps it. Click the colour square to choose another. Its
  speeds use shades of the run's colour (see *Shift graph colours* in Options). A speed can also be given its own colour.

**Right-click a run** for its menu:

![Run menu](images/run-context-menu.jpg)

| Item | What it does |
|---|---|
| **Show all speeds / Hide all speeds** | Ticks or unticks every speed of the run. |
| **Default colour** | Goes back to the palette colour. |
| **Save summary...** | Exports this run's peak values (see [Exporting](#15-exporting-results)). |
| **Save points as...** | Writes a copy of the run's raw data file wherever you choose. |
| **Show in folder** | Opens Explorer on the run's file. |
| **Delete file...** | Deletes the run's file from the project, after a confirmation. It can't be undone. |
| **Remove from list** | Takes the run off the list. The file stays in the project and comes back the next time the project is loaded. A run that was never saved asks for confirmation. |

A run still being measured has nothing final to save, so most items are greyed out for it.

**Import Run** copies run files (`.csv`) from anywhere into the project folder and lists them, ticked.
- Files that are not DynamiX runs are refused.
- If the name is already used, the copy gets ` 1`, ` 2`... added.

## 14. Graphs

The Force/Pos, Force/Speed, Peak and Time tabs draw the ticked runs and speeds. They are redrawn whenever the selection or
a setting changes. The analysis is redone from the raw data each time, so changing a filter or an option applies to
every run, old ones included.

### Controls (every plot)

| Action | Effect |
|---|---|
| Mouse wheel | Zooms both axes around the cursor. With **Shift**: X only. With **Shift + Ctrl**: Y only. |
| Left-drag | Zooms to the box. |
| Right-drag | Pans. |
| Double-click | Back to the full view. |
| Hover | Shows the nearest point's values. |

The legend is in the top-left corner. With one run shown, it lists the speeds. With several, it lists *run + speed*.

### Absolute speed and Remove static force

The Force/Pos, Force/Speed and Peak tabs have two checkboxes at the top. They change the same settings as the Options
page (section *3. Analysis*), and the change is saved at once.
- **Absolute speed:** compression and rebound are both drawn at positive speed. Compression stays above zero force and
  rebound below. Untick it for a signed speed axis (compression to the right, rebound to the left).
- **Remove static force:** subtracts the static force line (preload plus gas spring, from the run's calibration), so only
  the damping force is left. Untick it to see the force as measured, less the TAR.

*Show analysis checkboxes* in Options → *6. Display* hides them.

### Force/Pos

![Force vs position](images/graph-force-pos.png)

Force against position (mm above the bottom of the stroke), one line per measured cycle. Compression runs along one
side of the loop and rebound along the other. The loops grow with speed. Use this view to check that the cycles repeat,
and to see any position-sensitive behaviour.

### Force/Speed

![Force vs speed, absolute speed](images/graph-force-speed.png)

The main result: force against speed. By default it draws the **average cycle** of each speed: each cycle is resampled
over its period and the cycles are averaged point by point. Turn *Average the cycles* off in Options to draw every
cycle, which shows how repeatable a detail is.

With *Absolute speed* off:

![Force vs speed, signed speed](images/graph-force-speed-signed.png)

### Peak

![Force at peak speed](images/graph-peak.png)

One point per speed: the force at the step's peak speed, averaged where the speed is within 2 % of its peak, then over
all the step's cycles. There is one line per run (two branches with *Absolute speed*). This is the curve of a shock's
data sheet, and the values that [Export](#15-exporting-results) writes.

### Time

![Whole run against time](images/graph-time-sim.png)

The **first ticked run**, whole, against time: force as measured, position above the bottom, and speed. The plots share
the time axis. Use it to see the calibration, the speed changes and the bottom out, or to look for a glitch. Long runs
are thinned out to 6000 points for drawing.

## 15. Exporting results

**Export Selected** (above the run list) writes one summary file for every run that has at least one speed ticked.
A run's menu → **Save summary...** writes just that run. A file dialog lets you choose:

- **Excel workbook (`.xlsx`):** a formatted table with borders and a merged title, one block per run.
- **CSV (`.csv`):** the same table as text (UTF-8 with a BOM, so Excel shows accents properly).

Each block has the run's name, the column headers, the units, a zero row, and one row per ticked speed, sorted by
target speed:

| Target Velocity | Compression Velocity | Compression Force | Rebound Velocity | Rebound Force |
|---|---|---|---|---|
| mm/s | mm/s | N | mm/s | N |
| 0 | 0 | 0 | 0 | 0 |
| 50 | 49 | 105 | 49 | −160 |
| ... | | | | |

- Velocities are the measured peak speeds. The rebound speed is written as a positive number, and the rebound force
  keeps its sign.
- In SI, values are whole mm/s and N. In imperial, they are 0.01 in/s and 0.1 lbf.
- The forces follow *Remove static force*.

The **raw data** of a run is its CSV file in the project folder (see [Files and folders](#18-files-and-folders)).
**Save points as...** writes a copy wherever you need it.

## 16. The Options page

Press **Options** (top right) to replace the graphs with the Options page, and **Graphs** to go back. It has three tabs.

### 16.1 Settings

![Options: Settings](images/options-settings.png)

Every setting is listed with its current value. Select one to read its description at the bottom of the page. A change
applies and is **saved at once** to `%AppData%\DynamiX\settings.xml`, and every loaded run is analysed again. The status
line at the bottom confirms the save. A value outside its range is put back within it.

| Category | Setting | Default | Description |
|---|---|---|---|
| 1. General | **Units** | SI | SI (N, mm, mm/s) or Imperial (lbf, in, in/s). Only changes what is shown and exported. |
| | **Data folder** | `Documents\DynamiX` | Where the sequences and the sensor calibration history are kept. Runs live in the project folder instead. |
| | **Save runs automatically** | True | Saves every finished or interrupted run to the project folder. Turned off, runs exist only in the list until saved with *Save points as...*. |
| | **Live view refresh (ms)** | 200 | How often the live graphs are redrawn (50 to 1000). Raise it on a slow PC. |
| 2. Machine | **Bottom is at high position** | False | Which end of the position sensor's range is the bottom. Must match `BOTTOM_AT_HIGH_POSITION` in the firmware. |
| | **Top of stroke is compression** | True | Moving towards the top compresses the shock, so a positive speed is compression. |
| | **Max drive frequency (Hz)** | 60 | The highest drive frequency a step may ask for. Set it to the drive's P00.03. |
| | **Dead centre hysteresis (mm)** | 2 | How far the position must turn back for a dead centre to count when the cycles are cut out. |
| 3. Analysis | **Filter cut-off (Hz)** | 150 | Zero-phase low-pass filter applied to force and position. 0 turns it off. Lower is smoother but hides fast detail. |
| | **Speed window (ms)** | 8 | The speed is the slope of a line fitted through the position over this window. Wider is smoother, with rounder peaks. |
| | **Position delay (ms)** | 0 | Shifts the position earlier, to make up for a delay of the position sensor (−50 to 50). Use it to close a small loop in the Force/Speed curve. |
| | **Absolute speed** | True | See [Graphs](#absolute-speed-and-remove-static-force). |
| | **Remove static force** | True | See [Graphs](#absolute-speed-and-remove-static-force). |
| | **Average the cycles** | True | Force/Speed draws one average cycle per speed (True) or every cycle (False). |
| 4. Safety | **Force limit (N)** | 3000 | The motor stops when the force is further than this from the load cell's absolute zero. It is computed from the hardware calibration, never from the TAR, and sent to the ESP32 at every connection and change. |
| 5. Sensor calibration | **Convert to units** | True | Debug switch. Off: raw ADC counts are shown and analysed. The force limit always uses the calibration. |
| | **Force (N per count)** | 0.0050718 | Load cell scale. Set it with *Set gain* (section 16.2). |
| | **Force zero (counts)** | −18469 | ADC counts at zero force. Set it with *Zero force*. |
| | **Position (mm per count)** | 0.000056267 | Position sensor scale. |
| | **Position zero (counts)** | 767909 | ADC counts at 0 mm. It only shifts the position shown: the analysis measures from the bottom of the stroke. |
| | *Force zero set / Force gain set / Position set* | — | Read only: when and how each was last set. |
| 6. Display | **Shift graph colours** | 16 | How much the colour of each speed moves away from the run's colour (0 to 255, 255 = a full turn of the colour wheel). 0 gives every speed the run's colour. |
| | **Show analysis checkboxes** | True | Shows the two checkboxes at the top of the Force/Pos, Force/Speed and Peak tabs. |

### 16.2 Sensor calibration

![Options: Sensor calibration](images/options-calibration-crop.png)

The **Live readings** box shows the force and position now, in raw counts and in units. Each tool uses the average of the
last three readings (about 0.6 s). The machine must be connected.

**Force calibration:**
1. With **nothing** on the load cell, press **Zero force (nothing on the load cell)**. The current reading becomes 0 N.
2. Put a known weight on it, or apply a known force, and enter it in **Known force (N)** (positive in compression). Press
   **Set gain from the known force**. The reading must be at least 200 counts from the zero.

**Position calibration:**
1. Move the stroke to a known position. Enter it in **Position A (mm)** and press **Capture A**.
2. Move to a second known position, at least 1000 counts away. Enter it in **Position B (mm)** and press **Capture B**.
3. Once both points are captured, the scale and the zero are computed and applied.

Every change is:
- saved to the settings, with its date and method shown in *Force zero set* and the other read-only fields;
- added as a line to `sensor_calibration_history.csv` in the data folder;
- sent to the ESP32 as the new force limit window, since the limit depends on the force calibration.

Runs are stored in mm and N, so recalibrating doesn't change the runs already saved.

### 16.3 ESP32 and files

![Options: ESP32 and files](images/options-esp-files.png)

| Button | What it does |
|---|---|
| **Send the force limit again** | Sends the force limit window to the ESP32 again. It is normally sent automatically. |
| **Reboot the ESP32** | Stops the motor and restarts the ESP32. The HMI loses the link and reconnects by itself. |
| **Open the data folder** | Opens the data folder in Explorer. |
| **Reload the settings file** | Reads `settings.xml` again, for example after editing it by hand. |
| **Reset the sensor calibration to the defaults** | Puts the four calibration values back to the defaults, after a confirmation. |

## 17. The message log

![Message log](images/panel-log.png)

The newest message is at the top, with its time. The last 100 messages are kept and 20 are shown.

| Colour | Level | Examples |
|---|---|---|
| Black | Message | `Bottom out done...`, `Run saved: ...`, `TAR: ...` |
| Red | Error | `ERROR ...`, `DENIED ...`, `Safety ...`, messages from the ESP32 flagged as errors |
| Gray | Debug | Progress details from the ESP32 (hidden by default) |

The **Error**, **Message** and **Debug** checkboxes show or hide each level. Turn on **Debug** to follow the details of a
run: speed settling, cycle counts, the stroke change of each calibration.

Messages that start with `BOOT:` come from the ESP32 when it starts, followed by the reason for the restart. For example,
`BOOT: POWERON`, `SW_RESET` (after Reboot), `BROWNOUT` (the supply dipped) or `PANIC` (a crash). A `BROWNOUT` or `PANIC`
that you didn't expect is worth reporting.

## 18. Files and folders

| What | Where | Format |
|---|---|---|
| Settings | `%AppData%\DynamiX\settings.xml` | XML. Written at each change, through a temporary file so it can't be left half-written. |
| Runs | the project folder, `<run name>.csv` | See below |
| Sequences | `<data folder>\Sequences\*.seq` | See below |
| Sensor calibration history | `<data folder>\sensor_calibration_history.csv` | `date,change,ForceNPerCount,ForceZeroCounts,PositionMmPerCount,PositionZeroCounts` |
| Summaries | wherever you save them | `.xlsx` or `.csv` |

### Run file (`.csv`)

A header of `#` lines, then one line per sample:

```text
# DynamiX run v1
# name: Demo sweep
# date: 2026-12-12T13:37:23
# notes:
# bottom_position_mm: 19.999036077
# top_position_mm: 44.999814585
# bottom_force_N: 112.2997956
# top_force_N: 212.6250714
# empty_force_N: 113.62763185384614
# step: 0, 6.365999563289018, 3, 3.716, 8.426, 22.01, 22.04, 50
# step: 1, 12.731999126578035, 3, 10.89, 13.248, 22.04, 22.12, 100
# ...
# position and force are as measured: + = compression, static force (preload, gas) NOT removed
time_s,position_mm,force_N,step
0.000000,44.1904,203.014,-1
0.002000,44.1852,202.882,-1
...
```

- The `bottom_` and `top_` lines are the run's calibration: the stroke ends and the static force at each end.
  `empty_force_N` is the TAR (0 if there was none).
- Each `step:` line is: index, drive Hz, planned cycles, start time (s), end time (s), temperature at the start and at
  the end (°C, empty if unknown), target speed (mm/s).
- `step` in the data is the step a sample belongs to, or `-1` outside the counted cycles (ramps, calibration, bottom
  out).
- Position and force are stored **as measured** (after the sensor calibration). Nothing is removed, so a run can always
  be analysed again with other settings.
- Only files whose first line starts with `# DynamiX run` are listed as runs. Summaries and other CSV files in the
  folder are ignored.

### Sequence file (`.seq`)

```text
# DynamiX test sequence: speed, speed unit, duration, duration unit
50, mm/s, 3, cycles
100, mm/s, 3, cycles
5, drive Hz, 10, seconds
```

- One step per line. Text after a `#` is a comment.
- Units are any of `mm/s`, `m/s`, `drive Hz`, `yoke RPM` and `cycles`, `seconds` (any case).
- Numbers use a decimal point.

## 19. How the analysis works

The analysis runs on the HMI, from the raw data of each run, every time a run is shown or a setting changes:

1. **Cutting into steps.** The ESP32 sends the start and end time of each step's counted cycles. The samples in between
   belong to that step.
2. **Cutting into cycles.** Each step is cut at its bottom dead centres. A dead centre counts once the position turns back
   by *Dead centre hysteresis*. Only whole cycles are kept. With three cycles or more, cycles much shorter or longer than
   the median (less than 0.6× or more than 1.6×) are dropped as glitches.
3. **Filtering.** Force and position are low-pass filtered both ways, with *Filter cut-off*. Filtering both ways adds no
   time shift. A margin of samples on each side lets the filter settle.
4. **Speed.** The speed is the slope of a least-squares line through the position over *Speed window*. If set, the
   position is first shifted by *Position delay*. The sign is set so that compression is positive.
5. **Static force.** With *Remove static force* on, the force of the static force line at that position is subtracted.
   The line comes from the run's calibration:
   - its **level** is the mean of the forces at the two dead centres, where the speed is near zero;
   - its **slope** is the mean of the force/position slopes of the compression and rebound branches, through the middle
     of the stroke (20 to 80 %), during one slow cycle.

   With the option off, only the TAR is subtracted.
6. **Peaks.** For each cycle, the compression and rebound peak speeds, and the mean force where the speed is within 2 % of
   each peak. These are averaged over the step's cycles.

The machine's own work, on the ESP32:
- it waits for each step's speed to be steady before counting;
- it counts the cycles with a band at 30 % and 70 % of the stroke;
- it measures the stroke and the static force before every run.

## 20. Troubleshooting

| Problem | Likely cause and fix |
|---|---|
| The machine's port isn't in the list | Open the list again: it refreshes each time. Check the cable (some USB cables are charge-only) and the driver in Device Manager. |
| `Bad device` after Connect | That port isn't the machine, or the firmware isn't running. Try another port, or reset the ESP32 (unplug and plug in again). If it still fails, upload the firmware again ([Part V](#part-v--deploying-the-firmware)). |
| The connection drops by itself | `ESP32 stopped responding`: power or USB trouble, or the ESP32 restarted. Look for a `BOOT:` message and its reason. Avoid USB hubs. |
| `DENIED: no project selected` | Open or create a project first. |
| `DENIED: ... only from Idle` | Wait for the current action to end, or press Abort. |
| TAR refused | Wait 2 s in Idle after connecting or after any motion. |
| Rows shaded pink | Hover over the row to read why (see [the table](#9-building-a-test-sequence)). |
| `ERROR: Step n: ... Run not started` after the calibration | The stroke the calibration measured makes a step too fast for the drive. Lower that step's speed or the number of cycles. |
| Safety stop: excessive force | The shock is too stiff for the speed, or the force limit is set too low, or the force calibration is wrong. |
| Safety stop: safety circuit triggered | E-stop, door, or a drive fault. Check the drive's display, fix the cause, press Rearm or the yellow button. |
| Safety stop: no cycles detected | The yoke isn't moving although the motor turns: belt, coupling, or the position sensor. |
| Temperature reads 0 | No valid reading from the IR sensor for a second: check its wiring (SDA 15, SCL 0). |
| The Force/Speed curve has a small loop at low speed | Try a few ms of *Position delay*, or a lower *Filter cut-off*. |
| Graphs show huge numbers | *Convert to units* is off, so you are seeing raw counts. |
| A run is still marked `(running)` after an Abort or a safety stop | It is closed and saved when the next run starts or the machine disconnects. |
| The HMI is slow during runs | Raise *Live view refresh*, or tick fewer runs. |
| The ESP32 won't start after a power cycle | GPIO 0 (the IR sensor's SCL) is a boot pin. If the sensor holds it low at reset, the ESP32 starts in download mode. Unplug the sensor, reset, and plug it in again. |

---

# Part III — The simulator

## 21. What the simulator is

The simulator is the shock dyno **without the machine**. `DynamiX_Simulator.dll` contains the ESP32 firmware's own logic,
compiled **unmodified** for the PC:
- the state machine;
- the motor drive commands;
- the Modbus frames;
- the HMI protocol.

It runs against a simulated drive, scotch yoke, shock, load cell, position sensor and IR thermometer. The HMI talks to it
exactly as it talks to the ESP32: same bytes, same commands, same timing. Only the transport is different: function calls
instead of a COM port.

Use it to:
- learn the HMI and train operators without tying up the machine;
- try sequences, settings and graphs;
- test HMI or firmware changes before running them on the machine. A firmware change is in the simulator after a
  rebuild.

## 22. Using the simulator

1. Make sure `DynamiX_Simulator.dll` is next to `DynamiX_HMI.exe`. It is in the published folder.
2. Open a project, as for the machine.
3. In the connection panel, pick **Simulator**, the first entry of the COM port list, and press **Connect**. The log
   shows `Simulator Connected` and `BOOT: SIMULATOR`.
4. Everything works as on the machine: TAR, Bottom Out, sequences, runs, Abort, Reboot, the force limit and safety stops.

**To see a safety stop:**
1. Set *Force limit* to 150 N in the Options.
2. Start a run. The calibration pushes the force above 150 N, and the machine stops with `Safety stop: excessive force`.
3. Set the limit back to 3000 N and press **Rearm**.

If the DLL is missing, choosing *Simulator* says so, and the rest of the HMI works normally.

The simulator runs in real time: a run takes as long as on the machine. Each **Connect** starts a fresh simulated machine.

## 23. The simulated machine

The machine's numbers are at the top of the `Plant` section of `DynamiX_Simulator/sim.cpp`:

| Quantity | Value |
|---|---|
| Stroke | 25 mm, with the bottom at 20 mm in the sensor's frame |
| Drive → yoke | 10 drive Hz per yoke revolution per second; drive ramp 15 Hz/s |
| Fixture on the load cell | 13.4 N (what it reads with no shock) |
| Shock: preload / gas spring | 100 N, plus 4 N/mm |
| Damping, compression | 1.8 N·s/mm, plus 0.0025 N·(s/mm)² |
| Damping, rebound | 3.5 N·s/mm, plus 0.0008 N·(s/mm)² |
| Detail locked to position | a 2 N sawtooth every 1.25 mm, so the graphs have fine detail to show |
| Noise | 0.3 N on the force, 0.002 mm on the position |
| Temperature | starts at 22 °C. The damping power heats it (800 J/K) and it cools towards the room (time constant 180 s). |
| Sensor scales | equal to the HMI's default calibration, so it shows sensible mm and N without calibrating |

A shock is mounted from the start.

**What is not simulated:**
- drive faults and the RS-485 timeout;
- the e-stop and the door (the safety circuit is always closed);
- ADC faults.

The force limit, no-cycle and stroke checks work, because they are firmware logic.

## 24. Building and testing the simulator

You only need this if you change the firmware or the simulator. The published HMI already contains a DLL.

1. Install Visual Studio 2022 with the *Desktop development with C++* workload.
2. Run `DynamiX_Simulator\build.bat`. If `vcvars64.bat` isn't in the path the script expects, set the `VCVARS`
   environment variable to it first.
3. The script writes `DynamiX_Simulator\bin\DynamiX_Simulator.dll` and `bin\selftest.exe`.
4. Run `bin\selftest.exe`. It drives the DLL like the HMI does, at 4× speed, and ends with `SIM OK`:
   handshake, bottom out (expects 25 mm), calibration, a two-speed run, and a reboot.
5. Build or publish the HMI. Its project copies the DLL next to the exe when it exists.

How it works, for developers:
- `sim.cpp` replaces the parts of the firmware that touch hardware:
  - `GuiLink` with byte queues;
  - `DriveLink` with a simulated drive that answers the Modbus frames, with a 12 ms delay;
  - `PointBuffer` with the same ring buffer, without the lock;
  - the sensors and safety relay with the `Plant`.
- A worker thread repeats `loop()` of the `.ino` every 2 ms, in real time.
- The C interface (cdecl) is `dynamix_sim_open`, `close`, `write`, `read`, `available`, `set_shock_mounted`,
  `set_speed` (tests only) and `version`.
- On the HMI side, `Serial/DynoPort.cs` looks like a `SerialPort`, except that the name "Simulator" goes to the DLL.

---

# Part IV — Firmware configuration (config.h)

## 25. Before you edit

Every pin, link speed, ADC setting, timing and threshold of the firmware is in
[`DynamiX_Firmware/config.h`](../DynamiX_Firmware/config.h), with a comment for each.

- Values marked **TUNE** were set from tests and may still need adjusting on the machine.
- `config.h` has no Arduino include on purpose: it is also compiled by the host tests and the simulator. Keep it that
  way.
- After any change:
  1. run the host tests (`DynamiX_Firmware\host_tests\run_tests.bat`);
  2. rebuild the simulator if you use it;
  3. upload the firmware ([Part V](#part-v--deploying-the-firmware)).
- Some values must match the HMI (see [section 27](#27-values-that-must-match-the-hmi)).

> ⚠️ Changing the safety values (force limit default, stall and timeout times, the safety circuit's level) changes how
> the machine protects itself and its operator. Test every such change with the simulator and with the host tests, then
> on the machine at low speed.

## 26. config.h reference

### Pins (`namespace Pins`)

| Constant | Value | Meaning |
|---|---|---|
| `ADC_SCK`, `ADC_MISO`, `ADC_MOSI`, `ADC_CS` | 18, 19, 23, 25 | ADS1256 #1 on VSPI. It reads both sensors. |
| `ADC_DRDY`, `ADC_RESET`, `ADC_SYNC` | 5, 26, 27 | ADS1256 #1 control lines. |
| `UNUSED_ADC_CS`, `UNUSED_ADC_RESET`, `UNUSED_ADC_SYNC` | 33, 21, 22 | The second ADS1256 board, held in power-down so its clock can't disturb the first one. |
| `DRIVE_RX`, `DRIVE_TX`, `DRIVE_DE_RE` | 16, 17, 4 | RS-485 converter to the TD350 drive (UART2). |
| `DRIVE_READY` | 35 | The drive's "ready" relay (input only, no internal pull-up). |
| `DRIVE_READY_LEVEL` | `LOW` | The pin's level when the drive is ready. The relay shorts the pulled-up pin to GND, so a cut wire reads "not ready". |
| `TEMPERATURE_SDA`, `TEMPERATURE_SCL` | 15, 0 | MLX90614 I²C. GPIO 0 is a boot pin (see [Troubleshooting](#20-troubleshooting)). |

### Links and main loop (`namespace Config`)

| Constant | Value | Meaning |
|---|---|---|
| `GUI_BAUD` | 115200 | USB serial to the HMI. The HMI's baud rate must match. |
| `DRIVE_BAUD` | 9600 | Modbus RTU to the drive, 8E1. Must match the drive's settings. |
| `LOOP_PERIOD_MS` | 2 | The main loop and the state machine run every 2 ms (500 Hz). |
| `HEARTBEAT_PERIOD_MS` | 200 | Live data to the HMI, and the keep-alive to the drive when nothing else was sent. |
| `DRIVE_COMM_TIMEOUT_DECISECONDS` | computed (3 = 0.3 s) | The drive's RS-485 timeout (P14.04), written to its RAM at boot. If the ESP32 dies, the drive faults (CE) and coasts to a stop. |
| `GUI_TIMEOUT_MS` | 1000 | No command from the HMI for this long: motor stopped, back to Idle. |

### ADC

| Constant | Value | Meaning |
|---|---|---|
| `ADC_STATUS` | `0x00` | MSB first, auto-calibration off, input buffer off (the buffer clipped the load cell). |
| `ADC_DRATE` | `0xB0` (2000 SPS) | About 650 force/position pairs per second. `0xA1` gives 1000 SPS (fewer pairs than the loop rate). `0xC0` gives 3750 SPS (more, but noisier). |
| `ADC_MUX_FORCE`, `ADC_ADCON_FORCE` | `0x01`, `0x06` | Load cell on AIN0/AIN1, PGA 64. |
| `ADC_MUX_POSITION`, `ADC_ADCON_POSITION` | `0x23`, `0x00` | LVIT on AIN2/AIN3, PGA 1. |
| `ADC_SPI_HZ` | 1 MHz | SPI clock. |
| `ADC_CONVERSION_TIMEOUT_MS`, `ADC_MAX_FAILURES`, `ADC_RETRY_MS` | 10, 20, 2000 | A conversion that takes too long counts as a failure. After 20 in a row the ADC is restarted. |
| `ADC_CHECK_PERIOD_MS` | 100 | The ADC's registers are read back and repaired if wrong. A repair during a measurement is a safety stop. |
| `ADC_RECOVERY_REPORT_MS` | 1000 | At most one "ADC recovered" message per second. |

### Sensors

| Constant | Value | Meaning |
|---|---|---|
| `INVERT_FORCE` | `true` | Negates the force as soon as it is read, so compression is positive everywhere after the ADC: failsafe, live data, points. Same as swapping the load cell's signal wires. |
| `FORCE_NEWTON_PER_COUNT` | 0.004575 | Only used in messages and for the default force window. The HMI's calibration is the one that counts. |
| `TEMPERATURE_I2C_HZ` | 50 kHz | I²C speed (the sensor allows 100 kHz; slower gives margin on long wires). |
| `TEMPERATURE_I2C_TIMEOUT_MS` | 20 | A stuck bus gives up after this long. |
| `TEMPERATURE_PERIOD_MS` | 200 | One reading per live data message. |
| `TEMPERATURE_STALE_MS` | 1000 | No valid reading (checksum OK) for this long: the temperature is sent as 0 (unknown). |
| `TEMPERATURE_RECOVERY_FAILURES` | 5 | Failed readings in a row before the I²C driver is restarted. |

### Safety

| Constant | Value | Meaning |
|---|---|---|
| `FORCE_FAILSAFE_ENABLED` | `true` | The force limit check. |
| `DEFAULT_FORCE_MIN_COUNTS`, `DEFAULT_FORCE_MAX_COUNTS` | ±(3000 N in counts) | The force window until the HMI sends its own on connection. |
| `SAFETY_CONSECUTIVE_SAMPLES` | 3 | The limit must be exceeded this many samples in a row, after a median-of-5 spike filter. |
| `ADC_RAIL_MARGIN` | 16 | A reading this close to the end of the 24-bit range counts as saturated. |
| `SENSOR_STALL_MS` | 100 | No new sample for this long while the motor is driven: safety stop. |
| `SAFETY_TRIP_MS` | 10 | The relay must be open this long to trip (filters glitches). |
| `SAFETY_CLEAR_MS` | 200 | The relay must be closed this long before a safety-circuit stop clears. |
| `SAFETY_REARM_WAIT_MS` | 1500 | After Rearm with the circuit still open: wait this long before saying it can't be cleared. |

### Motor drive and speeds

| Constant | Value | Meaning |
|---|---|---|
| `DRIVE_QUERY_PERIOD_MS` | 200 | How often the drive's running frequency is read while slowing down. |
| `SPEED_TOLERANCE_CENTIHZ` | 50 (0.5 Hz) | "At speed" tolerance for the calibration's slow-down. |
| `SPEEDUP_ASSUMED_MS`, `SPEEDUP_TIMEOUT_MS` | 3000, 10000 | No answer from the drive: assume it is at speed after 3 s. An answer that never reaches the speed: safety stop after 10 s. |
| `DRIVE_TO_YOKE_RATIO` | 10 | Drive Hz per yoke revolution per second. **Must match the HMI.** |
| `DRIVE_FREQUENCY_OFFSET_CENTIHZ` | 10 | Measured: the yoke turns as if the drive ran 0.1 Hz faster than set. Used when checking a step's speed. |
| `SETTLE_TARGET_PERMILLE` | 40 (TUNE) | A cycle time within 4 % of the expected one is "on target". |
| `SETTLE_AGREE_PERMILLE` | 30 (TUNE) | Two cycle times within 3 % of each other: the speed is steady. |
| `SETTLE_BAND_PERMILLE` | 50 | Hysteresis of the mid-stroke crossing used to time cycles. |
| `SETTLE_STEADY_PERIODS`, `SETTLE_OFF_TARGET_PERMILLE` | 8, 250 | A speed that is steady but off target is accepted after 8 cycles if it is within 25 % (slip). |
| `SETTLE_SINGLE_CYCLE_US` | 1 s | Steps with cycles this long need only one on-target cycle. |
| `SETTLE_TIMEOUT_CYCLES` | 4 | Not settled after `SPEEDUP_TIMEOUT_MS` plus this many cycles: safety stop. |

### Stroke search, calibration and run

| Constant | Value | Meaning |
|---|---|---|
| `STROKE_MIN_RANGE_COUNTS` | 20000 (TUNE) | Smallest range that counts as a stroke (about 1 mm). |
| `STROKE_MIN_TIME_MS`, `STROKE_SETTLE_MS`, `STROKE_TIMEOUT_MS` | 3000, 2000, 20000 | Bottom out's stroke search: look for at least 3 s; the range unchanged (within 1 %) for 2 s means found; nothing after 20 s is a safety stop. |
| `CALIBRATION_CENTIHZ` | 200 (2 Hz, TUNE) | Drive frequency while the calibration finds the stroke. |
| `CALIBRATION_FIT_CENTIHZ` | 100 (1 Hz, TUNE) | Drive frequency of the slow static-force cycle. |
| `CALIBRATION_END_WINDOW_PERMILLE` | 20 (TUNE) | Size of the window at each end of the stroke where the dead-centre force is averaged, in 0.1 % of the stroke (20 = 2 %). |
| `STROKE_TURN_HYSTERESIS_COUNTS` | range / 2 | A turn at an end counts once the position has come back this far. |
| `CALIBRATION_TIMEOUT_MS` | 90000 (TUNE) | The whole calibration motion must finish within this time. |
| `CYCLE_LOW_PERCENT`, `CYCLE_HIGH_PERCENT` | 30, 70 | Cycle counting band: one cycle is going above 70 % of the stroke and back below 30 %. |
| `CYCLE_TIMEOUT_CYCLES`, `CYCLE_TIMEOUT_MIN_MS` | 3, 2000 | No cycle within 3 cycle times (at least 2 s) while counting: safety stop. |
| `ARMED_TIMEOUT_MS` | 30000 | A run accepted but never started goes back to Idle. |

### Bottom out

| Constant | Value | Meaning |
|---|---|---|
| `BOTTOM_OUT_SEARCH_CENTIHZ` | 500 (5 Hz, TUNE) | Speed of the bottom out's stroke search. |
| `BOTTOM_OUT_CENTIHZ` | 200 (2 Hz) | Speed before the stop. Slower overshoots less. |
| `BOTTOM_OUT_TOLERANCE_CENTIHZ`, `BOTTOM_OUT_SETTLE_MS` | 20 (0.2 Hz), 500 | The drive must report the bottom-out speed within 0.2 Hz, for 0.5 s. |
| `BOTTOM_OUT_ASSUMED_MS`, `BOTTOM_OUT_TIMEOUT_MS` | 15000, 40000 | No answer: assume the speed is reached after 15 s. Never reached: safety stop after 40 s. |
| `BOTTOM_AT_HIGH_POSITION` | `false` (TUNE) | `true` if the LVIT reads its highest value at the bottom. **Must match the HMI.** |
| `BOTTOM_OUT_STOP_PERMILLE` | 980 (TUNE) | The stop is sent when the yoke, on its way down, passes 98 % of the stroke. Adjust it from the reported stop position (`stopped at 99.0%`). |
| `BOTTOM_OUT_SEEK_TIMEOUT_MS` | 20000 | The stop point never passed: safety stop. |
| `BOTTOM_OUT_STOPPED_SETTLE_MS` | 500 | Pause after the drive reports 0 Hz, before the position is read. |

Other limits live in the headers:
- `MAX_SEQUENCE_STEPS = 32` is in `state_machine.h`;
- the point buffer's size is in `data_buffer.h`;
- the frame sizes are in `protocol.h`.

## 27. Values that must match the HMI

| Firmware | HMI | If they differ |
|---|---|---|
| `BOTTOM_AT_HIGH_POSITION` | Options → *Bottom is at high position* | Stroke ends and static forces swap, and positions are measured from the wrong end |
| `DRIVE_TO_YOKE_RATIO` | `Sequencer/SequenceMath.cs` → `DriveToYokeRatio` | Steps run at the wrong speed, and the ESP32 never sees the expected cycle time (safety stop) |
| `MAX_SEQUENCE_STEPS` | `SequenceMath.MaxSteps` | Long sequences are refused by the ESP32 |
| `GUI_BAUD` | the connection panel's baud rate | No connection |
| `GUI_TIMEOUT_MS`, `HEARTBEAT_PERIOD_MS` | `MasterForm.cs` → `EspTimeoutMs`, `HeartbeatPeriodMs` | Spurious disconnections, or the ESP32 stops the motor during runs |
| `command_flags.h`, `protocol.h` | `Serial/SerialDecoder.cs` | Commands misread |
| `INVERT_FORCE` | the sign of *Force (N per count)* | Compression shows as negative. Recalibrate the force gain after changing it. |
| The drive's P00.03 | Options → *Max drive frequency* | Steps the drive refuses |

---

# Part V — Deploying the firmware

## 28. Tools

- **Arduino IDE 2** (or `arduino-cli`).
- The **esp32 by Espressif Systems** boards package, version 3.x (tested with **3.2.0**). In the Arduino IDE, open
  *Boards Manager*, search for "esp32" and install it.
- No extra library: `SPI`, `Wire` and FreeRTOS come with the ESP32 package.
- A **data** USB cable to the ESP32 board (not a charge-only cable).
- The firmware needs a 1 kHz FreeRTOS tick, which is the ESP32 Arduino default. A `static_assert` stops the build if it
  isn't.

## 29. Uploading with the Arduino IDE

1. **Stop the machine:** no run in progress. Close the HMI, or press Disconnect, so it doesn't hold the COM port.
2. Open `DynamiX_Firmware/DynamiX_Firmware.ino`. The IDE opens every file of the folder as tabs. The folder name must
   stay `DynamiX_Firmware`.
3. *Tools → Board → esp32 → **ESP32 Dev Module***. Leave the default options: 240 MHz CPU, 4 MB flash, default
   partition scheme, upload speed 921600.
4. *Tools → Port*: the ESP32's COM port.
5. Click **Verify** (✓) to compile. There should be no errors. Then click **Upload** (→).
6. If the upload hangs at `Connecting....`, hold the board's **BOOT** button until it starts writing. If GPIO 0 is held
   by the IR sensor, unplug the sensor during the upload.
7. When it says `Hard resetting via RTS pin...`, the new firmware is running.

The `host_tests` folder is ignored by the Arduino IDE.

## 30. Uploading with arduino-cli

From the repository's root:

```powershell
arduino-cli core install esp32:esp32
arduino-cli compile --fqbn esp32:esp32:esp32 --warnings all DynamiX_Firmware
arduino-cli upload  --fqbn esp32:esp32:esp32 -p COM5 DynamiX_Firmware
```

Replace `COM5` with the board's port (`arduino-cli board list` shows it). The firmware compiles without warnings with
`--warnings all`.

## 31. Checking the new firmware

1. **Before uploading**, run the host tests: `DynamiX_Firmware\host_tests\run_tests.bat`. They need Visual Studio 2022's
   C++ tools. Set `VCVARS` if `vcvars64.bat` is elsewhere. Every check must pass.
2. Rebuild the simulator (`DynamiX_Simulator\build.bat`) and run `bin\selftest.exe`. It must end with `SIM OK`. Try the
   change in the HMI with the simulator.
3. **After uploading**, connect with the HMI:
   - the log shows `BOOT: POWERON` or `BOOT: EXT_PIN`, then the connection;
   - the live data bar updates (position, force, temperature);
   - press **Bottom Out** and check the reported stroke and stop position;
   - run a short, slow sequence (for example 50 mm/s, 3 cycles) before anything fast.
4. If the ESP32 resets in a loop (`BOOT: PANIC`, `TASK_WDT`, `BROWNOUT`), upload the previous version again and report
   the messages.

## 32. Motor drive settings

The firmware expects these TD350 settings. They are set on the drive's keypad, not by the firmware:

| Setting | Value | Why |
|---|---|---|
| Communication | Modbus RTU, address **3**, **9600** baud, **8E1** | `DRIVE_ADDRESS` in `drive_protocol.h`, `DRIVE_BAUD` |
| Run command and frequency source | communication (RS-485) | The ESP32 starts, stops and sets the frequency |
| P00.03 max output frequency | 60 Hz | The HMI's *Max drive frequency* |
| P06.03 / P06.04 relay function | 12 ("ready to run"), contact A–C to pin 35 | The safety circuit input |
| P14.05 action on communication fault | 0 (coast to stop) | With P14.04, which the ESP32 writes to RAM at every boot |

The ESP32 writes:
- the set frequency to RAM (`0x800A`), never to EEPROM, which wears out;
- the RS-485 timeout (P14.04) to RAM, at boot and on connection. It turns the timeout off before a requested reboot, so a
  reboot doesn't leave the drive in a CE fault.

The drive's fault reset is sent only when the operator presses **Rearm**.

---

# Appendix A — Command reference (HMI ↔ ESP32)

Frames: `FF 00 55 [size] [flag] [payload]` for a command, and `FF 00 AA [size] [points]` for data. Each point is
10 bytes: position int24, force int24, time in µs uint32. Values are big-endian. The definitive list, with every
payload, is [`command_flags.h`](../DynamiX_Firmware/command_flags.h).

**ESP32 → HMI**

| Flag | Name | Payload / meaning |
|---|---|---|
| 1 | `ESP_good_connection` | Answer to the handshake |
| 2 / 3 / 4 | `ESP_message` / `ESP_error` / `ESP_debug` | Text for the log |
| 5 | `ESP_run_accepted` | The run request is accepted (Armed) |
| 6 | `ESP_run_starting` | The run is starting |
| 7 | `ESP_run_finished` | Every step done and the yoke bottomed out. Sent after the last points. |
| 8 | `ESP_emergency` | Safety stop. Repeated with the live data while stopped. |
| 9 | `ESP_emergency_clear` | The safety stop is over |
| 50 | `ESP_calibration_data` | pos min, pos max, static force at the bottom, at the top (int24 raw counts each) |
| 51 | `ESP_sequence_separator` | Start and end time (µs, uint32 each) of a step's counted cycles |
| 52 | `ESP_live_data` | Every 200 ms: position, stroke min, stroke max, force (raw counts), temperature (0.01 °C) |
| 53 | `ESP_bottom_out_data` | pos min, pos max of the stroke just measured |
| 55 | `ESP_run_denied` | The request was refused, or failed before the run started |
| 56 | `ESP_not_connected` | Answer to a heartbeat when the ESP32 isn't linked to the HMI |

**HMI → ESP32**

| Flag | Name | Payload / meaning |
|---|---|---|
| 12 | `GUI_check_connection` | Handshake. It also stops everything and goes to Idle. |
| 14 | `GUI_run_request` | Number of steps that will follow (1 byte) |
| 15 | `GUI_run_start` | Start the run |
| 18 | `GUI_bottom_out` | Find the stroke and park at the bottom (Idle only) |
| 19 | `GUI_abort` | Stop the motor and go to Idle (a safety stop stays) |
| 40 | `GUI_calibrate` | The run calibration (while Armed) |
| 41 | `GUI_set_rpm` | Debug, Idle only: a raw Modbus frame passed on to the drive |
| 42 | `GUI_send_sequence` | One step: order (1), cycles (1), Modbus set-frequency frame (8) |
| 43 | `GUI_force_reboot` | Stop the motor and restart the ESP32 |
| 44 | `GUI_set_failsafe` | Force window min and max (int24 raw counts) |
| 45 | `GUI_heartbeat` | Every 200 ms. 1 s without any command stops the motor. |
| 46 | `GUI_rearm` | Reset the drive's fault and clear the safety stop |

---

# Appendix B — Glossary

| Term | Meaning |
|---|---|
| **ADS1256** | The 24-bit ADC that reads the load cell and the position sensor. |
| **Armed** | In the firmware: a run was accepted and is waiting for its calibration and steps. In the HMI's *Machine Control* title: connected and ready. |
| **Bottom dead centre** | The bottom end of the stroke, where the speed is zero. Cycles are cut there. |
| **Compression / rebound** | The shock being pushed in (positive force and speed) or extending (negative). |
| **Drive Hz** | The frequency the TD350 drive outputs. The yoke turns at a tenth of it. |
| **HMI** | Human-machine interface: the PC program. |
| **LVIT** | Linear variable inductance transducer: the position sensor. |
| **Panic** | The firmware's name for the safety stop. |
| **Peak speed** | The highest speed of a cycle, in the middle of the stroke. |
| **Project** | A folder of runs. |
| **Run** | One test: a calibration followed by a sequence of speed steps. It is saved as one CSV file. |
| **Scotch yoke** | The crank mechanism that turns the motor's rotation into a sine-wave stroke. |
| **Sequence / step** | The list of speeds of a run, and one speed of it. |
| **Static force** | The preload plus the gas spring: the force at zero speed, as a line through the stroke. |
| **TAR** | The empty load reading, kept with the runs. |
| **TD350** | The motor drive (VFD), controlled over RS-485 Modbus. |
