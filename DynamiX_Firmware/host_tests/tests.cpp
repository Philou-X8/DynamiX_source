// Host tests: the firmware's logic compiled for the PC (run_tests.bat).
//
// The pure helpers are checked directly. The state machine runs unchanged
// against a simulated machine: a TD350 that ramps toward its set frequency and
// answers Modbus, a scotch yoke whose position follows the motor, and a load
// cell. Each test drives it the way the GUI does and checks what the ESP sends.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "../bytes.h"
#include "../command_flags.h"
#include "../config.h"
#include "../cycle_counter.h"
#include "../drive_protocol.h"
#include "../gui_link.h"
#include "../data_buffer.h"
#include "../motor_drive.h"
#include "../protocol.h"
#include "../sequence_step.h"
#include "../signal_filters.h"
#include "../state_machine.h"
#include "../stroke_tools.h"
#include "../mlx90614.h"
#include "fakes.h"

// --- Minimal test framework ---------------------------------------------------

static int g_checks = 0;
static int g_failures = 0;
static const char* g_test = "";

#define CHECK(cond) check((cond), #cond, __FILE__, __LINE__)
static void check(bool ok, const char* what, const char* file, int line) {
    g_checks++;
    if (!ok) {
        g_failures++;
        std::printf("  FAIL [%s] %s (%s:%d)\n", g_test, what, file, line);
    }
}

#define TEST(name) static void name(); static Registrar reg_##name(#name, name); static void name()
struct TestCase { const char* name; void (*fn)(); };
static std::vector<TestCase>& tests() { static std::vector<TestCase> t; return t; }
struct Registrar { Registrar(const char* n, void (*f)()) { tests().push_back({n, f}); } };

static std::vector<uint8_t> bytes(std::initializer_list<int> list) {
    std::vector<uint8_t> v;
    for (int b : list) v.push_back((uint8_t)b);
    return v;
}

// --- Pure helpers -------------------------------------------------------------

TEST(int24_round_trip) {
    uint8_t b[3];
    for (int32_t v : {0, 1, -1, 655737, -8388608, 8388607, 123456, -123456}) {
        writeInt24BE(v, b);
        CHECK(readInt24BE(b) == v);
    }
    CHECK(clampInt24(9000000) == INT24_MAX);
    CHECK(clampInt24(-9000000) == INT24_MIN);
}

// Same frames the old firmware had hard-coded (and tested on the drive).
TEST(modbus_frames_match_the_tested_ones) {
    uint8_t f[MODBUS_REQUEST_SIZE];
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_CONTROL, DRIVE_CONTROL_STOP, f);
    CHECK(std::vector<uint8_t>(f, f + 8) == bytes({0x03, 0x06, 0x20, 0x00, 0x00, 0x05, 0x43, 0xEB}));
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_CONTROL, DRIVE_CONTROL_FORWARD, f);
    CHECK(std::vector<uint8_t>(f, f + 8) == bytes({0x03, 0x06, 0x20, 0x00, 0x00, 0x01, 0x42, 0x28}));
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_SET_FREQUENCY_RAM, 0, f);
    CHECK(std::vector<uint8_t>(f, f + 8) == bytes({0x03, 0x06, 0x80, 0x0A, 0x00, 0x00, 0x81, 0xEA}));
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_SET_FREQUENCY_RAM, 1000, f);
    CHECK(std::vector<uint8_t>(f, f + 8) == bytes({0x03, 0x06, 0x80, 0x0A, 0x03, 0xE8, 0x81, 0x54}));
    buildReadRequest(DRIVE_ADDRESS, DRIVE_REG_RUNNING_FREQUENCY, 1, f);
    CHECK(std::vector<uint8_t>(f, f + 8) == bytes({0x03, 0x03, 0x30, 0x00, 0x00, 0x01, 0x8A, 0xE8}));
}

TEST(modbus_answers) {
    uint8_t answer[7] = {0x03, 0x03, 0x02, 0x03, 0xE8, 0, 0};
    const uint16_t crc = modbusCrc16(answer, 5);
    answer[5] = crc & 0xFF;
    answer[6] = crc >> 8;
    uint16_t value = 0;
    CHECK(parseReadResponseOneRegister(answer, 7, DRIVE_ADDRESS, value) && value == 1000);
    answer[4] ^= 1; // corrupted
    CHECK(!parseReadResponseOneRegister(answer, 7, DRIVE_ADDRESS, value));

    uint8_t error[5] = {0x03, 0x86, 0x03, 0, 0};
    const uint16_t crc2 = modbusCrc16(error, 3);
    error[3] = crc2 & 0xFF;
    error[4] = crc2 >> 8;
    uint8_t function = 0, code = 0;
    CHECK(parseExceptionResponse(error, 5, DRIVE_ADDRESS, function, code) && function == 0x06 && code == 0x03);
}

// GUI_send_sequence payload exactly as SequencePanel.MakeSequence builds it.
static std::vector<uint8_t> guiStep(uint8_t order, uint8_t cycles, double hz) {
    uint8_t frame[8];
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_SET_FREQUENCY_RAM, (uint16_t)std::lround(hz * 100.0), frame);
    std::vector<uint8_t> payload = {order, cycles};
    payload.insert(payload.end(), frame, frame + 8);
    return payload;
}

TEST(sequence_step_parsing) {
    auto p = guiStep(2, 5, 10.0);
    uint8_t order = 0;
    SequenceStep step{};
    CHECK(parseSequenceStep(p.data(), p.size(), order, step));
    CHECK(order == 2 && step.cycles == 5 && step.targetCentiHz == 1000);
    auto zeroCycles = guiStep(0, 0, 10.0);
    CHECK(!parseSequenceStep(zeroCycles.data(), zeroCycles.size(), order, step));
    auto badCrc = p;
    badCrc[9] ^= 0xFF;
    CHECK(!parseSequenceStep(badCrc.data(), badCrc.size(), order, step));
    CHECK(!parseSequenceStep(p.data(), 9, order, step));
}

TEST(frame_decoder_round_trip) {
    const uint8_t payload[3] = {1, 2, 3};
    uint8_t frame[MAX_FRAME_SIZE];
    const size_t n = encodeCommandFrame(Cmd::GUI_run_request, payload, 3, frame, sizeof(frame));
    CHECK(n == 8);
    FrameDecoder decoder;
    Command c{};
    bool got = false;
    // garbage first, then a data frame (skipped), then the command
    for (uint8_t b : bytes({0x12, 0xFF, 0xFF, 0x00, 0xAA, 0x02, 0x00, 0x00})) got = decoder.feed(b, c) || got;
    CHECK(!got);
    for (size_t i = 0; i < n; i++) got = decoder.feed(frame[i], c);
    CHECK(got && c.flag == Cmd::GUI_run_request && c.payloadSize == 3 && c.payload[2] == 3);

    Point points[2] = {{-1, 655737, 0x01020304}, {8388607, -8388608, 7}};
    const size_t dn = encodeDataFrame(points, 2, frame, sizeof(frame));
    CHECK(dn == 4 + 20);
    CHECK(frame[2] == TYPE_DATA && frame[3] == 20);
    CHECK(frame[4] == 0xFF && frame[5] == 0xFF && frame[6] == 0xFF); // -1
    CHECK(frame[10] == 0x01 && frame[13] == 0x04);                   // time
}

TEST(median5_rejects_up_to_two_bad_readings) {
    Median5 m;
    for (int i = 0; i < 5; i++) m.update(100);
    CHECK(m.update(8388607) == 100);
    CHECK(m.update(8388607) == 100);
    CHECK(m.update(100) == 100);
    Median5 m2;
    for (int i = 0; i < 5; i++) m2.update(100);
    m2.update(5000);
    m2.update(5000);
    CHECK(m2.update(5000) == 5000); // a real change shows on the 3rd sample
}

TEST(cycle_counter) {
    CycleCounter c;
    c.start(0, 1000, 30, 70);
    int cycles = 0;
    // start mid-stroke going up: the partial first cycle isn't counted
    for (int i = 0; i < 4000; i++) {
        const double pos = 500 + 500 * std::sin(i * 2 * 3.14159265 / 1000.0);
        if (c.update((int32_t)pos)) cycles++;
    }
    CHECK(cycles == 3); // 4 periods seen, the first one partial
}

TEST(stroke_finder) {
    StrokeFinder f;
    f.start(0, 20000, 3000, 2000, 20000);
    uint32_t t = 0;
    for (; t < 10000; t += 2) {
        f.update((int32_t)(400000 + 300000 * std::sin(t / 1000.0 * 2 * 3.14159265 * 0.5)), t);
        if (f.result(t) != StrokeFinder::Result::Searching) break;
    }
    CHECK(f.result(t) == StrokeFinder::Result::Found);
    CHECK(std::abs(f.min() - 100000) < 2000 && std::abs(f.max() - 700000) < 2000);
    StrokeFinder still;
    still.start(0, 20000, 3000, 2000, 20000);
    for (t = 0; t <= 20000; t += 2) still.update(400000 + (t % 7), t);
    CHECK(still.result(20000) == StrokeFinder::Result::Failed);

    // Slow crank (10 s per turn): must not stop half way through the first sweep.
    StrokeFinder slow;
    slow.start(0, 20000, 3000, 2000, 30000);
    for (t = 0; t < 30000; t += 2) {
        slow.update((int32_t)(400000 - 300000 * std::cos(t / 10000.0 * 2 * 3.14159265)), t);
        if (slow.result(t) != StrokeFinder::Result::Searching) break;
    }
    CHECK(slow.result(t) == StrokeFinder::Result::Found);
    CHECK(std::abs(slow.max() - 700000) < 2000);
}

static int32_t crank(double turns) { // 0 = top (700000), 0.5 = bottom (100000)
    return (int32_t)(400000 + 300000 * std::cos(turns * 2 * 3.14159265358979));
}

