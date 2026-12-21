// ###########################################################
// ### Author : Pascal Roobrouck aka. Strooom              ###
// ### License CC BY-NC-SA 4.0                             ###
// ###########################################################

#include "pt6302.hpp"

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

// The PT6302 is reset by its own RC at power on, never by the MCU : so every register is set here, and the DCRAM,
// whose contents are undefined after reset, is cleared. Order from the datasheet p. 6.
bool pt6302::initialise(spiWriteBytesFunction newSpiWriteBytes, uint8_t newNmbrOfDigits, bitOrder newBitOrder, digitOrder newDigitOrder) {
    if ((newSpiWriteBytes == nullptr) || (newNmbrOfDigits == 0) || (newNmbrOfDigits > maxNmbrOfDigits)) {
        return false;
    }
    spiWriteBytes = newSpiWriteBytes;
    nmbrOfDigits  = newNmbrOfDigits;
    theBitOrder   = newBitOrder;
    theDigitOrder = newDigitOrder;

    sendCommand(generalOutputPortSetCommand(false, false));
    sendCommand(nmbrOfDigitsSetCommand(nmbrOfDigits));
    sendCommand(displayDutySetCommand(maxDutyCycle));
    blank(0);
    sendCommand(allLightsOnOffCommand(lights::normal));
    return true;
}

// The digits that are no longer used are blanked : when the PT6302 scans more grids than the display has digits (less
// than 9 digits), the extra grids must show nothing.
bool pt6302::setNmbrOfDigits(uint8_t newNmbrOfDigits) {
    if (!isInitialised() || (newNmbrOfDigits == 0) || (newNmbrOfDigits > maxNmbrOfDigits)) {
        return false;
    }
    nmbrOfDigits = newNmbrOfDigits;
    sendCommand(nmbrOfDigitsSetCommand(nmbrOfDigits));
    blank(nmbrOfDigits);
    return true;
}

bool pt6302::setDutyCycle(uint8_t dutyCycle) {
    if (!isInitialised() || (dutyCycle > maxDutyCycle)) {
        return false;
    }
    sendCommand(displayDutySetCommand(dutyCycle));
    return true;
}

bool pt6302::setGeneralOutputPort(bool p1, bool p2) {
    if (!isInitialised()) {
        return false;
    }
    sendCommand(generalOutputPortSetCommand(p1, p2));
    return true;
}

bool pt6302::setLights(lights mode) {
    if (!isInitialised()) {
        return false;
    }
    sendCommand(allLightsOnOffCommand(mode));
    return true;
}

// One DCRAM write message : the start address, then the characters, the PT6302 increments the address itself.
// Text that does not fit is cut off : the part that fits is shown and the result is false.
bool pt6302::showString(uint8_t position, const char* text, uint8_t length) {
    if (!isInitialised() || (text == nullptr) || (position >= nmbrOfDigits)) {
        return false;
    }
    const uint8_t available = nmbrOfDigits - position;
    const bool fits         = (length <= available);
    if (!fits) {
        length = available;
    }
    if (length == 0) {
        return true;
    }

    uint8_t message[maxMessageLength];
    if (theDigitOrder == digitOrder::leftToRight) {
        message[0] = dcramDataWriteCommand(position);
        for (uint8_t index = 0; index < length; index++) {
            message[1 + index] = characterCode(text[index]);
        }
    } else {
        // GR1 is the rightmost digit : the last character goes to the lowest address
        message[0] = dcramDataWriteCommand(static_cast<uint8_t>(nmbrOfDigits - position - length));
        for (uint8_t index = 0; index < length; index++) {
            message[1 + index] = characterCode(text[length - 1 - index]);
        }
    }
    sendMessage(message, 1U + length);
    return fits;
}

bool pt6302::showString(uint8_t position, const char* text) {
    if (text == nullptr) {
        return false;
    }
    // Counting stops after maxNmbrOfDigits + 1 characters : enough to know whether the text fits
    uint8_t length{0};
    while ((length <= maxNmbrOfDigits) && (text[length] != '\0')) {
        length++;
    }
    return showString(position, text, length);
}

