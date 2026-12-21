// ###########################################################
// ### Author : Pascal Roobrouck aka. Strooom              ###
// ### License CC BY-NC-SA 4.0                             ###
// ###########################################################

#pragma once
#include <cstdint>

// Driver for a VFD display with a Princeton PT6302 controller. Platform independent : it never touches hardware, it
// sends every message through the spiWriteBytes function the application gives it at initialise. See pt6302.md.
// One object per display.

class pt6302 {
  public:
    // Sends one complete message to the display : CSB low, the bytes LSB first in SPI mode 3 at <= 1 MHz with >= 8 µs
    // between two bytes, >= 16 µs after the last byte, CSB high. See pt6302.md for the full contract.
    using spiWriteBytesFunction = void (*)(const uint8_t* data, uint32_t length);

    enum class bitOrder : uint8_t {
        lsbFirst,        // the SPI sends LSB first, as the PT6302 expects
        msbFirst         // the SPI can only send MSB first : the driver reverses the bits of every byte
    };

    enum class digitOrder : uint8_t {
        leftToRight,        // grid GR1 is the leftmost digit
        rightToLeft         // grid GR1 is the rightmost digit
    };

    enum class lights : uint8_t {
        normal,        // show the contents of the RAM
        allOff,        // all segments off
        allOn          // all segments on, to test the display
    };

    static constexpr uint8_t maxNmbrOfDigits{16};
    static constexpr uint8_t maxDutyCycle{7};        // 0..7 = 8/16..15/16

    bool initialise(spiWriteBytesFunction spiWriteBytes, uint8_t nmbrOfDigits, bitOrder theBitOrder = bitOrder::lsbFirst, digitOrder theDigitOrder = digitOrder::leftToRight);
    bool isInitialised() const { return spiWriteBytes != nullptr; }
    uint8_t getNmbrOfDigits() const { return nmbrOfDigits; }

    bool setNmbrOfDigits(uint8_t newNmbrOfDigits);        // 1..16
    bool setDutyCycle(uint8_t dutyCycle);                 // 0..7 = 8/16..15/16, the brightness
    bool setGeneralOutputPort(bool p1, bool p2);
    bool setLights(lights mode);

    bool showString(uint8_t position, const char* text, uint8_t length);        // position 0 = leftmost digit
    bool showString(uint8_t position, const char* text);                        // null terminated text
    bool clear();

#ifndef unitTesting
  private:
#endif
    // Opcodes : the upper nibble (B7..B4) of the first byte of a message, datasheet p. 8
    enum class command : uint8_t { dcram_data_write = 0x10, cgram_data_write = 0x20, adram_data_write = 0x30, general_output_port_set = 0x40, display_duty_set = 0x50, nmbr_of_digits_set = 0x60, all_lights_on_off = 0x70, test_mode = 0x80 };

    // The parameter in the lower nibble of the first byte
    static constexpr uint8_t dcramAddressMask{0x0F};
    static constexpr uint8_t cgramAddressMask{0x07};
    static constexpr uint8_t adramAddressMask{0x0F};
    static constexpr uint8_t generalOutputPortMask{0x03};
    static constexpr uint8_t displayDutyMask{0x07};
    static constexpr uint8_t nmbrOfDigitsMask{0x07};
    static constexpr uint8_t allLightsMask{0x03};

    static constexpr uint8_t minScannedDigits{9};                           // the PT6302 scans at least GR1..GR9
    static constexpr uint32_t maxMessageLength{1 + maxNmbrOfDigits};        // DCRAM write : command + 16 characters
    static constexpr uint8_t blankCharacter{0x20};

    // Encoding : pure functions, no hardware
    static uint8_t dcramDataWriteCommand(uint8_t address);
    static uint8_t generalOutputPortSetCommand(bool p1, bool p2);
    static uint8_t displayDutySetCommand(uint8_t dutyCycle);
    static uint8_t nmbrOfDigitsSetCommand(uint8_t nmbrOfDigits);
    static uint8_t allLightsOnOffCommand(lights mode);
    static uint8_t characterCode(char character);
    static uint8_t reverseBits(uint8_t data);

    void sendCommand(uint8_t commandByte);
    void sendMessage(uint8_t* message, uint32_t length);
    void blank(uint8_t firstAddress);

    spiWriteBytesFunction spiWriteBytes{nullptr};
    uint8_t nmbrOfDigits{0};
    bitOrder theBitOrder{bitOrder::lsbFirst};
    digitOrder theDigitOrder{digitOrder::leftToRight};
};
