#pragma once
#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "cycle_counter.h"
#include "printf_format.h"
#include "protocol.h"
#include "sensor_sample.h"
#include "sequence_step.h"
#include "signal_filters.h"
#include "stroke_tools.h"

class GuiLink;
class MotorDrive;
class PointBuffer;

// The machine's states. Mirrors the GUI's MachineController:
//
//   Idle --GUI_run_request--> Armed --GUI_calibrate--> Calibration --done--> Armed
//        --GUI_send_sequence x N, GUI_run_start--> Operating --last step, bottom out--> Idle
//   Idle --GUI_bottom_out--> BottomOut --done--> Idle
//   any motion state --fault--> Panic (the GUI says "safety stop") --GUI_rearm--> Idle
//   any state --safety circuit open (pin DRIVE_READY not at DRIVE_READY_LEVEL)--> Panic
//        --reset button on the machine, or GUI_rearm (relay closed again)--> Idle
//   any state --GUI_abort / GUI_check_connection--> Idle (motor stopped),
//        except Panic, which only GUI_rearm and the reset button leave
//   any state --no sign of life from the GUI for GUI_TIMEOUT_MS--> Idle (motor stopped),
//        except Panic, which stays. The GUI is told when it comes back (ESP_not_connected).
enum class State : uint8_t {
    Idle,        // motor stopped, nothing measured
    Panic,       // a fault or the safety circuit stopped the motor (the GUI calls it the safety
                 // stop). Left by GUI_rearm (the drive is reset, the circuit must be closed) or by
                 // the machine's reset button, which closes the circuit by itself
    Armed,       // run accepted, waiting for the calibration, the sequence and the start
    Calibration, // run calibration: bottom force, stroke, top force
    Operating,   // running the sequence and streaming points, then the bottom out
    BottomOut,   // GUI_bottom_out: find the stroke, then park the scotch yoke at the bottom
};

enum class FaultReason : uint8_t {
    SensorStalled,    // no new sensor sample while the motor is driven
    SensorOutOfRange, // a sensor input is saturated (overload, or a wire is off)
    DriveFault,       // the drive answered an error, or didn't reach / leave a speed
    CycleTimeout,     // the motor turns but the position doesn't cycle
    ForceFailsafe,    // the load cell reads over the limit
    StrokeNotFound,   // calibration / bottom out couldn't find the stroke
    SafetyCircuit,    // the drive's ready relay opened: e-stop, door, or a drive fault
    AdcFault,         // the ADC lost its configuration while the machine was measuring
};

// Most steps a run can have; a longer run request is refused.
constexpr size_t MAX_SEQUENCE_STEPS = 32;

// Owns every decision: what each GUI command does in each state, what the
// motor does, and when the GUI is told what. Runs on the main loop only.
//
// Time is passed in by the caller and nothing here touches the hardware
// directly, so the host tests drive it with simulated sensors and drive.
class StateMachine {
public:
    void begin(GuiLink* gui, MotorDrive* drive, PointBuffer* points);

    // Called by the main loop every tick (2 ms), in this order:
    void pollDrive();                                           // drive answers (errors, running frequency)
    void handleCommand(const Command& command, uint32_t nowMs); // each command received from the GUI
    void onSample(const SensorSample& sample, uint32_t nowMs);  // the new sensor pair, if there is one
    void tick(uint32_t nowMs);                                  // timeouts, stall detection, live data

    // Called every main loop iteration with the drive's ready relay (pin
    // DRIVE_READY): true = pin at DRIVE_READY_LEVEL = safety circuit closed, drive ready.
    void onSafetyInput(bool ready, uint32_t nowMs);

    // The sensor task found the ADC's registers wrong and wrote them back. Called by
    // the main loop for each repair. Idle, Armed or Panic: the GUI is told, no action
    // needed. Calibration, Operating or BottomOut: the data since the glitch is bad,
    // so it's a safety stop. 'requested' repairs (found by the check asked for by
    // takeAdcCheckRequest) never stop anything: the action has only just begun.
    void onAdcRecovered(const AdcRecovery& recovery, uint32_t nowMs);

    // True once after the machine left Idle (run request, bottom out): the main
    // loop then asks the sensor task for a register check, so a chip that
    // glitched while the machine rested is repaired before anything is measured.
    bool takeAdcCheckRequest();

