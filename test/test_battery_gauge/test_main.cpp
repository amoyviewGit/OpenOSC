// Battery gauge cutoff (include/openosc/power/battery.hpp): the factory firmware's 3.40 V.
// - percent reads 0 % at 3.40 V and above it just over;
// - 3.40 V and over never makes the battery low; under it for LowWindows windows does, PC9 high or not;
// - the display shows the 100 % (TopMv) and 4.20 V boundaries at once; a no-cell window breaks the runs.
// - a display trim shows at once; one out of bounds is refused and the trim in use stays (GitHub #697).
#include "openosc/power/battery.hpp"
#include <unity.h>

using openosc::power::BatteryGauge;
using openosc::power::LowBatteryWarning;

namespace {
// The ADC code whose window average converts to `mv` on the factory scale (5000 mV per 4166 codes).
uint16_t code(uint32_t mv) { return uint16_t((mv * 4166 + 4999) / 5000); }

void feedCode(BatteryGauge &gauge, uint16_t raw, unsigned windows) {
    for (unsigned i = 0; i < windows * BatteryGauge::Window; ++i) gauge.sample(raw);
}
void feed(BatteryGauge &gauge, uint32_t mv, unsigned windows) { feedCode(gauge, code(mv), windows); }
void pins(BatteryGauge &gauge, bool external, bool chargeStatusHigh) {
    for (int i = 0; i < 11; ++i) gauge.digital(external, chargeStatusHigh);
}
BatteryGauge onBattery() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(false, false);
    return gauge;
}
}

void setUp() {}
void tearDown() {}

void test_percent_zero_at_cutoff() {
    TEST_ASSERT_EQUAL_UINT8(0, BatteryGauge::percent(3400));
    TEST_ASSERT_EQUAL_UINT8(0, BatteryGauge::percent(3300));
    TEST_ASSERT_GREATER_THAN_UINT8(0, BatteryGauge::percent(3450));
    TEST_ASSERT_EQUAL_UINT8(25, BatteryGauge::percent(3550));
    TEST_ASSERT_EQUAL_UINT8(52, BatteryGauge::percent(3750));
    TEST_ASSERT_EQUAL_UINT8(98, BatteryGauge::percent(4100));
    TEST_ASSERT_EQUAL_UINT8(100, BatteryGauge::percent(BatteryGauge::TopMv));
    TEST_ASSERT_EQUAL_UINT8(100, BatteryGauge::percent(4200));
}

void test_not_low_at_cutoff() {
    auto gauge = onBattery();
    feed(gauge, 3420, 10);
    TEST_ASSERT_TRUE(gauge.state().valid);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3401, 10);
    TEST_ASSERT_FALSE(gauge.state().low);
}

void test_low_under_cutoff() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// PC9 stuck high on battery (GitHub #23, PC11 high as when full): a low cell still triggers the warning.
void test_low_with_pc9_high() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3600, 2);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    LowBatteryWarning warning;
    TEST_ASSERT_TRUE(warning.poll(gauge.state()));
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    feed(gauge, 3450, BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// A PC9 edge starts the verdict over: the windows before it don't count.
void test_pc9_edge_restarts_verdict() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// Charging (PC9 high, PC11 low): a flat cell on precharge is never low, and connecting the charger clears the low flag.
void test_charging_never_low() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    feed(gauge, 3380, 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3200, 10);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// Charging shows under 100 % until PC11 says full.
void test_charging_not_full() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    feed(gauge, 4150, 2);
    TEST_ASSERT_EQUAL_UINT8(99, gauge.state().percent);
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 4150, 2);
    TEST_ASSERT_EQUAL_UINT8(100, gauge.state().percent);
}

