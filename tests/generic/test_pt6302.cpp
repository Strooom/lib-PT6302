#include <unity.h>
#include <cstring>
#include <pt6302.hpp>

// ---------------------------------------------------------------------------
// Fake spiWriteBytes : records every message, and which display it was for
// ---------------------------------------------------------------------------

namespace {

struct message {
    uint8_t display;
    uint8_t data[32];
    uint32_t length;
};

constexpr uint32_t maxMessages{64};
message messages[maxMessages];
uint32_t nmbrOfMessages{0};

void record(uint8_t display, const uint8_t* data, uint32_t length) {
    TEST_ASSERT_LESS_THAN_UINT32(maxMessages, nmbrOfMessages);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(sizeof(messages[0].data), length);
    messages[nmbrOfMessages].display = display;
    messages[nmbrOfMessages].length  = length;
    memcpy(messages[nmbrOfMessages].data, data, length);
    nmbrOfMessages++;
}

void fakeSpiWriteBytesA(const uint8_t* data, uint32_t length) { record(0, data, length); }
void fakeSpiWriteBytesB(const uint8_t* data, uint32_t length) { record(1, data, length); }

void clearLog() { nmbrOfMessages = 0; }

// A single command byte
void expectCommand(uint32_t index, uint8_t expected) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    TEST_ASSERT_EQUAL_UINT32(1, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(expected, messages[index].data[0]);
}

// A DCRAM write : command byte with the address, then the characters
void expectDcramWrite(uint32_t index, uint8_t address, const char* characters) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    const uint32_t length = static_cast<uint32_t>(strlen(characters));
    TEST_ASSERT_EQUAL_UINT32(1 + length, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(0x10 | address, messages[index].data[0]);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(reinterpret_cast<const uint8_t*>(characters), &messages[index].data[1], length);
}

constexpr const char* sixteenBlanks{"                "};

}        // namespace

void setUp() { clearLog(); }
void tearDown() {}

// ---------------------------------------------------------------------------
// Encoding, against the datasheet p. 8 .. 15
// ---------------------------------------------------------------------------

void test_opcodes() {
    TEST_ASSERT_EQUAL_HEX8(0x10, static_cast<uint8_t>(pt6302::command::dcram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x20, static_cast<uint8_t>(pt6302::command::cgram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x30, static_cast<uint8_t>(pt6302::command::adram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x40, static_cast<uint8_t>(pt6302::command::general_output_port_set));
    TEST_ASSERT_EQUAL_HEX8(0x50, static_cast<uint8_t>(pt6302::command::display_duty_set));
    TEST_ASSERT_EQUAL_HEX8(0x60, static_cast<uint8_t>(pt6302::command::nmbr_of_digits_set));
    TEST_ASSERT_EQUAL_HEX8(0x70, static_cast<uint8_t>(pt6302::command::all_lights_on_off));
    TEST_ASSERT_EQUAL_HEX8(0x80, static_cast<uint8_t>(pt6302::command::test_mode));
}

void test_dcramDataWriteCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x10, pt6302::dcramDataWriteCommand(0));
    TEST_ASSERT_EQUAL_HEX8(0x15, pt6302::dcramDataWriteCommand(5));
    TEST_ASSERT_EQUAL_HEX8(0x1F, pt6302::dcramDataWriteCommand(15));
    TEST_ASSERT_EQUAL_HEX8(0x10, pt6302::dcramDataWriteCommand(16));        // masked, never changes the opcode
}

void test_generalOutputPortSetCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x40, pt6302::generalOutputPortSetCommand(false, false));
    TEST_ASSERT_EQUAL_HEX8(0x41, pt6302::generalOutputPortSetCommand(true, false));
    TEST_ASSERT_EQUAL_HEX8(0x42, pt6302::generalOutputPortSetCommand(false, true));
    TEST_ASSERT_EQUAL_HEX8(0x43, pt6302::generalOutputPortSetCommand(true, true));
}