TEST(stroke_permille) {
    CHECK(strokePermille(100000, 100000, 700000, false) == 1000);
    CHECK(strokePermille(700000, 100000, 700000, false) == 0);
    CHECK(strokePermille(700000, 100000, 700000, true) == 1000);
    CHECK(strokePermille(400000, 100000, 700000, true) == 500);
    CHECK(strokePermille(400000, 5, 5, true) == 0); // no stroke
}

TEST(end_approach_fires_once_on_the_way_to_the_end) {
    // bottom = low positions, stop at 80 % towards it
    EndApproach a;
    a.start(100000, 700000, false, 800);
    int fired = 0;
    double firedAt = -1;
    // starts at the bottom (past the point): must go round first
    for (int i = 0; i <= 3000; i++) {
        const double turns = 0.5 + i / 2000.0;
        if (a.update(crank(turns))) {
            fired++;
            firedAt = turns;
        }
    }
    CHECK(fired == 1);
    // 80 % towards the bottom = position 220000, crossed on the way down at ~0.35 turn
    CHECK(firedAt > 1.3 && firedAt < 1.4);
}

TEST(turn_stroke_finder) {
    // from the bottom going up: found at the second turn (the bottom), a bit over 1 cycle
    TurnStrokeFinder f;
    f.start(10000, 20000);
    double foundAt = -1;
    for (int i = 0; i < 4000 && foundAt < 0; i++) {
        const double turns = 0.5 + i / 2000.0;
        f.update(crank(turns) + ((i * 7919) % 601) - 300); // +-300 counts of noise
        if (f.found()) foundAt = turns;
    }
    CHECK(foundAt > 1.5 && foundAt < 1.6);
    CHECK(std::abs(f.min() - 100000) < 400 && std::abs(f.max() - 700000) < 400);

    // noise alone never makes a turn
    TurnStrokeFinder still;
    still.start(10000, 20000);
    for (int i = 0; i < 5000; i++) still.update(400000 + ((i * 7919) % 6001) - 3000);
    CHECK(!still.found());

    // a stroke narrower than the minimum is ignored
    TurnStrokeFinder small;
    small.start(1000, 20000);
    for (int i = 0; i < 5000; i++) small.update((int32_t)(400000 + 5000 * std::cos(i / 300.0)));
    CHECK(!small.found());
}

// One slow cycle of a shock: static force line + damping (follows the speed, different on the two
// branches) + a bump at each end that the middle of the stroke doesn't have.
static bool runFit(StaticForceFit& fit, double startTurns, double staticBottom, double slopePerCount, double compDamping,
                   double rebDamping, double endBump, int* samples = nullptr) {
    bool done = false;
    int i = 0;
    for (; i < 20000 && !done; i++) {
        const double turns = startTurns + i / 2000.0; // 0 = top, 0.5 = bottom
        const int32_t pos = crank(turns);
        const double s = std::sin(turns * 2 * 3.14159265358979); // > 0: going down (rebound)
        const double damping = s > 0 ? -rebDamping * s : -compDamping * s;
        const double fromBottom = pos - 100000;
        double f = staticBottom + slopePerCount * fromBottom + damping;
        if (fromBottom < 15000 || fromBottom > 585000) f += endBump;
        done = fit.update(pos, (int32_t)f + ((i * 7919) % 401) - 200);
    }
    if (samples) *samples = i;
    return done;
}

TEST(static_force_fit_finds_the_line_through_the_middle) {
    // static: 20000 at the bottom, rising 0.05 counts per position count (50000 at the top); the damping is
    // different on compression and rebound, but it is symmetric about mid-stroke, so the mean cancels it
    for (double start : {0.0, 0.2, 0.5, 0.8}) {
        StaticForceFit fit;
        fit.start(100000, 700000, false, 20, 10000);
        int n = 0;
        CHECK(runFit(fit, start, 20000, 0.05, 6000, 14000, 0, &n));
        std::printf("    start %.1f turns: %d samples, bottom %ld, top %ld (slope %.4f)\n", start, n,
                    (long)fit.bottomLine(), (long)fit.topLine(), fit.slope());
        CHECK(std::abs(fit.bottomLine() - 20000) < 800); // what is left is the uneven damping, over the window
        CHECK(std::abs(fit.topLine() - 50000) < 800);
        CHECK(fit.endSamples() > 50 && fit.branchSamples() > 200);
    }
}

TEST(static_force_fit_is_not_fooled_by_the_ends) {
    // a flat middle (no slope at all) with a bump at both ends: the line through the middle stays flat and sits
    // at the level of the ends' mean, instead of the line between the two end values
    StaticForceFit fit;
    fit.start(100000, 700000, false, 20, 10000);
    CHECK(runFit(fit, 0.3, 30000, 0.0, 6000, 14000, 8000));
    CHECK(std::abs(fit.slope()) < 0.002);
    CHECK(std::abs(fit.bottomLine() - fit.topLine()) < 1200);
}

TEST(static_force_fit_with_the_bottom_at_the_high_position) {
    StaticForceFit fit;
    fit.start(100000, 700000, true, 20, 10000);
    // force rising towards the LOW positions (the bottom is high here): 40000 at 700000 (bottom), 10000 at 100000
    bool done = false;
    for (int i = 0; i < 20000 && !done; i++) {
        const double turns = 0.3 + i / 2000.0;
        const int32_t pos = crank(turns);
        done = fit.update(pos, 40000 - (int32_t)(0.05 * (700000 - pos)));
    }
    CHECK(done);
    CHECK(std::abs(fit.bottomLine() - 40000) < 400);
    CHECK(std::abs(fit.topLine() - 10000) < 400);
}

TEST(static_force_fit_waits_for_both_ends_and_both_branches) {
    StaticForceFit fit;
    fit.start(100000, 700000, false, 20, 10000);
    // only the way down, from the top to mid-stroke: not done
    for (int i = 0; i < 400; i++) CHECK(!fit.update(crank(i / 2000.0), 30000));
    // a stroke of zero length never completes
    StaticForceFit none;
    none.start(5, 5, false, 20, 10000);
    CHECK(!none.update(5, 1000));
}

// A yoke whose speed ramps from f0 to f1 (cycles per second), sampled every 2 ms. Returns the time the
// detector said "at speed" (-1 = never) and the speed then.
static double runSettle(SpeedSettle& settle, double f0, double f1, double rampCyclesPerS2, double seconds,
                        double* speedAtDone, double centerShift = 0) {
    double phase = 0.1, f = f0;
    for (int i = 0; i < (int)(seconds * 500); i++) {
        const double dt = 0.002;
        f = std::fabs(f1 - f) <= rampCyclesPerS2 * dt ? f1 : f + (f1 > f ? 1 : -1) * rampCyclesPerS2 * dt;
        phase += f * dt;
        const int32_t pos = crank(phase) + (int32_t)centerShift + ((i * 7919) % 601) - 300;
        if (settle.update(pos, (uint32_t)(i * 2000))) {
            *speedAtDone = f;
            return i * dt;
        }
    }
    *speedAtDone = f;
    return -1;
}

TEST(speed_settle_waits_for_the_ramp_to_end) {
    SpeedSettle settle;
    settle.start(100000, 700000, 200000, 40, 30, 50, 8, 250); // target: 5 cycles per second
    double speed = 0;
    // from 1 to 5 cycles per second at 2 cycles/s per s: the ramp ends at 2 s
    const double t = runSettle(settle, 1.0, 5.0, 2.0, 10, &speed);
    std::printf("    settled after %.2f s at %.2f cycles/s (cycle %lu ms)\n", t, speed, (unsigned long)(settle.measuredPeriodUs() / 1000));
    CHECK(t > 2.0 && t < 3.5);
    CHECK(speed > 4.75 && speed < 5.25);
    CHECK(!settle.offTarget());
}

TEST(speed_settle_is_quick_when_the_speed_does_not_change) {
    SpeedSettle settle;
    settle.start(100000, 700000, 500000, 40, 30, 50, 8, 250); // 2 cycles per second, already there
    double speed = 0;
    const double t = runSettle(settle, 2.0, 2.0, 1.0, 10, &speed);
    CHECK(t > 0 && t < 2.1); // one and a half cycles, and half a cycle to the first crossing
    CHECK(!settle.offTarget());
}

TEST(speed_settle_accepts_a_steady_speed_that_is_off_target) {
    SpeedSettle settle;
    settle.start(100000, 700000, 200000, 40, 30, 50, 8, 250); // wants 5 cycles per second, gets 4.2 (16 % off)
    double speed = 0;
    const double t = runSettle(settle, 4.2, 4.2, 1.0, 10, &speed);
    CHECK(t > 0 && t < 3.5);
    CHECK(settle.offTarget());
}

TEST(speed_settle_accepts_the_real_yoke_that_runs_a_little_fast) {
    // measured on the machine: 50 mm/s asks for a 4.705 s cycle and gets 4.54 s (3.5 % fast)
    SpeedSettle settle;
    settle.start(100000, 700000, 4496000, 40, 30, 50, 8, 250, 1000000); // 4.705 s ideal, +0.1 Hz offset
    double speed = 0;
    const double t = runSettle(settle, 1.0 / 4.54, 1.0 / 4.54, 1.0, 30, &speed);
    CHECK(t > 0 && t < 8); // half a cycle to the first crossing and one cycle: no second one
    CHECK(!settle.offTarget());
}

TEST(speed_settle_is_not_fooled_by_the_middle_being_off_centre) {
    // the real middle of the stroke is 8 % of the stroke away from the calibrated one: half cycles are
    // unequal (a half cycle doubled would be off by several %), the full cycle time is not
    SpeedSettle settle;
    settle.start(100000, 700000, 400000, 40, 30, 50, 8, 250); // 2.5 cycles per second
    double speed = 0;
    const double t = runSettle(settle, 2.5, 2.5, 1.0, 10, &speed, 48000);
    CHECK(t > 0 && t < 2.5);
    const double measured = settle.measuredPeriodUs() / 1000.0;
    std::printf("    cycle measured %.1f ms (400 ms real)\n", measured);
    CHECK(measured > 396 && measured < 404);
    CHECK(!settle.offTarget());
}