    // Newest temperature (0.01 degC, 0 = unknown), for the live data. Called
    // every main loop iteration.
    void setTemperature(int32_t centiCelsius) { temperature_ = centiCelsius; }

    // Turns on the drive's RS-485 timeout. Called at boot (after the stop)
    // and when the GUI connects. Never resets a drive fault.
    void prepareDrive();

    State state() const { return state_; }

    // GUI_force_reboot was received and the motor stop is queued; the main
    // loop restarts the ESP once the stop had time to go out.
    bool rebootRequested() const { return rebootRequested_; }

private:
    enum class RunPhase : uint8_t {
        SpeedingUp, // step frequency sent, waiting for the yoke's cycle time to settle (SpeedSettle)
        Counting,   // at speed, counting cycles
        BottomOut,  // every step done, no more points: parking the yoke at the bottom
    };
    enum class CalibrationPhase : uint8_t {
        FindStroke, // a little over one cycle at CALIBRATION_CENTIHZ: where the yoke turns back
        SlowDown,   // CALIBRATION_FIT_CENTIHZ sent, waiting for the drive to report it
        Fit,        // one slow cycle: the static force line
    };
    enum class BottomOutRequestPhase : uint8_t {
        FindStroke, // motor turning slowly: record the position min/max
        Park,       // park the yoke at the bottom (see BottomOutPhase)
    };
    // Parking the yoke at the bottom, shared by GUI_bottom_out and the end of a run.
    enum class BottomOutPhase : uint8_t {
        SlowDown,   // BOTTOM_OUT_CENTIHZ sent, waiting for the drive to report it
        SlowSettle, // the speed is reported: let it settle before arming the stop point
        Seek,       // wait for the yoke to pass the stop point on its way down
        Stopping,   // stop sent, wait for the drive to reach 0 Hz
        Settle,     // stopped, let the yoke settle before reading where it is
    };
    enum class SpeedCheck : uint8_t { Waiting, Reached, TimedOut };
    enum class Progress : uint8_t { Busy, Done, Failed }; // Failed: already in Panic

    // --- GUI commands
    void onRunRequest(const Command& command, uint32_t nowMs);
    void onCalibrate(uint32_t nowMs);
    void onRearm(uint32_t nowMs);
    void onSetFailsafe(const Command& command);
    void onSequenceStep(const Command& command);
    void onRunStart(uint32_t nowMs);
    void onBottomOutRequest(uint32_t nowMs);
    void onDebugDriveFrame(const Command& command);
    void onReboot();
    void onGuiLost(uint32_t nowMs);

    // --- Per sample, per state
    bool safetyChecksPass();
    void updateCalibration(uint32_t nowMs);
    void updateOperating(const SensorSample& sample, uint32_t nowMs);
    void updateBottomOutState(uint32_t nowMs);

    // --- Run
    void startRun(uint32_t nowMs);
    bool beginStep(uint32_t nowMs);
    void finishStep(uint32_t endUs, uint32_t nowMs);
    void finishRun();

    // --- Calibration
    void finishCalibration(uint32_t nowMs);

    // --- Bottom out request (GUI_bottom_out)
    bool startStrokeSearchMotion(uint32_t nowMs);
    void finishBottomOutRequest();

    // --- Bottom out (any motion state)
    bool startBottomOut(uint32_t nowMs);
    Progress updateBottomOut(uint32_t nowMs);
    double bottomPercent() const;

    // --- Transitions
    void stopMotor();
    void goIdle();
    void abort();
    void leavePanic();
    bool refuseIfSafetyOpen(const char* what);
    void enterMotionState(State state, uint32_t nowMs);
    void denyRun(const char* fmt, ...) PRINTF_FORMAT(2, 3);
    void enterPanic(FaultReason reason, const char* fmt = nullptr, ...) PRINTF_FORMAT(3, 4);

    // --- Helpers
    SpeedCheck checkSpeed(uint16_t targetCentiHz, uint32_t nowMs, int32_t toleranceCentiHz = Config::SPEED_TOLERANCE_CENTIHZ,
                          uint32_t assumedMs = Config::SPEEDUP_ASSUMED_MS, uint32_t timeoutMs = Config::SPEEDUP_TIMEOUT_MS);
    void startPhaseClock(uint32_t nowMs);
    void startStrokeSearch(uint32_t nowMs);
    void setStroke(int32_t strokeMin, int32_t strokeMax);
    bool startMotor(uint16_t centiHz);
    void sendCalibrationData();
    void sendBottomOutData();
    void sendLiveData(uint32_t nowMs);
    void report(uint8_t flag, const char* fmt, ...) PRINTF_FORMAT(3, 4);
    bool inMotionState() const;
    bool sensorAlive(uint32_t nowMs) const;