void test_displayDutySetCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x50, pt6302::displayDutySetCommand(0));
    TEST_ASSERT_EQUAL_HEX8(0x53, pt6302::displayDutySetCommand(3));
    TEST_ASSERT_EQUAL_HEX8(0x57, pt6302::displayDutySetCommand(7));
    TEST_ASSERT_EQUAL_HEX8(0x50, pt6302::displayDutySetCommand(8));        // masked
}

void test_nmbrOfDigitsSetCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x60, pt6302::nmbrOfDigitsSetCommand(16));
    TEST_ASSERT_EQUAL_HEX8(0x61, pt6302::nmbrOfDigitsSetCommand(9));
    TEST_ASSERT_EQUAL_HEX8(0x62, pt6302::nmbrOfDigitsSetCommand(10));
    TEST_ASSERT_EQUAL_HEX8(0x67, pt6302::nmbrOfDigitsSetCommand(15));
    // Less than 9 : the PT6302 scans 9 grids
    TEST_ASSERT_EQUAL_HEX8(0x61, pt6302::nmbrOfDigitsSetCommand(8));
    TEST_ASSERT_EQUAL_HEX8(0x61, pt6302::nmbrOfDigitsSetCommand(1));
}

void test_allLightsOnOffCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x70, pt6302::allLightsOnOffCommand(pt6302::lights::normal));
    TEST_ASSERT_EQUAL_HEX8(0x71, pt6302::allLightsOnOffCommand(pt6302::lights::allOff));
    TEST_ASSERT_EQUAL_HEX8(0x72, pt6302::allLightsOnOffCommand(pt6302::lights::allOn));
}

void test_characterCode() {
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode(' '));
    TEST_ASSERT_EQUAL_HEX8(0x41, pt6302::characterCode('A'));
    TEST_ASSERT_EQUAL_HEX8(0x7E, pt6302::characterCode('~'));
    // Not printable ASCII : blank
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode('\0'));
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode('\x07'));
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode('\x1F'));
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode('\x7F'));
    TEST_ASSERT_EQUAL_HEX8(0x20, pt6302::characterCode(static_cast<char>(0xE9)));
}

void test_reverseBits() {
    TEST_ASSERT_EQUAL_HEX8(0x00, pt6302::reverseBits(0x00));
    TEST_ASSERT_EQUAL_HEX8(0x80, pt6302::reverseBits(0x01));
    TEST_ASSERT_EQUAL_HEX8(0x08, pt6302::reverseBits(0x10));
    TEST_ASSERT_EQUAL_HEX8(0x0E, pt6302::reverseBits(0x70));
    TEST_ASSERT_EQUAL_HEX8(0xFF, pt6302::reverseBits(0xFF));
}

// ---------------------------------------------------------------------------
// initialise
// ---------------------------------------------------------------------------

void test_initialise_16digits() {
    pt6302 display;
    TEST_ASSERT_TRUE(display.initialise(fakeSpiWriteBytesA, 16));
    TEST_ASSERT_TRUE(display.isInitialised());
    TEST_ASSERT_EQUAL_UINT8(16, display.getNmbrOfDigits());

    TEST_ASSERT_EQUAL_UINT32(5, nmbrOfMessages);
    expectCommand(0, 0x40);                       // general output port : both low
    expectCommand(1, 0x60);                       // 16 digits
    expectCommand(2, 0x57);                       // duty 15/16
    expectDcramWrite(3, 0, sixteenBlanks);        // clear all 16 addresses
    expectCommand(4, 0x70);                       // normal display
}

void test_initialise_8digits() {
    pt6302 display;
    TEST_ASSERT_TRUE(display.initialise(fakeSpiWriteBytesA, 8));
    TEST_ASSERT_EQUAL_UINT8(8, display.getNmbrOfDigits());
    TEST_ASSERT_EQUAL_UINT32(5, nmbrOfMessages);
    expectCommand(1, 0x61);        // the PT6302 scans 9 grids
    expectDcramWrite(3, 0, sixteenBlanks);
}