TEST(speed_settle_never_settles_on_a_changing_speed) {
    SpeedSettle settle;
    settle.start(100000, 700000, 200000, 40, 30, 50, 8, 250);
    double speed = 0;
    const double t = runSettle(settle, 1.0, 5.0, 0.1, 10, &speed); // 0.1 cycle/s per s: 40 s to get there
    CHECK(t < 0);
}

TEST(mlx90614_checksum_and_conversion) {
    // CRC-8/SMBUS check value
    const uint8_t digits[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(smbusCrc8(digits, 9) == 0xF4);

    // 25.00 degC = 298.15 K = 14907.5 counts -> 14908 = 0x3A3C -> 25.01 degC
    uint8_t reply[3] = {0x3C, 0x3A, 0};
    const uint8_t covered[5] = {0xB4, 0x07, 0xB5, 0x3C, 0x3A};
    reply[2] = smbusCrc8(covered, 5);
    int32_t c = 0;
    CHECK(mlxParseTemperature(MLX_ADDRESS, MLX_REG_OBJECT, reply, c) && c == 2501);
    reply[2] ^= 0x01; // corrupted on the wire
    CHECK(!mlxParseTemperature(MLX_ADDRESS, MLX_REG_OBJECT, reply, c));
    // error flag (bit 15), valid checksum
    uint8_t flagged[3] = {0x00, 0x80, 0};
    const uint8_t coveredFlagged[5] = {0xB4, 0x07, 0xB5, 0x00, 0x80};
    flagged[2] = smbusCrc8(coveredFlagged, 5);
    CHECK(!mlxParseTemperature(MLX_ADDRESS, MLX_REG_OBJECT, flagged, c));
}

// --- Simulated machine ----------------------------------------------------------

struct Machine {
    // drive
    bool running = false;
    double setHz = 0;
    double hz = 0;
    double rampHzPerS = 20;
    bool answerQueries = true;
    int exceptionsToSend = 0;
    std::vector<std::vector<uint8_t>> framesReceived;
    int queries = 0; // running-frequency reads (speed checks and keep-alives)
    // mechanics: one revolution of the crank = one cycle of the yoke
    double cyclesPerSecondPerHz = 0.1; // 10 Hz at the drive -> 1 cycle per second
    double revolutions = 0;            // 0 = top of the stroke
    int32_t center = 400000;
    int32_t amplitude = 300000;        // stroke 100000 .. 700000, bottom = low values (as on the machine)
    // load cell
    int32_t emptyLoad = 14000;
    bool shockMounted = false;
    int32_t shockForce = 60000;  // damping: follows the speed
    int32_t springForce = 0;     // static: 0 at the top, all of it at the bottom
    uint32_t noise = 12345;

    void onFrame(const uint8_t* f, size_t, bool) {
        framesReceived.emplace_back(f, f + 8);
        const uint16_t reg = readUint16BE(f + 2);
        const uint16_t value = readUint16BE(f + 4);
        if (exceptionsToSend > 0) {
            exceptionsToSend--;
            DriveFrame e{{0x03, (uint8_t)(f[1] | 0x80), 0x03}, 5};
            const uint16_t crc = modbusCrc16(e.bytes, 3);
            e.bytes[3] = crc & 0xFF;
            e.bytes[4] = crc >> 8;
            g_driveReplies.push_back(e);
            return;
        }
        if (f[1] == MODBUS_WRITE_REGISTER) {
            if (reg == DRIVE_REG_SET_FREQUENCY_RAM || reg == DRIVE_REG_SET_FREQUENCY) setHz = value / 100.0;
            if (reg == DRIVE_REG_CONTROL && value == DRIVE_CONTROL_FORWARD) running = true;
            if (reg == DRIVE_REG_CONTROL && value == DRIVE_CONTROL_STOP) running = false;
            DriveFrame echo{};
            std::memcpy(echo.bytes, f, 8);
            echo.length = 8;
            g_driveReplies.push_back(echo);
        } else if (f[1] == MODBUS_READ_REGISTERS && reg == DRIVE_REG_RUNNING_FREQUENCY && answerQueries) {
            queries++;
            DriveFrame a{{0x03, 0x03, 0x02}, 7};
            writeUint16BE((uint16_t)std::lround(hz * 100), a.bytes + 3);
            const uint16_t crc = modbusCrc16(a.bytes, 5);
            a.bytes[5] = crc & 0xFF;
            a.bytes[6] = crc >> 8;
            g_driveReplies.push_back(a);
        }
    }

    void step(double dt) {
        const double target = running ? setHz : 0;
        const double dv = rampHzPerS * dt;
        hz = std::fabs(target - hz) <= dv ? target : hz + (target > hz ? dv : -dv);
        revolutions += hz * cyclesPerSecondPerHz * dt;
    }

    int32_t jitter(int32_t span) {
        noise = noise * 1103515245u + 12345u;
        return (int32_t)((noise >> 8) % (uint32_t)(2 * span + 1)) - span;
    }
    int32_t position() {
        return center + (int32_t)(amplitude * std::cos(revolutions * 2 * 3.14159265358979)) + jitter(300);
    }
    int32_t force() {
        int32_t f = emptyLoad + jitter(200);
        if (shockMounted) {
            f += (int32_t)(shockForce * std::sin(revolutions * 2 * 3.14159265358979));
            f += (int32_t)(springForce * (1 - std::cos(revolutions * 2 * 3.14159265358979)) / 2);
        }
        return f;
    }
};

struct Sim {
    GuiLink gui;
    DriveLink link;
    MotorDrive drive;
    PointBuffer points;
    StateMachine sm;
    Machine m;
    uint32_t nowMs = 1000;
    uint32_t sequence = 0;
    bool sensorsOn = true;
    bool safetyReady = true; // the drive's ready relay (pin DRIVE_READY)
    // The GUI: once it has sent a command it pings every GUI_PING_MS, like the real one.
    // guiAlive = false is a closed, crashed or frozen GUI.
    static constexpr uint32_t GUI_PING_MS = 200;
    bool guiAlive = true;
    bool guiSeen = false;
    uint32_t lastGuiMs = 0;
    std::function<void(SensorSample&)> sampleHook;
    // plant revolutions at each sample's run-relative time, to check the sections
    std::vector<std::pair<uint32_t, double>> revolutionsAt;

    Sim() {
        resetFakes();
        g_onDriveFrame = [this](const uint8_t* f, size_t n, bool u) { m.onFrame(f, n, u); };
        drive.begin(&link);
        sm.begin(&gui, &drive, &points);
        run(Config::SAFETY_CLEAR_MS + 10); // the ready relay is read as closed from here
    }
    Sim(const Sim&) = delete;

    void command(uint8_t flag, std::vector<uint8_t> payload = {}) {
        Command c{};
        c.flag = flag;
        c.payloadSize = payload.size();
        if (!payload.empty()) std::memcpy(c.payload, payload.data(), payload.size());
        sm.handleCommand(c, nowMs);
        guiSeen = true;
        lastGuiMs = nowMs;
    }

    void tickOnce() {
        nowMs += 2;
        m.step(0.002);
        sm.pollDrive();
        sm.onSafetyInput(safetyReady, nowMs);
        if (guiAlive && guiSeen && nowMs - lastGuiMs >= GUI_PING_MS) {
            command(Cmd::GUI_heartbeat);
        }
        if (sensorsOn) {
            SensorSample s{m.position(), m.force(), nowMs * 1000u, ++sequence};
            if (sampleHook) sampleHook(s);
            sm.onSample(s, nowMs);
            revolutionsAt.emplace_back(nowMs * 1000u, m.revolutions);
        }
        sm.tick(nowMs);
        drive.keepAlive(nowMs, Config::HEARTBEAT_PERIOD_MS);
    }
    void run(uint32_t ms) {
        for (uint32_t i = 0; i < ms / 2; i++) tickOnce();
    }
    bool runUntil(const std::function<bool()>& done, uint32_t maxMs) {
        for (uint32_t i = 0; i < maxMs / 2; i++) {
            tickOnce();
            if (done()) return true;
        }
        return false;
    }
    bool runUntilState(State s, uint32_t maxMs) {
        return runUntil([&] { return sm.state() == s; }, maxMs);
    }

    // --- what the ESP sent
    int count(uint8_t flag) const {
        int n = 0;
        for (const auto& e : g_guiEvents) n += (e.kind == GuiEvent::Command && e.flag == flag);
        return n;
    }
    const GuiEvent* last(uint8_t flag) const {
        for (auto it = g_guiEvents.rbegin(); it != g_guiEvents.rend(); ++it)
            if (it->kind == GuiEvent::Command && it->flag == flag) return &*it;
        return nullptr;
    }
    // A write of 'value' to 'reg' reached the drive.
    bool wrote(uint16_t reg, uint16_t value) const {
        for (const auto& f : m.framesReceived)
            if (f[1] == MODBUS_WRITE_REGISTER && readUint16BE(&f[2]) == reg && readUint16BE(&f[4]) == value)
                return true;
        return false;
    }
    bool anyText(uint8_t flag, const char* contains) const {
        for (const auto& e : g_guiEvents)
            if (e.kind == GuiEvent::Command && e.flag == flag && e.text().find(contains) != std::string::npos)
                return true;
        return false;
    }
    void printLog() const {
        for (const auto& e : g_guiEvents) {
            if (e.kind == GuiEvent::Flush) std::printf("    [flush then %u]\n", e.flag);
            else if (e.flag <= 4) std::printf("    [%u] %s\n", e.flag, e.text().c_str());
            else std::printf("    [%u] (%zu bytes)\n", e.flag, e.payload.size());
        }
    }

    // Crank turns at a run time (run time 0 = the run's first point).
    double revolutionsAtRunUs(uint32_t runUs) const {
        for (const auto& r : revolutionsAt)
            if (r.first >= firstRunSampleUs + runUs) return r.second;
        return revolutionsAt.back().second;
    }
    uint32_t firstRunSampleUs = 0;

    // GUI flow: run request, calibration, steps, start
    void startRun(const std::vector<std::pair<double, int>>& steps) {
        command(Cmd::GUI_run_request, {(uint8_t)steps.size()});
        command(Cmd::GUI_calibrate);
        runUntilState(State::Armed, 40000);
        for (size_t i = 0; i < steps.size(); i++)
            command(Cmd::GUI_send_sequence, guiStep((uint8_t)i, (uint8_t)steps[i].second, steps[i].first));
        command(Cmd::GUI_run_start);
        firstRunSampleUs = (nowMs + 2) * 1000u;
    }
};

static std::unique_ptr<Sim> bottomedOutSim() {
    auto sim = std::make_unique<Sim>();
    sim->run(200);
    sim->command(Cmd::GUI_bottom_out);
    sim->runUntilState(State::Idle, 60000);
    sim->m.shockMounted = true;
    g_guiEvents.clear();
    return sim;
}

// --- State machine scenarios ------------------------------------------------------

TEST(connect) {
    Sim sim;
    sim.command(Cmd::GUI_check_connection);
    CHECK(sim.count(Cmd::ESP_good_connection) == 1);
    CHECK(sim.sm.state() == State::Idle);
    CHECK(!sim.m.running);
}

TEST(bottom_out_finds_the_stroke_and_parks_at_the_bottom) {
    Sim sim;
    sim.run(200);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.sm.state() == State::BottomOut);
    bool reachedSearchSpeed = false;
    CHECK(sim.runUntil([&] {
        reachedSearchSpeed = reachedSearchSpeed || sim.m.setHz == Config::BOTTOM_OUT_SEARCH_CENTIHZ / 100.0;
        return sim.sm.state() != State::BottomOut;
    }, 60000));
    CHECK(sim.sm.state() == State::Idle);
    CHECK(reachedSearchSpeed);
    CHECK(!sim.m.running && sim.m.setHz == 0);
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
    CHECK(sim.anyText(Cmd::ESP_message, "Bottom out done"));
    if (const GuiEvent* done = sim.last(Cmd::ESP_message)) std::printf("    %s\n", done->text().c_str());
    CHECK(sim.count(Cmd::ESP_calibration_data) == 0);
    // the stroke only: no force (the GUI's tare is its own)
    CHECK(sim.count(Cmd::ESP_bottom_out_data) == 1);
    const GuiEvent* data = sim.last(Cmd::ESP_bottom_out_data);
    CHECK(data != nullptr && data->payload.size() == 6);
    if (data) {
        CHECK(std::abs(readInt24BE(&data->payload[0]) - 100000) < 3000);
        CHECK(std::abs(readInt24BE(&data->payload[3]) - 700000) < 3000);
    }
    // stopped on the bottom side of the stroke
    const double turn = std::fmod(sim.m.revolutions, 1.0);
    CHECK(turn > 0.25 && turn < 0.75);
    if (g_failures) sim.printLog();
}