// PC9 high with no cell on PC4: never low; a sag under NoCellMv keeps a verdict already made.
void test_no_cell_reading_skipped() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, BatteryGauge::NoCellMv - 200, 4 * BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    feed(gauge, BatteryGauge::NoCellMv - 200, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// PC9 stuck high: the charge status pin alone clears the warning.
void test_charger_with_pc9_stuck_clears_at_once() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    TEST_ASSERT_FALSE(gauge.state().low);
    LowBatteryWarning warning;
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
}

// The factory's 3.40 V or less in ADC codes: 2832 (3398.9 mV) is low, 2833 (3400.1 mV) is not.
void test_cutoff_codes() {
    auto gauge = onBattery();
    feedCode(gauge, 2833, 2 * BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(gauge.state().low);
    feedCode(gauge, 2832, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// A low verdict holds under LowMv + HysteresisMv and clears after LowWindows windows at it.
void test_low_hysteresis() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    feed(gauge, BatteryGauge::LowMv + BatteryGauge::HysteresisMv - 10, 10);
    TEST_ASSERT_TRUE(gauge.state().low);
    feed(gauge, BatteryGauge::LowMv + BatteryGauge::HysteresisMv, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_TRUE(gauge.state().low);
    feed(gauge, BatteryGauge::LowMv + BatteryGauge::HysteresisMv, 1);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// With PC9 low a window under NoCellMv is a cell run down, judged as any other.
void test_under_no_cell_judged_on_battery() {
    auto gauge = onBattery();
    feed(gauge, BatteryGauge::NoCellMv - 100, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// Codes above 12 bits are dropped: no window, no level, no verdict.
void test_out_of_range_codes_dropped() {
    auto gauge = onBattery();
    feedCode(gauge, 4096, 10);
    TEST_ASSERT_FALSE(gauge.state().valid);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// A skipped no-cell window ends the runs toward a verdict: low windows around it are not consecutive.
void test_no_cell_window_breaks_runs() {
    BatteryGauge gauge;
    pins(gauge, true, true);
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    feed(gauge, BatteryGauge::NoCellMv - 200, 1);
    feed(gauge, 3380, 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_TRUE(gauge.state().low);
    // The verdict made survives one sag, and the clearing windows around it are not consecutive either.
    feed(gauge, 3450, BatteryGauge::LowWindows - 1);
    feed(gauge, BatteryGauge::NoCellMv - 200, 1);
    feed(gauge, 3450, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
    feed(gauge, 3450, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(gauge.state().low);
}

void test_warn_once_until_the_cell_recovers() {
    auto gauge = onBattery();
    LowBatteryWarning warning;
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    feed(gauge, 3380, 1);
    TEST_ASSERT_TRUE(warning.poll(gauge.state()));

    // Two minutes below the threshold, past the former 60-second shutdown.
    for (unsigned window = 0; window < 60; ++window) {
        feed(gauge, 3300, 1);
        TEST_ASSERT_TRUE(gauge.state().low);
        TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    }

    feed(gauge, BatteryGauge::LowMv + BatteryGauge::HysteresisMv, BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(warning.poll(gauge.state()));
    pins(gauge, true, false);
    TEST_ASSERT_FALSE(warning.poll(gauge.state()));
    pins(gauge, false, false);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(warning.poll(gauge.state()));
}

// The 100 % boundary (TopMv) shows at once in either direction, as 4.20 V does.
void test_top_boundary_shown() {
    auto gauge = onBattery();
    feed(gauge, 4110, 20);
    TEST_ASSERT_EQUAL_UINT16(4110, gauge.state().millivolts);
    feed(gauge, 4128, 20);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT16(BatteryGauge::TopMv, gauge.state().millivolts);
    TEST_ASSERT_EQUAL_UINT8(100, gauge.state().percent);
    feed(gauge, 4112, 20);
    TEST_ASSERT_LESS_THAN_UINT16(BatteryGauge::TopMv, gauge.state().millivolts);
    TEST_ASSERT_LESS_THAN_UINT8(100, gauge.state().percent);
}

// 4.20 V still shows at once (the full-charge boundary), and inside the deadband nothing moves.
void test_full_boundary_shown() {
    BatteryGauge gauge;
    pins(gauge, true, true);
    feed(gauge, 4190, 20);
    TEST_ASSERT_LESS_THAN_UINT16(BatteryGauge::FullMv, gauge.state().millivolts);
    feed(gauge, BatteryGauge::FullMv, 20);
    TEST_ASSERT_EQUAL_UINT16(BatteryGauge::FullMv, gauge.state().millivolts);
    feed(gauge, 4190, 20);
    TEST_ASSERT_LESS_THAN_UINT16(BatteryGauge::FullMv, gauge.state().millivolts);
    const uint16_t shown = gauge.state().millivolts;
    feed(gauge, 4180, 20);
    TEST_ASSERT_EQUAL_UINT16(shown, gauge.state().millivolts);
}

// A trim shows at once on the measured level, without a new window.
void test_trim_shown_at_once() {
    auto gauge = onBattery();
    feed(gauge, 3900, 4);
    const uint16_t factory = gauge.state().millivolts;
    gauge.trim(0, 100);
    TEST_ASSERT_EQUAL_UINT16(factory + 100, gauge.state().millivolts);
    gauge.trim(0, 0);
    TEST_ASSERT_EQUAL_UINT16(factory, gauge.state().millivolts);
}

// A trim out of bounds is refused whole: the one in use stays, also for the windows that follow.
void test_trim_out_of_bounds_keeps_trim_in_use() {
    auto gauge = onBattery();
    feed(gauge, 3900, 4);
    const uint16_t factory = gauge.state().millivolts;
    gauge.trim(0, 100);
    const uint16_t trimmed = gauge.state().millivolts;
    TEST_ASSERT_EQUAL_UINT16(factory + 100, trimmed);
    gauge.trim(0, BatteryGauge::TrimOffsetMv + 1);
    TEST_ASSERT_EQUAL_UINT16(trimmed, gauge.state().millivolts);
    gauge.trim(BatteryGauge::TrimGainPermille + 1, 0);
    TEST_ASSERT_EQUAL_UINT16(trimmed, gauge.state().millivolts);
    gauge.trim(-BatteryGauge::TrimGainPermille - 1, -50); // A valid offset beside an invalid gain is not taken either.
    TEST_ASSERT_EQUAL_UINT16(trimmed, gauge.state().millivolts);
    feed(gauge, 3900, 2);
    TEST_ASSERT_EQUAL_UINT16(trimmed, gauge.state().millivolts);
    // The bounds themselves are valid trims.
    gauge.trim(0, BatteryGauge::TrimOffsetMv);
    TEST_ASSERT_EQUAL_UINT16(factory + BatteryGauge::TrimOffsetMv, gauge.state().millivolts);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_percent_zero_at_cutoff);
    RUN_TEST(test_not_low_at_cutoff);
    RUN_TEST(test_low_under_cutoff);
    RUN_TEST(test_low_with_pc9_high);
    RUN_TEST(test_pc9_edge_restarts_verdict);
    RUN_TEST(test_charging_never_low);
    RUN_TEST(test_charging_not_full);
    RUN_TEST(test_no_cell_reading_skipped);
    RUN_TEST(test_charger_with_pc9_stuck_clears_at_once);
    RUN_TEST(test_cutoff_codes);
    RUN_TEST(test_low_hysteresis);
    RUN_TEST(test_under_no_cell_judged_on_battery);
    RUN_TEST(test_out_of_range_codes_dropped);
    RUN_TEST(test_no_cell_window_breaks_runs);
    RUN_TEST(test_warn_once_until_the_cell_recovers);
    RUN_TEST(test_top_boundary_shown);
    RUN_TEST(test_full_boundary_shown);
    RUN_TEST(test_trim_shown_at_once);
    RUN_TEST(test_trim_out_of_bounds_keeps_trim_in_use);
    return UNITY_END();
}