void test_initialise_invalid() {
    pt6302 display;
    TEST_ASSERT_FALSE(display.initialise(nullptr, 16));
    TEST_ASSERT_FALSE(display.initialise(fakeSpiWriteBytesA, 0));
    TEST_ASSERT_FALSE(display.initialise(fakeSpiWriteBytesA, 17));
    TEST_ASSERT_FALSE(display.isInitialised());
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

void test_notInitialised() {
    pt6302 display;
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(16));
    TEST_ASSERT_FALSE(display.setDutyCycle(3));
    TEST_ASSERT_FALSE(display.setGeneralOutputPort(true, true));
    TEST_ASSERT_FALSE(display.setLights(pt6302::lights::allOn));
    TEST_ASSERT_FALSE(display.showString(0, "A", 1));
    TEST_ASSERT_FALSE(display.showString(0, "A"));
    TEST_ASSERT_FALSE(display.clear());
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

void test_setNmbrOfDigits() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setNmbrOfDigits(12));
    TEST_ASSERT_EQUAL_UINT8(12, display.getNmbrOfDigits());
    TEST_ASSERT_EQUAL_UINT32(2, nmbrOfMessages);
    expectCommand(0, 0x64);
    expectDcramWrite(1, 12, "    ");        // the digits no longer used

    clearLog();
    TEST_ASSERT_TRUE(display.setNmbrOfDigits(16));
    TEST_ASSERT_EQUAL_UINT32(1, nmbrOfMessages);        // nothing to blank
    expectCommand(0, 0x60);

    clearLog();
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(0));
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(17));
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
    TEST_ASSERT_EQUAL_UINT8(16, display.getNmbrOfDigits());
}

void test_setDutyCycle() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setDutyCycle(0));
    TEST_ASSERT_TRUE(display.setDutyCycle(7));
    TEST_ASSERT_FALSE(display.setDutyCycle(8));
    TEST_ASSERT_EQUAL_UINT32(2, nmbrOfMessages);
    expectCommand(0, 0x50);
    expectCommand(1, 0x57);
}

void test_setGeneralOutputPort() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setGeneralOutputPort(true, false));
    TEST_ASSERT_TRUE(display.setGeneralOutputPort(false, true));
    expectCommand(0, 0x41);
    expectCommand(1, 0x42);
}

void test_setLights() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setLights(pt6302::lights::allOn));
    TEST_ASSERT_TRUE(display.setLights(pt6302::lights::allOff));
    TEST_ASSERT_TRUE(display.setLights(pt6302::lights::normal));
    expectCommand(0, 0x72);
    expectCommand(1, 0x71);
    expectCommand(2, 0x70);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

void test_showString() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.showString(0, "HELLO", 5));
    TEST_ASSERT_TRUE(display.showString(3, "Hi"));
    TEST_ASSERT_TRUE(display.showString(0, "0123456789ABCDEF"));
    TEST_ASSERT_EQUAL_UINT32(3, nmbrOfMessages);
    expectDcramWrite(0, 0, "HELLO");
    expectDcramWrite(1, 3, "Hi");
    expectDcramWrite(2, 0, "0123456789ABCDEF");
}

void test_showString_notPrintable() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.showString(0, "A\tB\x01", 4));
    expectDcramWrite(0, 0, "A B ");
}

void test_showString_cutOff() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_FALSE(display.showString(0, "0123456789"));        // shows what fits
    TEST_ASSERT_FALSE(display.showString(6, "ABC", 3));
    TEST_ASSERT_FALSE(display.showString(0, "a text much longer than sixteen characters"));
    TEST_ASSERT_TRUE(display.showString(0, "01234567"));        // exactly fits
    TEST_ASSERT_EQUAL_UINT32(4, nmbrOfMessages);
    expectDcramWrite(0, 0, "01234567");
    expectDcramWrite(1, 6, "AB");
    expectDcramWrite(2, 0, "a text m");
    expectDcramWrite(3, 0, "01234567");
}

void test_showString_invalid() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_FALSE(display.showString(0, nullptr, 3));
    TEST_ASSERT_FALSE(display.showString(0, nullptr));
    TEST_ASSERT_FALSE(display.showString(8, "A"));        // past the last digit
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);

    TEST_ASSERT_TRUE(display.showString(2, "", 0));        // nothing to show
    TEST_ASSERT_TRUE(display.showString(2, ""));
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