TEST(bottom_out_does_not_wait_for_an_empty_bench) {
    // no motor-stopped measurement any more: the yoke turns right away, whatever the load cell reads
    Sim sim;
    sim.m.shockMounted = true;
    sim.run(200);
    sim.command(Cmd::GUI_bottom_out);
    sim.run(300);
    CHECK(sim.sm.state() == State::BottomOut);
    CHECK(sim.m.running && sim.m.setHz == Config::BOTTOM_OUT_SEARCH_CENTIHZ / 100.0);
    CHECK(!sim.anyText(Cmd::ESP_message, "empty"));
}

TEST(run_counts_the_requested_cycles) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 5}, {20.0, 3}});
    CHECK(sim->count(Cmd::ESP_run_accepted) == 1);
    CHECK(sim->count(Cmd::ESP_calibration_data) == 1);
    CHECK(sim->count(Cmd::ESP_run_starting) == 1);
    CHECK(sim->sm.state() == State::Operating);
    CHECK(sim->runUntil([&] { return sim->count(Cmd::ESP_sequence_separator) == 2; }, 60000));
    const size_t pointsAtLastStep = g_pushedPoints.size();
    CHECK(sim->sm.state() == State::Operating); // bottoming out
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 2);
    CHECK(!sim->m.running);
    CHECK(g_pushedPoints.size() <= pointsAtLastStep + 1); // no points while bottoming out
    const double turn = std::fmod(sim->m.revolutions, 1.0);
    CHECK(turn > 0.25 && turn < 0.75); // parked on the bottom side

    // run_finished goes out after the points (flush), after both separators
    // (live data may follow)
    {
        auto flush = std::find_if(g_guiEvents.rbegin(), g_guiEvents.rend(),
                                  [](const GuiEvent& e) { return e.kind == GuiEvent::Flush; });
        CHECK(flush != g_guiEvents.rend() && flush->flag == Cmd::ESP_run_finished);
        const GuiEvent* sep = sim->last(Cmd::ESP_sequence_separator);
        CHECK(sep != nullptr && &*flush > sep);
    }

    // each section holds exactly the requested cycles: it starts and ends where
    // the yoke comes down through the low threshold
    const int wanted[2] = {5, 3};
    int i = 0;
    for (const auto& e : g_guiEvents) {
        if (e.kind != GuiEvent::Command || e.flag != Cmd::ESP_sequence_separator) continue;
        const uint32_t start = readUint32BE(&e.payload[0]);
        const uint32_t end = readUint32BE(&e.payload[4]);
        const double turns = sim->revolutionsAtRunUs(end) - sim->revolutionsAtRunUs(start);
        std::printf("    step %d: %.2f turns between %.3f s and %.3f s\n", i + 1, turns, start / 1e6, end / 1e6);
        CHECK(std::abs(turns - wanted[i]) < 0.05);
        i++;
    }
    // points: raw values, times from 0, increasing
    CHECK(g_pushedPoints.size() > 1000);
    CHECK(g_pushedPoints.front().timeUs == 0);
    bool increasing = true;
    for (size_t k = 1; k < g_pushedPoints.size(); k++)
        increasing = increasing && g_pushedPoints[k].timeUs > g_pushedPoints[k - 1].timeUs;
    CHECK(increasing);
    if (g_failures) sim->printLog();
}

// ESP_calibration_data: [min][max][static force at the bottom][static force at the top]
TEST(calibration_measures_the_stroke_and_the_static_force) {
    auto sim = bottomedOutSim(); // the bottom out parks the yoke near the bottom
    sim->m.springForce = 40000;
    const double startTurns = sim->m.revolutions;
    sim->command(Cmd::GUI_run_request, {1});
    sim->command(Cmd::GUI_calibrate);
    CHECK(sim->sm.state() == State::Calibration);
    bool slowSpeedSeen = false;
    bool fitSpeedSeen = false;
    CHECK(sim->runUntil([&] {
        slowSpeedSeen = slowSpeedSeen || sim->m.setHz == Config::CALIBRATION_CENTIHZ / 100.0;
        fitSpeedSeen = fitSpeedSeen || sim->m.setHz == Config::CALIBRATION_FIT_CENTIHZ / 100.0;
        return sim->sm.state() != State::Calibration;
    }, 90000));
    CHECK(sim->sm.state() == State::Armed);
    CHECK(slowSpeedSeen && fitSpeedSeen);
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    // the stroke at 2 Hz, then one slow cycle for the line
    const double turns = sim->m.revolutions - startTurns;
    std::printf("    calibration: %.2f turns\n", turns);
    CHECK(turns > 2.0 && turns < 4.5);
    const GuiEvent* cal = sim->last(Cmd::ESP_calibration_data);
    CHECK(cal != nullptr && cal->payload.size() == 12);
    if (cal) {
        std::printf("    static force at the bottom %ld, at the top %ld\n", (long)readInt24BE(&cal->payload[6]),
                    (long)readInt24BE(&cal->payload[9]));
        CHECK(std::abs(readInt24BE(&cal->payload[0]) - 100000) < 1500);
        CHECK(std::abs(readInt24BE(&cal->payload[3]) - 700000) < 1500);
        // the simulated spring: all of it at the bottom, none at the top (the damping cancels out)
        CHECK(std::abs(readInt24BE(&cal->payload[6]) - (14000 + 40000)) < 1500);
        CHECK(std::abs(readInt24BE(&cal->payload[9]) - 14000) < 1500);
    }
    CHECK(sim->count(Cmd::ESP_bottom_out_data) == 0);
    if (g_failures) sim->printLog();
}

TEST(run_without_an_earlier_bottom_out) {
    // the calibration measures the stroke: a run needs no bottom out before it
    Sim sim;
    sim.run(200);
    CHECK(sim.count(Cmd::ESP_bottom_out_data) == 0);
    sim.startRun({{10.0, 2}});
    CHECK(sim.count(Cmd::ESP_calibration_data) == 1);
    CHECK(sim.count(Cmd::ESP_run_denied) == 0);
    CHECK(sim.count(Cmd::ESP_run_starting) == 1);
    CHECK(sim.sm.state() == State::Operating);
    if (g_failures) sim.printLog();
}

TEST(calibration_from_anywhere_in_the_stroke) {
    for (double start : {0.0, 0.2, 0.7}) {
        auto sim = bottomedOutSim();
        sim->m.revolutions = std::floor(sim->m.revolutions) + start;
        sim->run(100); // the yoke "stands" there (it jumped: the sensor filter has to settle)
        sim->command(Cmd::GUI_run_request, {1});
        sim->command(Cmd::GUI_calibrate);
        CHECK(sim->runUntil([&] { return sim->sm.state() != State::Calibration; }, 90000));
        CHECK(sim->sm.state() == State::Armed);
        const GuiEvent* cal = sim->last(Cmd::ESP_calibration_data);
        CHECK(cal != nullptr);
        if (cal) {
            CHECK(std::abs(readInt24BE(&cal->payload[0]) - 100000) < 1500);
            CHECK(std::abs(readInt24BE(&cal->payload[3]) - 700000) < 1500);
            std::printf("    start %.1f: stroke %ld to %ld\n", start, (long)readInt24BE(&cal->payload[0]), (long)readInt24BE(&cal->payload[3]));
        }
    }
}