// All 16 DCRAM addresses, also those beyond nmbrOfDigits
bool pt6302::clear() {
    if (!isInitialised()) {
        return false;
    }
    blank(0);
    return true;
}

// ---------------------------------------------------------------------------
// Encoding, datasheet p. 8 .. 15
// ---------------------------------------------------------------------------

uint8_t pt6302::dcramDataWriteCommand(uint8_t address) { return static_cast<uint8_t>(command::dcram_data_write) | (address & dcramAddressMask); }

uint8_t pt6302::generalOutputPortSetCommand(bool p1, bool p2) {
    const uint8_t ports = (p1 ? 0x01U : 0x00U) | (p2 ? 0x02U : 0x00U);
    return static_cast<uint8_t>(command::general_output_port_set) | (ports & generalOutputPortMask);
}

uint8_t pt6302::displayDutySetCommand(uint8_t dutyCycle) { return static_cast<uint8_t>(command::display_duty_set) | (dutyCycle & displayDutyMask); }

// 0 = GR1..GR16, 1..7 = GR1..GR9 .. GR1..GR15. Less than 9 digits : the PT6302 scans 9 grids.
uint8_t pt6302::nmbrOfDigitsSetCommand(uint8_t nmbrOfDigits) {
    uint8_t setting{0};
    if (nmbrOfDigits < maxNmbrOfDigits) {
        const uint8_t scannedDigits = (nmbrOfDigits < minScannedDigits) ? minScannedDigits : nmbrOfDigits;
        setting                     = scannedDigits - (minScannedDigits - 1);
    }
    return static_cast<uint8_t>(command::nmbr_of_digits_set) | (setting & nmbrOfDigitsMask);
}

// L (bit 0) = all outputs low, H (bit 1) = all outputs high, both 0 = normal display
uint8_t pt6302::allLightsOnOffCommand(lights mode) {
    uint8_t setting{0x00};
    switch (mode) {
        case lights::allOff:
            setting = 0x01;
            break;
        case lights::allOn:
            setting = 0x02;
            break;
        case lights::normal:
            setting = 0x00;
            break;
    }
    return static_cast<uint8_t>(command::all_lights_on_off) | (setting & allLightsMask);
}

// The printable ASCII characters are the same in the character ROM. Anything else is shown as a blank, so it never
// selects one of the (undefined) CGRAM characters 0x00..0x07.
uint8_t pt6302::characterCode(char character) {
    const uint8_t code = static_cast<uint8_t>(character);
    if ((code < 0x20) || (code > 0x7E)) {
        return blankCharacter;
    }
    return code;
}

uint8_t pt6302::reverseBits(uint8_t data) {
    uint8_t result{0};
    for (uint8_t bit = 0; bit < 8; bit++) {
        result = static_cast<uint8_t>(result << 1) | (data & 0x01U);
        data >>= 1;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void pt6302::sendCommand(uint8_t commandByte) { sendMessage(&commandByte, 1); }

void pt6302::sendMessage(uint8_t* message, uint32_t length) {
    if (theBitOrder == bitOrder::msbFirst) {
        for (uint32_t index = 0; index < length; index++) {
            message[index] = reverseBits(message[index]);
        }
    }
    spiWriteBytes(message, length);
}

// DCRAM addresses firstAddress..15
void pt6302::blank(uint8_t firstAddress) {
    if (firstAddress >= maxNmbrOfDigits) {
        return;
    }
    uint8_t message[maxMessageLength];
    message[0]           = dcramDataWriteCommand(firstAddress);
    const uint8_t length = maxNmbrOfDigits - firstAddress;
    for (uint8_t index = 0; index < length; index++) {
        message[1 + index] = blankCharacter;
    }
    sendMessage(message, 1U + length);
}
