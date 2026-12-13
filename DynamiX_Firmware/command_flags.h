#pragma once
#include <stdint.h>

// Command flags: the first byte of every command frame body (see protocol.h).
//
// Must mirror the CommandFlags enum in DynamiX_HMI/Serial/SerialDecoder.cs.
// Only flags that travel over the wire are listed here; the C# enum also holds
// GUI-internal events (GUI_click_start, GUI_disconnected, ...). If a value
// changes, change it in both places.
//
// Multi-byte payload values are big-endian. "int24" = 24-bit two's complement.

namespace Cmd {

// --- ESP -> GUI ------------------------------------------------------------------
constexpr uint8_t ESP_good_connection = 1;   // answer to GUI_check_connection
constexpr uint8_t ESP_message         = 2;   // payload: text for the log
constexpr uint8_t ESP_error           = 3;   // payload: text for the log
constexpr uint8_t ESP_debug           = 4;   // payload: text for the log (progress details)
constexpr uint8_t ESP_run_accepted    = 5;   // GUI_run_request accepted, the ESP is Armed
constexpr uint8_t ESP_run_starting    = 6;   // GUI_run_start accepted, the motor is starting
constexpr uint8_t ESP_run_finished    = 7;   // every step done and the yoke bottomed out; sent after the
                                             // run's last points
constexpr uint8_t ESP_emergency       = 8;   // the ESP stopped for safety (a fault, or the safety circuit
                                             // opened): motor stopped. The reason is in the ESP_error sent
                                             // just before. Cleared by GUI_rearm or the machine's reset button.
                                             // Repeated with every ESP_live_data while stopped, so the GUI can't
                                             // miss it (it ignores the repeats).
constexpr uint8_t ESP_emergency_clear = 9;   // the safety stop is over (GUI_rearm worked, or the reset button was pressed)
constexpr uint8_t ESP_door_open       = 10;  // (not used yet)
constexpr uint8_t ESP_door_close      = 11;  // (not used yet)
constexpr uint8_t ESP_calibration_data = 50; // end of a run calibration. payload: pos min, pos max, static
                                             // force at the bottom and at the top of the stroke (a line fitted
                                             // through one slow cycle, see StaticForceFit); int24 each, raw counts
constexpr uint8_t ESP_sequence_separator = 51; // payload: start(4), end(4) of a step's section, in
                                               // microseconds since the run started (same clock as the points)
constexpr uint8_t ESP_live_data       = 52;  // every HEARTBEAT_PERIOD_MS, in every state (it is also what tells the
                                             // GUI the ESP is alive, see GUI_heartbeat). payload: position,
                                             // stroke min, stroke max, force (int24 each, raw counts),
                                             // temperature (int24, 0.01 degC, IR sensor). 0 for what isn't
                                             // known (no stroke before a bottom out or a calibration, sensors not
                                             // delivering, no valid temperature read for 1 s).
constexpr uint8_t ESP_bottom_out_data = 53;  // end of a GUI_bottom_out. payload: pos min, pos max
                                             // (the stroke just measured); int24 each, raw counts
constexpr uint8_t ESP_run_denied      = 55;  // the run request / calibration / start was refused or failed
                                             // before the run started; the ESP is back to Idle (or stopped for safety)
constexpr uint8_t ESP_not_connected   = 56;  // answer to a GUI_heartbeat when no GUI was linked: the ESP rebooted,
                                             // or it stopped the motor after GUI_TIMEOUT_MS of silence. The GUI
                                             // answers with GUI_check_connection.

// --- GUI -> ESP ------------------------------------------------------------------
constexpr uint8_t GUI_check_connection = 12; // ping; also stops everything and returns to Idle
constexpr uint8_t GUI_run_request      = 14; // payload: number of GUI_send_sequence steps that will follow (1 byte)
constexpr uint8_t GUI_run_start        = 15;
constexpr uint8_t GUI_wave_format      = 16; // (not used)
// 17 was GUI_TAR_request: the tare is now the GUI's own (it averages the live data), nothing is sent
constexpr uint8_t GUI_bottom_out       = 18; // find the stroke, then park the yoke at the bottom. Ends with
                                             // ESP_bottom_out_data (or ESP_run_denied). Idle only
constexpr uint8_t GUI_abort            = 19; // stop the motor, back to Idle (a safety stop stays: see GUI_rearm)
constexpr uint8_t GUI_calibrate        = 40; // while Armed: run calibration (no payload), ends with
                                             // ESP_calibration_data (or ESP_run_denied)
constexpr uint8_t GUI_set_rpm          = 41; // debug, Idle only: payload is a complete Modbus frame
                                             // (CRC included) forwarded to the motor drive
constexpr uint8_t GUI_send_sequence    = 42; // payload (10 bytes): order(1), number of cycles(1),
                                             // Modbus frame setting the drive frequency(8)
constexpr uint8_t GUI_force_reboot     = 43; // stop the motor and restart the ESP
constexpr uint8_t GUI_set_failsafe     = 44; // any state. payload: force min(int24), force max(int24), raw
                                             // counts: the motor stops (safety stop) when the force leaves it
constexpr uint8_t GUI_heartbeat        = 45; // no payload. The GUI sends it every 200 ms from its UI thread, so a
                                             // closed, crashed or frozen GUI stops sending it. Any command counts
                                             // as a sign of life; once a GUI has sent one, GUI_TIMEOUT_MS of
                                             // silence stops the motor (config.h)
constexpr uint8_t GUI_rearm            = 46; // no payload. While stopped for safety: reset the drive's fault (Modbus
                                             // fault reset) and acknowledge the stop. ESP_emergency_clear follows
                                             // once the safety circuit is closed; if it can't be (e-stop pressed,
                                             // door open) the ESP stays stopped and says why. Any other state:
                                             // answered with ESP_emergency_clear (the GUI was out of step)

} // namespace Cmd