TEST(calibration_that_never_finds_the_stroke) {
    auto sim = bottomedOutSim();
    sim->m.cyclesPerSecondPerHz = 0; // motor turns, yoke doesn't move
    sim->command(Cmd::GUI_run_request, {1});
    sim->command(Cmd::GUI_calibrate);
    CHECK(sim->runUntilState(State::Panic, Config::CALIBRATION_TIMEOUT_MS + 5000));
    CHECK(sim->anyText(Cmd::ESP_error, "Safety stop: stroke not found (calibration not done within"));
    CHECK(sim->count(Cmd::ESP_run_denied) == 1); // the GUI was waiting for the calibration
    CHECK(!sim->m.running);
}

TEST(abort_while_the_run_bottoms_out) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 2}});
    CHECK(sim->runUntil([&] { return sim->count(Cmd::ESP_sequence_separator) == 1; }, 60000));
    sim->run(100);
    CHECK(sim->sm.state() == State::Operating && sim->m.running);
    sim->command(Cmd::GUI_abort);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(!sim->m.running);
    CHECK(sim->count(Cmd::ESP_run_finished) == 0);
}

TEST(single_spikes_dont_trip_the_failsafe) {
    auto sim = bottomedOutSim();
    int n = 0;
    sim->sampleHook = [&](SensorSample& s) {
        n++;
        if (n % 50 == 0) s.force = INT24_MAX;              // one bad reading
        if (n % 77 == 0) { s.force = INT24_MIN; }          // two in a row
        if (n % 77 == 1) { s.force = INT24_MIN; }
        if (n % 91 == 0) s.position = INT24_MAX;           // position glitch
    };
    sim->startRun({{10.0, 3}});
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 1);
    if (g_failures) sim->printLog();
}

TEST(sustained_overload_trips_the_failsafe) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(3000);
    int burst = 0;
    sim->sampleHook = [&](SensorSample& s) {
        if (burst++ < 5) s.force += 700000; // ~3200 N for 10 ms
    };
    sim->run(100);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "Safety stop: excessive force"));
    CHECK(sim->count(Cmd::ESP_emergency) >= 1);
    CHECK(!sim->m.running);
    sim->sampleHook = nullptr;
    sim->command(Cmd::GUI_abort); // Stop doesn't clear a safety stop: Rearm does
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 0);
    sim->command(Cmd::GUI_rearm);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 1);
    CHECK(sim->anyText(Cmd::ESP_message, "Safety cleared"));
}

// GUI_set_failsafe: [min][max], raw counts.
static std::vector<uint8_t> failsafeWindow(int32_t minCounts, int32_t maxCounts) {
    uint8_t b[6];
    writeInt24BE(minCounts, b);
    writeInt24BE(maxCounts, b + 3);
    return std::vector<uint8_t>(b, b + 6);
}

TEST(failsafe_window_applies_during_the_bottom_out) {
    // the motor turns during a bottom out: the force failsafe watches the raw reading
    Sim sim;
    sim.m.emptyLoad = 500000;
    sim.command(Cmd::GUI_set_failsafe, failsafeWindow(-100000, 400000));
    sim.command(Cmd::GUI_bottom_out);
    sim.run(100);
    // the window still applies to the raw reading: 500000 is outside it
    CHECK(sim.sm.state() == State::Panic);
    CHECK(sim.anyText(Cmd::ESP_error, "Safety stop: excessive force (force 5"));
    CHECK(!sim.m.running);
}

TEST(failsafe_window_set_and_refused) {
    auto sim = bottomedOutSim();
    sim->command(Cmd::GUI_set_failsafe, failsafeWindow(-20000, 20000));
    CHECK(sim->anyText(Cmd::ESP_debug, "Failsafe: force -20000 to 20000 counts"));
    sim->command(Cmd::GUI_set_failsafe, failsafeWindow(5, 5));
    CHECK(sim->anyText(Cmd::ESP_error, "Failsafe refused: min 5 >= max 5"));
    sim->command(Cmd::GUI_set_failsafe, {1, 2, 3});
    CHECK(sim->anyText(Cmd::ESP_error, "Failsafe refused: 3 bytes"));
    // the shock pushes ~60000 counts above the 14000 rest: the run trips the window
    sim->startRun({{10.0, 20}});
    sim->run(5000);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "window -20000 to 20000"));
}

TEST(sensor_stall_stops_the_run) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    sim->sensorsOn = false;
    sim->run(200);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "Safety stop: sensor stalled"));
    CHECK(!sim->m.running);
}

TEST(drive_error_stops_the_run) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}, {20.0, 5}});
    sim->run(2000);
    // an error answer arriving while counting
    DriveFrame e{{0x03, 0x86, 0x03}, 5};
    const uint16_t crc = modbusCrc16(e.bytes, 3);
    e.bytes[3] = crc & 0xFF;
    e.bytes[4] = crc >> 8;
    g_driveReplies.push_back(e);
    sim->run(10);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "Drive error 0x03 (invalid data) on function 0x06"));
    CHECK(sim->anyText(Cmd::ESP_error, "Safety stop: drive fault"));
    CHECK(!sim->m.running);
}

TEST(drive_refusing_the_start_is_reported) {
    auto sim = bottomedOutSim();
    sim->m.exceptionsToSend = 0;
    sim->command(Cmd::GUI_run_request, {1});
    sim->command(Cmd::GUI_calibrate);
    sim->runUntilState(State::Armed, 40000);
    sim->command(Cmd::GUI_send_sequence, guiStep(0, 5, 10.0));
    sim->m.exceptionsToSend = 2; // refuses the frequency and the start
    sim->command(Cmd::GUI_run_start);
    sim->run(10);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "last sent: 0x06 reg 0x2000 = 0x0001 ; 0x06 reg 0x800A = 0x03E8"));
}

TEST(drive_that_never_answers_is_assumed_at_speed) {
    auto sim = bottomedOutSim();
    sim->m.answerQueries = false;
    sim->startRun({{10.0, 3}});
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 1);
}

TEST(counting_starts_when_the_yoke_is_really_at_speed) {
    auto sim = bottomedOutSim();
    sim->m.answerQueries = false;  // the drive says nothing: only the position can tell
    sim->m.rampHzPerS = 6;         // 6.7 s to 40 Hz: far longer than the old 3 s guess
    sim->startRun({{40.0, 3}});
    double hzAtSpeed = 0;
    CHECK(sim->runUntil([&] {
        if (sim->anyText(Cmd::ESP_debug, "at speed, counting")) {
            hzAtSpeed = sim->m.hz;
            return true;
        }
        return false;
    }, 30000));
    std::printf("    counting starts at %.2f Hz (target 40)\n", hzAtSpeed);
    CHECK(hzAtSpeed > 40 * 0.97);
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 1);
}

TEST(every_step_of_a_sweep_starts_at_its_speed) {
    auto sim = bottomedOutSim();
    sim->m.answerQueries = false;
    sim->m.rampHzPerS = 15;
    sim->startRun({{5.0, 2}, {20.0, 3}, {50.0, 3}, {35.0, 3}});
    std::vector<double> speeds;
    size_t seen = 0;
    CHECK(sim->runUntil([&] {
        size_t now = 0;
        for (const GuiEvent& e : g_guiEvents) {
            if (e.flag == Cmd::ESP_debug && e.text().find("at speed, counting") != std::string::npos) {
                now++;
            }
        }
        if (now > seen) {
            seen = now;
            speeds.push_back(sim->m.hz);
        }
        return sim->count(Cmd::ESP_sequence_separator) == 4;
    }, 120000));
    const double targets[4] = {5, 20, 50, 35};
    CHECK(speeds.size() == 4);
    for (size_t i = 0; i < speeds.size() && i < 4; i++) {
        std::printf("    step %zu starts at %.2f Hz (target %.0f)\n", i + 1, speeds[i], targets[i]);
        CHECK(std::fabs(speeds[i] - targets[i]) < 0.03 * targets[i]);
    }
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
}

