// The DMM cards' value line: the DC/AC quantities name their kind (VDC, VAC, ADC, AAC, mVDC, mVAC,
// mADC, mAAC); the others keep the reading's unit.
#include "openosc/ui/format/meter.hpp"
#include <unity.h>

using namespace openosc;
using openosc::ui::MeterText;

void setUp() {}
void tearDown() {}

void test_dc_ac_quantities_name_their_kind() {
    using F = dmm::Function;
    TEST_ASSERT_EQUAL_STRING("VDC", MeterText::cardUnit(F::VoltageDc, "V"));
    TEST_ASSERT_EQUAL_STRING("VAC", MeterText::cardUnit(F::VoltageAc, "V"));
    TEST_ASSERT_EQUAL_STRING("ADC", MeterText::cardUnit(F::CurrentDc, "A"));
    TEST_ASSERT_EQUAL_STRING("AAC", MeterText::cardUnit(F::CurrentAc, "A"));
    TEST_ASSERT_EQUAL_STRING("mVDC", MeterText::cardUnit(F::MillivoltsDc, "mV"));
    TEST_ASSERT_EQUAL_STRING("mVAC", MeterText::cardUnit(F::MillivoltsAc, "mV"));
    TEST_ASSERT_EQUAL_STRING("mADC", MeterText::cardUnit(F::MilliampsDc, "mA"));
    TEST_ASSERT_EQUAL_STRING("mAAC", MeterText::cardUnit(F::MilliampsAc, "mA"));
}

void test_other_functions_keep_their_unit() {
    using F = dmm::Function;
    TEST_ASSERT_EQUAL_STRING("Ω", MeterText::cardUnit(F::Resistance, "Ω"));
    TEST_ASSERT_EQUAL_STRING("kΩ", MeterText::cardUnit(F::Resistance, "kΩ"));
    TEST_ASSERT_EQUAL_STRING("nF", MeterText::cardUnit(F::Capacitance, "nF"));
    TEST_ASSERT_EQUAL_STRING("°C", MeterText::cardUnit(F::Temperature, "°C"));
    TEST_ASSERT_EQUAL_STRING("", MeterText::cardUnit(F::Unknown, ""));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_dc_ac_quantities_name_their_kind);
    RUN_TEST(test_other_functions_keep_their_unit);
    return UNITY_END();
}