    GuiLink* gui_ = nullptr;
    MotorDrive* drive_ = nullptr;
    PointBuffer* points_ = nullptr;

    State state_ = State::Idle;
    bool rebootRequested_ = false;
    bool adcCheckRequested_ = false;
    uint32_t adcReportedMs_ = 0;       // when the GUI was last told about an ADC repair
    bool adcReported_ = false;

    // --- Safety circuit
    enum class Safety : uint8_t { Unknown, Open, Closed };
    Safety safety_ = Safety::Unknown;  // debounced
    bool safetyRaw_ = false;
    uint32_t safetyRawSinceMs_ = 0;
    FaultReason panicReason_ = FaultReason::SafetyCircuit;
    bool panicNeedsGui_ = false;       // a software fault: GUI_rearm acknowledges it
    bool rearmPending_ = false;        // GUI_rearm sent the drive reset, the circuit is still open: waiting
    uint32_t rearmSinceMs_ = 0;
    uint32_t lastLiveDataMs_ = 0;
    int32_t temperature_ = 0;          // 0.01 degC, 0 = unknown

    // --- GUI link: linked by the first command, dropped after GUI_TIMEOUT_MS without one
    bool guiLinked_ = false;
    uint32_t guiLastMs_ = 0;           // when the last command arrived

    // --- Sensors (every new sample)
    bool haveSample_ = false;
    uint32_t lastSampleMs_ = 0;
    Median5 positionFilter_;
    Median5 forceFilter_;
    int32_t position_ = 0;       // spike-filtered (median of 5)
    int32_t force_ = 0;          // spike-filtered (median of 5)
    SlowAverage forceAverage_;   // for "current force" reports
    InARow railInARow_;
    InARow overloadInARow_;

    // --- What the machine knows (kept between runs)
    bool strokeKnown_ = false;
    int32_t strokeMin_ = 0;
    int32_t strokeMax_ = 0;
    int32_t bottomForce_ = 0;    // calibration: static force (shock mounted) at the bottom of the stroke
    int32_t topForce_ = 0;       // calibration: static force at the top (a line fit, see StaticForceFit)
    int32_t forceMin_ = 0;       // failsafe window, raw counts (GUI_set_failsafe)
    int32_t forceMax_ = 0;

    // --- Phase bookkeeping (Calibration, Operating, BottomOut)
    uint32_t phaseStartMs_ = 0;
    uint32_t lastQueryMs_ = 0;   // last running-frequency query
    StrokeFinder strokeFinder_;  // bottom out request: stroke from a settled range
    BottomOutPhase bottomOutPhase_ = BottomOutPhase::SlowDown;
    EndApproach approach_;       // bottom out stop point, calibration slow-down point

    // --- Armed: the run being prepared
    uint32_t armedSinceMs_ = 0;
    SequenceStep steps_[MAX_SEQUENCE_STEPS];
    bool stepReceived_[MAX_SEQUENCE_STEPS] = {};
    uint8_t stepsExpected_ = 0;
    uint8_t stepsReceived_ = 0;

    // --- Operating
    RunPhase runPhase_ = RunPhase::SpeedingUp;
    uint8_t stepIndex_ = 0;
    bool runClockStarted_ = false;
    uint32_t runStartUs_ = 0;    // sample time of the run's first point; point times count from here
    uint32_t stepStartUs_ = 0;   // run time when the step reached its speed
    uint32_t lastCycleMs_ = 0;
    uint32_t cycleTimeoutMs_ = 0;  // no cycle for this long = fault; from the step's cycle time
    uint8_t cyclesDone_ = 0;
    CycleCounter cycleCounter_;
    SpeedSettle speedSettle_;

    // --- Calibration
    CalibrationPhase calibrationPhase_ = CalibrationPhase::FindStroke;
    uint32_t calibrationMotionStartMs_ = 0;
    TurnStrokeFinder turnFinder_;
    StaticForceFit staticFit_;

    // --- Bottom out request
    BottomOutRequestPhase bottomOutRequestPhase_ = BottomOutRequestPhase::FindStroke;
};