TEST(slow_steps_work_when_the_yoke_runs_a_few_percent_fast) {
    // on the machine the yoke does 50 mm/s in a 4.54 s cycle instead of 4.705 s (3.5 % fast)
    auto sim = bottomedOutSim();
    sim->m.cyclesPerSecondPerHz = 0.1 * 1.037;
    sim->startRun({{2.12, 2}, {4.25, 2}});
    CHECK(sim->runUntilState(State::Idle, 120000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 2);
}

TEST(yoke_that_never_settles_is_a_fault) {
    auto sim = bottomedOutSim();
    sim->m.rampHzPerS = 0.2; // the drive crawls towards 40 Hz: the speed never stops changing
    sim->startRun({{40.0, 3}});
    CHECK(sim->runUntilState(State::Panic, Config::SPEEDUP_TIMEOUT_MS + 5000));
    CHECK(sim->anyText(Cmd::ESP_error, "yoke didn't settle at 40.00 Hz"));
    CHECK(sim->count(Cmd::ESP_emergency) >= 1);
}

TEST(slow_cycles_are_not_a_cycle_timeout) {
    // 1 Hz at the drive: a 9 s cycle, and the first one counts only from the next trip to the top
    // (up to 18 s): longer than the old fixed 10 s
    auto sim = bottomedOutSim();
    sim->m.cyclesPerSecondPerHz = 0.1 * 1.1; // the real yoke runs as if the drive were 0.1 Hz faster
    sim->startRun({{1.0, 2}});
    CHECK(sim->runUntilState(State::Idle, 300000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
    CHECK(sim->count(Cmd::ESP_sequence_separator) == 1);
}

TEST(a_fast_step_that_stops_cycling_is_stopped_quickly) {
    auto sim = bottomedOutSim();
    bool frozen = false;
    sim->sampleHook = [&](SensorSample& s) {
        if (frozen) s.position = 400000; // the yoke is stuck mid-stroke
    };
    sim->startRun({{20.0, 50}});
    CHECK(sim->runUntil([&] { return sim->anyText(Cmd::ESP_debug, "at speed, counting"); }, 30000));
    sim->run(1000);
    frozen = true;
    const uint32_t frozenAtMs = sim->nowMs;
    CHECK(sim->runUntilState(State::Panic, 10000));
    CHECK(sim->nowMs - frozenAtMs <= Config::CYCLE_TIMEOUT_MIN_MS + 100);
    CHECK(sim->anyText(Cmd::ESP_error, "no cycles detected"));
}

TEST(run_requests_that_are_refused) {
    Sim sim;
    sim.sensorsOn = false;
    sim.run(200);
    sim.command(Cmd::GUI_run_request, {1}); // no sensor data
    CHECK(sim.count(Cmd::ESP_run_denied) == 1);
    sim.sensorsOn = true;
    sim.run(100);
    sim.command(Cmd::GUI_run_request, {0});
    sim.command(Cmd::GUI_run_request, {(uint8_t)(MAX_SEQUENCE_STEPS + 1)});
    sim.command(Cmd::GUI_run_request, {});
    CHECK(sim.count(Cmd::ESP_run_denied) == 4);
    CHECK(sim.sm.state() == State::Idle);

    // the stroke isn't known yet (no bottom out, no calibration)
    sim.command(Cmd::GUI_run_request, {1});
    CHECK(sim.sm.state() == State::Armed);
    sim.command(Cmd::GUI_send_sequence, guiStep(0, 5, 10.0));
    sim.command(Cmd::GUI_run_start);
    CHECK(sim.count(Cmd::ESP_run_denied) == 5);
    CHECK(sim.sm.state() == State::Idle);
    CHECK(!sim.m.running);

    // incomplete sequence
    sim.command(Cmd::GUI_run_request, {2});
    sim.command(Cmd::GUI_send_sequence, guiStep(0, 5, 10.0));
    sim.command(Cmd::GUI_run_start);
    CHECK(sim.count(Cmd::ESP_run_denied) == 6);
    CHECK(sim.anyText(Cmd::ESP_error, "sequence incomplete, 1 of 2"));
}

TEST(armed_without_start_times_out) {
    Sim sim;
    sim.run(100);
    sim.command(Cmd::GUI_run_request, {1});
    CHECK(sim.sm.state() == State::Armed);
    sim.run(Config::ARMED_TIMEOUT_MS + 100);
    CHECK(sim.sm.state() == State::Idle);
    CHECK(sim.count(Cmd::ESP_run_denied) == 1);
}

TEST(busy_machine_refuses_without_stopping) {
    Sim sim;
    sim.run(100);
    sim.command(Cmd::GUI_bottom_out);
    sim.run(2000);
    sim.command(Cmd::GUI_run_request, {1});
    CHECK(sim.count(Cmd::ESP_run_denied) == 1);
    CHECK(sim.sm.state() == State::BottomOut);
    sim.command(Cmd::GUI_set_rpm, guiStep(0, 1, 30.0) /* not a valid frame size anyway */);
    CHECK(sim.anyText(Cmd::ESP_error, "Drive frame refused"));
    CHECK(sim.runUntilState(State::Idle, 60000));
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
}

TEST(abort_stops_everything) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(3000);
    CHECK(sim->m.running);
    sim->command(Cmd::GUI_abort);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(!sim->m.running);
    CHECK(g_guiEvents.back().kind == GuiEvent::Flush); // the points so far still go out
}

// The bottom out at the end of a run: the drive first slows to BOTTOM_OUT_CENTIHZ and has to be there
// (reported by the drive) before the stop point is looked for. The stop must then be sent at that speed,
// not at the speed of the last step.
static double hzWhenTheStopIsSent(Sim& sim) {
    double hz = -1;
    sim.runUntil([&] {
        if (!sim.m.running) {
            hz = sim.m.hz;
            return true;
        }
        return false;
    }, 90000);
    return hz;
}

TEST(run_end_slows_down_before_the_bottom_out) {
    auto sim = bottomedOutSim();
    sim->startRun({{40.0, 3}}); // 4 turns of the crank per second
    CHECK(sim->runUntil([&] { return sim->count(Cmd::ESP_sequence_separator) == 1; }, 60000));
    const double hz = hzWhenTheStopIsSent(*sim);
    const double slow = Config::BOTTOM_OUT_CENTIHZ / 100.0;
    std::printf("    the stop was sent at %.2f Hz (bottom out speed %.2f Hz)\n", hz, slow);
    CHECK(hz > slow - 0.3 && hz < slow + 0.3);
    CHECK(sim->anyText(Cmd::ESP_debug, "Bottom out: slowing"));
    CHECK(sim->anyText(Cmd::ESP_debug, "looking for the stop point"));
    CHECK(sim->runUntilState(State::Idle, 60000));
    // run_finished is sent as the end of the last points flush
    const auto flush = std::find_if(g_guiEvents.rbegin(), g_guiEvents.rend(),
                                    [](const GuiEvent& e) { return e.kind == GuiEvent::Flush; });
    CHECK(flush != g_guiEvents.rend() && flush->flag == Cmd::ESP_run_finished);
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
}

TEST(bottom_out_waits_for_the_drive_to_really_slow_down) {
    auto sim = bottomedOutSim();
    sim->m.rampHzPerS = 4; // a slow ramp: 20 Hz to 2 Hz takes 4.5 s, longer than the old 3 s assumption
    sim->startRun({{20.0, 3}});
    CHECK(sim->runUntil([&] { return sim->count(Cmd::ESP_sequence_separator) == 1; }, 90000));
    const double hz = hzWhenTheStopIsSent(*sim);
    const double slow = Config::BOTTOM_OUT_CENTIHZ / 100.0;
    CHECK(hz > slow - 0.3 && hz < slow + 0.3);
    CHECK(sim->runUntilState(State::Idle, 60000));
    CHECK(sim->count(Cmd::ESP_emergency) == 0);
}

TEST(bottom_out_that_never_slows_down_is_a_fault) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 2}});
    CHECK(sim->runUntil([&] { return sim->count(Cmd::ESP_sequence_separator) == 1; }, 60000));
    sim->run(100);
    sim->m.rampHzPerS = 0.01; // the drive can't get to 2 Hz (and says so): not within the timeout
    CHECK(sim->runUntilState(State::Panic, Config::BOTTOM_OUT_TIMEOUT_MS + 5000));
    CHECK(sim->anyText(Cmd::ESP_error, "didn't slow to"));
    CHECK(sim->count(Cmd::ESP_emergency) == 1);
}

TEST(bottom_out_only) {
    Sim sim;
    sim.run(100);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.runUntilState(State::Idle, 60000));
    CHECK(sim.anyText(Cmd::ESP_message, "Bottom out done"));
    CHECK(sim.count(Cmd::ESP_bottom_out_data) == 1);
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
    const double turn = std::fmod(sim.m.revolutions, 1.0);
    CHECK(turn > 0.25 && turn < 0.75);
}

// ESP_live_data: [position][min][max][force][temperature], int24 each.
static std::vector<int32_t> liveValues(const GuiEvent& e) {
    std::vector<int32_t> v;
    for (size_t i = 0; i + 3 <= e.payload.size(); i += 3) v.push_back(readInt24BE(&e.payload[i]));
    return v;
}

TEST(live_data_every_heartbeat_with_zeros_when_unknown) {
    Sim sim;
    sim.sensorsOn = false;
    sim.run(200); // sensors stale
    const int first = sim.count(Cmd::ESP_live_data);
    sim.run(1000);
    // every 200 ms, whatever the sensors do
    CHECK(std::abs(sim.count(Cmd::ESP_live_data) - first - 5) <= 1);
    const GuiEvent* e = sim.last(Cmd::ESP_live_data);
    CHECK(e != nullptr && e->payload.size() == 15);
    if (e) CHECK(liveValues(*e) == std::vector<int32_t>({0, 0, 0, 0, 0}));

    // sensors on, stroke still unknown: position and force, no stroke
    sim.sensorsOn = true;
    sim.run(400);
    e = sim.last(Cmd::ESP_live_data);
    if (e) {
        const auto v = liveValues(*e);
        CHECK(std::abs(v[0] - sim.m.position()) < 2000);
        CHECK(v[1] == 0 && v[2] == 0);
        CHECK(std::abs(v[3] - 14000) < 100);
        CHECK(v[4] == 0);
    }
    // during a motion state too
    sim.command(Cmd::GUI_bottom_out);
    const int before = sim.count(Cmd::ESP_live_data);
    sim.run(1000);
    CHECK(sim.count(Cmd::ESP_live_data) - before >= 4);
}

TEST(live_data_carries_the_temperature) {
    Sim sim;
    sim.sm.setTemperature(2345); // 23.45 degC
    sim.run(400);
    const GuiEvent* e = sim.last(Cmd::ESP_live_data);
    CHECK(e != nullptr && liveValues(*e)[4] == 2345);
    sim.sm.setTemperature(0); // unknown
    sim.run(400);
    e = sim.last(Cmd::ESP_live_data);
    CHECK(e != nullptr && liveValues(*e)[4] == 0);
}

TEST(live_data_carries_the_stroke_after_a_bottom_out) {
    auto sim = bottomedOutSim();
    sim->run(400);
    const GuiEvent* e = sim->last(Cmd::ESP_live_data);
    CHECK(e != nullptr);
    if (e) {
        const auto v = liveValues(*e);
        CHECK(std::abs(v[1] - 100000) < 3000);
        CHECK(std::abs(v[2] - 700000) < 3000);
        CHECK(v[0] >= v[1] - 3000 && v[0] <= v[2] + 3000);
    }
}