void test_showString_rightToLeft() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 8, pt6302::bitOrder::lsbFirst, pt6302::digitOrder::rightToLeft);
    clearLog();

    // Left to right on the display "ABC....." = GR8, GR7, GR6 : the last character goes to the lowest address
    TEST_ASSERT_TRUE(display.showString(0, "ABC"));
    expectDcramWrite(0, 5, "CBA");
    TEST_ASSERT_TRUE(display.showString(5, "XYZ"));
    expectDcramWrite(1, 0, "ZYX");
    TEST_ASSERT_FALSE(display.showString(6, "123"));
    expectDcramWrite(2, 0, "21");
}

void test_clear() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_TRUE(display.clear());
    TEST_ASSERT_EQUAL_UINT32(1, nmbrOfMessages);
    expectDcramWrite(0, 0, sixteenBlanks);        // also the addresses beyond the 8 digits
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void test_msbFirst() {
    pt6302 display;
    display.initialise(fakeSpiWriteBytesA, 16, pt6302::bitOrder::msbFirst);
    TEST_ASSERT_EQUAL_UINT32(5, nmbrOfMessages);
    expectCommand(0, 0x02);        // 0x40 reversed
    expectCommand(1, 0x06);        // 0x60 reversed
    expectCommand(2, 0xEA);        // 0x57 reversed
    expectCommand(4, 0x0E);        // 0x70 reversed

    clearLog();
    display.showString(1, "A");        // 0x11 0x41
    TEST_ASSERT_EQUAL_UINT32(2, messages[0].length);
    TEST_ASSERT_EQUAL_HEX8(0x88, messages[0].data[0]);
    TEST_ASSERT_EQUAL_HEX8(0x82, messages[0].data[1]);
}

void test_twoDisplays() {
    pt6302 displayA;
    pt6302 displayB;
    displayA.initialise(fakeSpiWriteBytesA, 16);
    displayB.initialise(fakeSpiWriteBytesB, 8);
    clearLog();

    displayA.showString(0, "AAAAAAAAAAAAAAAA");
    displayB.showString(0, "BBBBBBBBBBBB");        // cut off at 8, displayA is not affected
    displayA.setDutyCycle(2);
    TEST_ASSERT_EQUAL_UINT32(3, nmbrOfMessages);
    TEST_ASSERT_EQUAL_UINT8(0, messages[0].display);
    TEST_ASSERT_EQUAL_UINT8(1, messages[1].display);
    TEST_ASSERT_EQUAL_UINT8(0, messages[2].display);
    expectDcramWrite(0, 0, "AAAAAAAAAAAAAAAA");
    expectDcramWrite(1, 0, "BBBBBBBB");
    expectCommand(2, 0x52);
    TEST_ASSERT_EQUAL_UINT8(16, displayA.getNmbrOfDigits());
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_opcodes);
    RUN_TEST(test_dcramDataWriteCommand);
    RUN_TEST(test_generalOutputPortSetCommand);
    RUN_TEST(test_displayDutySetCommand);
    RUN_TEST(test_nmbrOfDigitsSetCommand);
    RUN_TEST(test_allLightsOnOffCommand);
    RUN_TEST(test_characterCode);
    RUN_TEST(test_reverseBits);
    RUN_TEST(test_initialise_16digits);
    RUN_TEST(test_initialise_8digits);
    RUN_TEST(test_initialise_invalid);
    RUN_TEST(test_notInitialised);
    RUN_TEST(test_setNmbrOfDigits);
    RUN_TEST(test_setDutyCycle);
    RUN_TEST(test_setGeneralOutputPort);
    RUN_TEST(test_setLights);
    RUN_TEST(test_showString);
    RUN_TEST(test_showString_notPrintable);
    RUN_TEST(test_showString_cutOff);
    RUN_TEST(test_showString_invalid);
    RUN_TEST(test_showString_rightToLeft);
    RUN_TEST(test_clear);
    RUN_TEST(test_msbFirst);
    RUN_TEST(test_twoDisplays);
    return UNITY_END();
}