TEST(drive_keep_alive_only_when_the_link_is_quiet) {
    Sim sim;
    const int first = sim.m.queries;
    sim.run(2000);
    // idle: nothing else goes to the drive, one keep-alive read per heartbeat
    CHECK(std::abs(sim.m.queries - first - 10) <= 1);
    for (const auto& f : sim.m.framesReceived) CHECK(f[1] != 0x08); // the drive refuses 08H
    // while speeding up, the speed queries are enough: no extra keep-alive
    auto sim2 = bottomedOutSim();
    sim2->startRun({{10.0, 3}});
    const int before = sim2->m.queries;
    // speeding up (0 to 10 Hz takes 0.5 s in the sim): a query every 200 ms
    sim2->run(400);
    CHECK(sim2->m.queries - before <= 3); // not doubled by keep-alives
    // counting: no speed queries any more, the keep-alive takes over
    sim2->run(1000);
    CHECK(std::abs(sim2->m.queries - before - 7) <= 2);
    CHECK(sim2->count(Cmd::ESP_error) == 0);
}

TEST(drive_setup_on_connect) {
    Sim sim;
    sim.command(Cmd::GUI_check_connection);
    CHECK(sim.wrote(DRIVE_REG_COMM_TIMEOUT_RAM, Config::DRIVE_COMM_TIMEOUT_DECISECONDS));
    CHECK(!sim.wrote(DRIVE_REG_CONTROL, 0x0007)); // never a fault reset
    CHECK(Config::DRIVE_COMM_TIMEOUT_DECISECONDS == 3);
    CHECK(sim.count(Cmd::ESP_good_connection) == 1);
}

TEST(estop_during_a_run_and_the_reset_button) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    CHECK(sim->m.running);
    // a 4 ms glitch on the relay does nothing
    sim->safetyReady = false;
    sim->run(4);
    sim->safetyReady = true;
    sim->run(100);
    CHECK(sim->sm.state() == State::Operating);
    // e-stop
    sim->safetyReady = false;
    sim->run(20);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(!sim->m.running);
    CHECK(sim->count(Cmd::ESP_emergency) == 1);
    CHECK(sim->anyText(Cmd::ESP_error, "Safety circuit triggered"));
    // the GUI can't clear it, neither by Stop nor by reconnecting
    sim->command(Cmd::GUI_abort);
    CHECK(sim->sm.state() == State::Panic);
    sim->command(Cmd::GUI_check_connection);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->count(Cmd::ESP_emergency) == 2); // told again to the new GUI
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 0);
    sim->command(Cmd::GUI_run_request, {1});
    CHECK(sim->count(Cmd::ESP_run_denied) >= 1);
    sim->run(5000);
    CHECK(sim->sm.state() == State::Panic);
    // reset button: the relay closes, the panic clears by itself
    sim->safetyReady = true;
    sim->run(Config::SAFETY_CLEAR_MS - 20);
    CHECK(sim->sm.state() == State::Panic);
    sim->run(40);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 1);
    CHECK(!sim->wrote(DRIVE_REG_CONTROL, 0x0007)); // the reset button needs no fault reset from the ESP
}

TEST(software_stop_needs_rearm_and_a_closed_circuit) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    sim->sensorsOn = false; // sensor stall
    sim->run(200);
    sim->sensorsOn = true;
    CHECK(sim->sm.state() == State::Panic);
    sim->run(2000); // the relay never opened: stays stopped until the operator rearms
    CHECK(sim->sm.state() == State::Panic);
    CHECK(!sim->wrote(DRIVE_REG_CONTROL, 0x0007));
    sim->command(Cmd::GUI_rearm); // drive reset, and the circuit is closed: cleared at once
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 1);
    CHECK(sim->wrote(DRIVE_REG_CONTROL, 0x0007));

    // panic, then the e-stop as well: the reset button acknowledges both
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    sim->sensorsOn = false;
    sim->run(200);
    sim->sensorsOn = true;
    CHECK(sim->sm.state() == State::Panic);
    sim->safetyReady = false;
    sim->run(100);
    sim->safetyReady = true;
    sim->run(Config::SAFETY_CLEAR_MS + 20);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 2);
}

TEST(safety_stop_is_repeated_with_the_live_data) {
    // a GUI that missed ESP_emergency is told again every heartbeat, and the repeats stop with the stop
    Sim sim;
    sim.run(100);
    sim.safetyReady = false;
    sim.run(20);
    CHECK(sim.sm.state() == State::Panic);
    const int first = sim.count(Cmd::ESP_emergency);
    CHECK(first >= 1);
    sim.run(1000);
    CHECK(sim.count(Cmd::ESP_emergency) - first >= 4);
    sim.safetyReady = true;
    sim.run(Config::SAFETY_CLEAR_MS + 20);
    CHECK(sim.sm.state() == State::Idle);
    const int last = sim.count(Cmd::ESP_emergency);
    sim.run(1000);
    CHECK(sim.count(Cmd::ESP_emergency) == last);
}

TEST(rearm_with_the_door_still_open) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    sim->safetyReady = false; // door opened: the drive's ready relay opens
    sim->run(20);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(!sim->wrote(DRIVE_REG_CONTROL, 0x0007));
    sim->command(Cmd::GUI_rearm); // the drive can't be reset while the door is open: the relay stays open
    CHECK(sim->wrote(DRIVE_REG_CONTROL, 0x0007));
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_message, "Rearm: drive reset sent"));
    CHECK(!sim->anyText(Cmd::ESP_error, "Rearm failed"));
    sim->run(Config::SAFETY_REARM_WAIT_MS + 100);
    CHECK(sim->anyText(Cmd::ESP_error, "Rearm failed: the safety circuit is still triggered"));
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 0);
    CHECK(!sim->m.running);
    // the door is closed, Rearm again: the drive closes the relay
    sim->command(Cmd::GUI_rearm);
    sim->run(100);
    sim->safetyReady = true;
    sim->run(Config::SAFETY_CLEAR_MS + 20);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 1);
    CHECK(!sim->m.running); // never starts by itself
}

TEST(rearm_clears_when_the_circuit_closes_in_time) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    sim->safetyReady = false;
    sim->run(20);
    CHECK(sim->sm.state() == State::Panic);
    sim->command(Cmd::GUI_rearm);
    sim->run(300);
    CHECK(sim->sm.state() == State::Panic);
    sim->safetyReady = true; // the reset worked: the relay closes
    sim->run(Config::SAFETY_CLEAR_MS + 20);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 1);
    sim->run(Config::SAFETY_REARM_WAIT_MS + 100);
    CHECK(!sim->anyText(Cmd::ESP_error, "Rearm failed"));
}

TEST(rearm_when_nothing_is_stopped) {
    Sim sim;
    sim.run(100);
    sim.command(Cmd::GUI_rearm); // the GUI was out of step: it is told the stop is over
    CHECK(sim.sm.state() == State::Idle);
    CHECK(sim.count(Cmd::ESP_emergency_clear) == 1);
    CHECK(!sim.wrote(DRIVE_REG_CONTROL, 0x0007));
}

TEST(boot_with_the_circuit_open) {
    Sim sim;
    sim.safetyReady = false;
    sim.run(50);
    CHECK(sim.sm.state() == State::Panic);
    CHECK(!sim.m.running);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.sm.state() == State::Panic);
    CHECK(sim.count(Cmd::ESP_run_denied) == 1); // the GUI leaves its BottomOut state
    sim.safetyReady = true;
    sim.run(Config::SAFETY_CLEAR_MS + 20);
    CHECK(sim.sm.state() == State::Idle);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.sm.state() == State::BottomOut);
}

TEST(reboot_turns_the_drive_timeout_off) {
    Sim sim;
    sim.command(Cmd::GUI_force_reboot);
    CHECK(sim.sm.rebootRequested());
    CHECK(sim.wrote(DRIVE_REG_COMM_TIMEOUT_RAM, 0));
    CHECK(!sim.m.running);
}

// --- GUI heartbeat ---------------------------------------------------------------

TEST(gui_pings_keep_the_run_going) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 40}});
    sim->run(5000); // many times GUI_TIMEOUT_MS, with only the pings from the GUI
    CHECK(sim->sm.state() == State::Operating);
    CHECK(sim->m.running);
    CHECK(sim->count(Cmd::ESP_not_connected) == 0);
    CHECK(!sim->anyText(Cmd::ESP_error, "GUI silent"));
}

TEST(silent_gui_stops_the_run) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 40}});
    sim->run(2000);
    CHECK(sim->m.running);
    sim->guiAlive = false; // the GUI froze; its last ping is up to 200 ms old
    sim->run(50);
    CHECK(sim->sm.state() == State::Operating); // not yet: GUI_TIMEOUT_MS counts from the last ping
    sim->run(Config::GUI_TIMEOUT_MS);
    CHECK(sim->sm.state() == State::Idle);
    CHECK(!sim->m.running);
    CHECK(sim->anyText(Cmd::ESP_error, "GUI silent"));
    CHECK(sim->count(Cmd::ESP_emergency) == 0); // not a panic: nothing needs the reset button
    CHECK(sim->count(Cmd::ESP_not_connected) == 0); // nobody to tell yet
    CHECK(!sim->wrote(DRIVE_REG_CONTROL, 0x0007)); // never a fault reset

    // The GUI comes back: its next ping learns the ESP dropped it, and it connects again.
    sim->guiAlive = true;
    sim->run(Sim::GUI_PING_MS + 10);
    CHECK(sim->count(Cmd::ESP_not_connected) == 1);
    sim->command(Cmd::GUI_check_connection);
    sim->run(2000);
    CHECK(sim->count(Cmd::ESP_not_connected) == 1); // linked again, no more answers
    CHECK(sim->sm.state() == State::Idle);
}

TEST(silent_gui_in_every_state) {
    // Armed, Calibration and BottomOut are stopped too, not only the run.
    {
        Sim sim;
        sim.command(Cmd::GUI_run_request, {1});
        sim.run(100);
        CHECK(sim.sm.state() == State::Armed);
        sim.guiAlive = false;
        sim.run(Config::GUI_TIMEOUT_MS + Sim::GUI_PING_MS + 20);
        CHECK(sim.sm.state() == State::Idle);
    }
    {
        Sim sim;
        sim.command(Cmd::GUI_bottom_out);
        sim.run(2000);
        CHECK(sim.sm.state() == State::BottomOut);
        CHECK(sim.m.running);
        sim.guiAlive = false;
        sim.run(Config::GUI_TIMEOUT_MS + Sim::GUI_PING_MS + 20);
        CHECK(sim.sm.state() == State::Idle);
        CHECK(!sim.m.running);
        CHECK(sim.anyText(Cmd::ESP_error, "GUI silent"));
    }
    {
        Sim sim;
        sim.command(Cmd::GUI_run_request, {1});
        sim.command(Cmd::GUI_calibrate);
        sim.run(2000);
        CHECK(sim.sm.state() == State::Calibration);
        sim.guiAlive = false;
        sim.run(Config::GUI_TIMEOUT_MS + Sim::GUI_PING_MS + 20);
        CHECK(sim.sm.state() == State::Idle);
        CHECK(!sim.m.running);
    }
}

TEST(silent_gui_leaves_a_safety_stop_alone) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 40}});
    sim->run(2000);
    sim->sensorsOn = false; // sensor stall
    sim->run(200);
    sim->sensorsOn = true;
    CHECK(sim->sm.state() == State::Panic);
    sim->guiAlive = false;
    sim->run(2000);
    CHECK(sim->sm.state() == State::Panic); // only Rearm or the reset button leaves it
    CHECK(sim->count(Cmd::ESP_emergency_clear) == 0);
    sim->guiAlive = true;
    sim->run(Sim::GUI_PING_MS + 10);
    CHECK(sim->count(Cmd::ESP_not_connected) == 1);
    sim->command(Cmd::GUI_check_connection); // the reconnecting GUI is told, it doesn't clear it
    CHECK(sim->sm.state() == State::Panic && sim->count(Cmd::ESP_emergency_clear) == 0);
    CHECK(sim->anyText(Cmd::ESP_error, "Safety active: sensor stalled"));
    sim->command(Cmd::GUI_rearm);
    CHECK(sim->sm.state() == State::Idle && sim->count(Cmd::ESP_emergency_clear) == 1);
}

TEST(silent_gui_stops_the_debug_motor) {
    Sim sim;
    sim.command(Cmd::GUI_check_connection);
    sim.run(100);
    sim.m.running = true; // a motor the debug button started in Idle
    sim.guiAlive = false;
    sim.run(Config::GUI_TIMEOUT_MS + Sim::GUI_PING_MS + 20);
    CHECK(!sim.m.running);
    CHECK(sim.sm.state() == State::Idle);
    CHECK(!sim.anyText(Cmd::ESP_error, "GUI silent")); // nothing was interrupted: debug text only
}

TEST(heartbeat_from_an_unknown_gui_is_answered_once) {
    Sim sim;
    sim.run(3000); // nobody ever talked to the ESP: nothing to time out
    CHECK(!sim.anyText(Cmd::ESP_debug, "GUI silent"));
    CHECK(!sim.anyText(Cmd::ESP_error, "GUI silent"));
    sim.command(Cmd::GUI_heartbeat);
    CHECK(sim.count(Cmd::ESP_not_connected) == 1);
    sim.command(Cmd::GUI_heartbeat);
    CHECK(sim.count(Cmd::ESP_not_connected) == 1);
    sim.run(1000);
    CHECK(sim.sm.state() == State::Idle);
}

TEST(force_sign) {
    if (Config::INVERT_FORCE) {
        CHECK(orientForce(1000) == -1000);
        CHECK(orientForce(-1000) == 1000);
        CHECK(orientForce(INT24_MIN) == INT24_MAX);
        CHECK(orientForce(INT24_MAX) == -INT24_MAX);
    } else {
        CHECK(orientForce(1000) == 1000);
        CHECK(orientForce(INT24_MIN) == INT24_MIN);
    }
}

TEST(debug_buttons_in_idle) {
    Sim sim;
    sim.run(500);
    sim.command(Cmd::GUI_calibrate); // only while Armed
    CHECK(sim.anyText(Cmd::ESP_error, "Calibration refused: the machine is idle"));
    CHECK(sim.count(Cmd::ESP_calibration_data) == 0);
    CHECK(sim.sm.state() == State::Idle && !sim.m.running);

    uint8_t frame[8];
    buildWriteRequest(DRIVE_ADDRESS, DRIVE_REG_SET_FREQUENCY_RAM, 1234, frame);
    sim.command(Cmd::GUI_set_rpm, std::vector<uint8_t>(frame, frame + 8));
    CHECK(sim.m.setHz == 12.34);

    sim.command(Cmd::GUI_force_reboot);
    CHECK(sim.sm.rebootRequested());
}

// --- ADC register repairs -----------------------------------------------------------

// What the sensor task queues after it wrote the ADC's registers back: here the
// chip was found at its power-on data rate (0xF0).
static AdcRecovery adcRepair(uint32_t count, bool requested = false) {
    AdcRecovery r{};
    r.count = count;
    r.requested = requested;
    r.found[3] = 0xF0;
    return r;
}

TEST(adc_repair_while_idle_is_only_reported) {
    Sim sim;
    sim.run(200);
    sim.sm.onAdcRecovered(adcRepair(1), sim.nowMs);
    CHECK(sim.sm.state() == State::Idle);
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
    CHECK(sim.anyText(Cmd::ESP_error, "No action needed, system recovered"));
    CHECK(sim.anyText(Cmd::ESP_debug, "repair 1"));
    CHECK(sim.anyText(Cmd::ESP_debug, "drate F0"));
}

TEST(adc_repair_while_armed_is_only_reported) {
    Sim sim;
    sim.run(200);
    sim.command(Cmd::GUI_run_request, {1});
    CHECK(sim.sm.state() == State::Armed);
    sim.sm.onAdcRecovered(adcRepair(1), sim.nowMs);
    CHECK(sim.sm.state() == State::Armed);
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
    CHECK(sim.anyText(Cmd::ESP_error, "No action needed"));
}

TEST(adc_repair_during_a_run_is_a_safety_stop) {
    auto sim = bottomedOutSim();
    sim->startRun({{10.0, 20}});
    sim->run(2000);
    CHECK(sim->sm.state() == State::Operating);
    sim->sm.onAdcRecovered(adcRepair(1), sim->nowMs);
    CHECK(sim->sm.state() == State::Panic);
    CHECK(sim->anyText(Cmd::ESP_error, "Please restart your last action"));
    CHECK(!sim->anyText(Cmd::ESP_error, "No action needed"));
    CHECK(sim->count(Cmd::ESP_emergency) >= 1);
    sim->run(200);
    CHECK(!sim->m.running);
    // the operator clears it like any other software stop
    sim->command(Cmd::GUI_rearm);
    CHECK(sim->sm.state() == State::Idle);
}

TEST(adc_repair_during_calibration_and_bottom_out_is_a_safety_stop) {
    {
        Sim sim;
        sim.run(200);
        sim.command(Cmd::GUI_run_request, {1});
        sim.command(Cmd::GUI_calibrate);
        CHECK(sim.sm.state() == State::Calibration);
        sim.sm.onAdcRecovered(adcRepair(1), sim.nowMs);
        CHECK(sim.sm.state() == State::Panic);
        CHECK(sim.count(Cmd::ESP_run_denied) >= 1); // the GUI is waiting for the calibration
    }
    {
        Sim sim;
        sim.run(200);
        sim.command(Cmd::GUI_bottom_out);
        sim.run(600); // the check asked for when it started is long done
        CHECK(sim.sm.state() == State::BottomOut);
        sim.sm.onAdcRecovered(adcRepair(1), sim.nowMs);
        CHECK(sim.sm.state() == State::Panic);
        CHECK(sim.anyText(Cmd::ESP_error, "Please restart your last action"));
    }
}

TEST(adc_check_is_asked_for_when_leaving_idle) {
    Sim sim;
    sim.run(200);
    CHECK(!sim.sm.takeAdcCheckRequest());
    sim.command(Cmd::GUI_run_request, {1});
    CHECK(sim.sm.takeAdcCheckRequest());
    CHECK(!sim.sm.takeAdcCheckRequest()); // once
    sim.command(Cmd::GUI_abort);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.sm.takeAdcCheckRequest());
    // a refused request asks for nothing
    sim.command(Cmd::GUI_run_request, {1}); // the machine is busy
    CHECK(!sim.sm.takeAdcCheckRequest());
}

TEST(adc_repair_found_by_the_check_at_the_start_carries_on) {
    Sim sim;
    sim.run(200);
    sim.command(Cmd::GUI_bottom_out);
    CHECK(sim.sm.takeAdcCheckRequest());
    sim.sm.onAdcRecovered(adcRepair(1, true), sim.nowMs); // the answer, a couple of ms later
    CHECK(sim.sm.state() == State::BottomOut);
    CHECK(sim.count(Cmd::ESP_emergency) == 0);
    CHECK(sim.anyText(Cmd::ESP_error, "No action needed"));
    sim.run(200);
    CHECK(sim.sm.state() == State::BottomOut);
}

TEST(adc_repairs_are_reported_once_per_second) {
    Sim sim;
    sim.run(200);
    sim.sm.onAdcRecovered(adcRepair(1), sim.nowMs);
    sim.run(100);
    sim.sm.onAdcRecovered(adcRepair(2), sim.nowMs);
    sim.run(100);
    sim.sm.onAdcRecovered(adcRepair(3), sim.nowMs);
    int errors = 0;
    for (const auto& e : g_guiEvents)
        errors += e.kind == GuiEvent::Command && e.flag == Cmd::ESP_error &&
                  e.text().find("No action needed") != std::string::npos;
    CHECK(errors == 1);
    sim.run(1000);
    sim.sm.onAdcRecovered(adcRepair(4), sim.nowMs);
    CHECK(sim.anyText(Cmd::ESP_debug, "repair 4"));
    CHECK(sim.count(Cmd::ESP_error) == 2);
}

int main() {
    for (const auto& t : tests()) {
        g_test = t.name;
        const int before = g_failures;
        t.fn();
        std::printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", t.name);
    }
    std::printf("\n%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
