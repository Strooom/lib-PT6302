# PT6302 VFD driver : development plan

Goal of the first version : show plain text on a VFD display driven by a Princeton PT6302, from any MCU (STM32, ESP32, ...).
Custom characters (CGRAM) are not needed yet.

Reference : [PT6302.PDF](PT6302.PDF), datasheet V2.1, August 2010.

## 1. Relevant facts from the datasheet

### Serial interface (p. 7, p. 18)

- 8-bit transfers, **LSB first**. DIN is sampled on the rising edge of CLKB, CLKB idles high : SPI mode 3.
- CLKB at most 1 MHz (cycle time >= 1 µs, pulse width >= 300 ns).
- One message = CSB low, a command byte, 0 or more data bytes, CSB high.
- Timing that the application's `spiWriteBytes` has to respect (see section 2) :

| Symbol | Meaning                                            | Min    |
| ------ | -------------------------------------------------- | ------ |
| tCSS   | CSB low to first CLKB edge                         | 300 ns |
| tDOFF  | pause between two bytes of a message               | 8 µs   |
| tCSH   | last CLKB edge to CSB high                         | 16 µs  |
| tCSW   | CSB high time between two messages                 | 300 ns |

  Exception : the 2nd to 6th byte of a CGRAM write may be 300 ns apart. Not used in this version.
- The PT6302 has no data output : nothing can be read back, so the driver cannot detect a missing or faulty display.

### Commands (p. 8)

Bit layout of the first byte, as in the datasheet (B0 = LSB, sent first) :

| Command                  | B0 | B1 | B2 | B3 | B4 | B5 | B6 | B7 | Data bytes                       |
| ------------------------ | -- | -- | -- | -- | -- | -- | -- | -- | -------------------------------- |
| DCRAM data write         | X0 | X1 | X2 | X3 | 1  | 0  | 0  | 0  | 1 character code per digit       |
| CGRAM data write         | X0 | X1 | X2 | *  | 0  | 1  | 0  | 0  | 5 column bytes per character     |
| ADRAM data write         | X0 | X1 | X2 | X3 | 1  | 1  | 0  | 0  | 1 byte per digit (C0, C1)        |
| General output port set  | P1 | P2 | *  | *  | 0  | 0  | 1  | 0  | -                                |
| Display duty set         | D0 | D1 | D2 | *  | 1  | 0  | 1  | 0  | -                                |
| Number of digits set     | K0 | K1 | K2 | *  | 0  | 1  | 1  | 0  | -                                |
| All lights on / off      | L  | H  | *  | *  | 1  | 1  | 1  | 0  | -                                |
| Test mode (not for use)  | 0  | 0  | 0  | *  | 0  | 0  | 0  | 1  | -                                |

The upper nibble (B7..B4) selects the command, the lower nibble carries its parameter. As byte values :

| Command                  | Opcode (B7..B4) | Parameter (B3..B0)      | Parameter mask |
| ------------------------ | --------------- | ----------------------- | -------------- |
| DCRAM data write         | `0x10`          | address 0..15           | `0x0F`         |
| CGRAM data write         | `0x20`          | address 0..7            | `0x07`         |
| ADRAM data write         | `0x30`          | address 0..15           | `0x0F`         |
| General output port set  | `0x40`          | P1 = bit 0, P2 = bit 1  | `0x03`         |
| Display duty set         | `0x50`          | 0..7                    | `0x07`         |
| Number of digits set     | `0x60`          | 0..7                    | `0x07`         |
| All lights on / off      | `0x70`          | L = bit 0, H = bit 1    | `0x03`         |
| Test mode                | `0x80`          | -                       | -              |

The datasheet's software flowchart (p. 15) confirms two of them : "display light active mode 0111XX00B" = `0x70`,
"test mode off 1000X000B" = `0x80`.

Parameters :

- **DCRAM address** 0..15 = grid GR1..GR16 (p. 9). After each data byte the address increments by itself, and wraps from
  15 to 0.
- **Display duty** (p. 14) : 0..7 = 8/16 .. 15/16. This is the brightness setting.
- **Number of digits** (p. 14) : 0 = GR1..GR16, 1..7 = GR1..GR9 .. GR1..GR15. **The minimum is 9 digits.**
- **All lights** (p. 15) : L = 1 forces all SG and AD outputs low, H = 1 forces them high (H wins). L = H = 0 is normal
  display mode.

The `command` enum in [pt6302.hpp](../src/pt6302.hpp) has the right names but the values 0..6. They become the opcodes
above.

### Reset and start-up (p. 5, p. 6)

- The displays at hand have **no RSTB pin** on their connector : the PT6302 is reset by its own RC (2.2 kΩ, 1 µF) at
  power on, and the MCU cannot reset it.
- State after reset : all RAM addresses 0, **RAM contents undefined**, ports low, 16 digits, duty 8/16,
  **all lights OFF**.
- Because the MCU cannot trigger a reset, the driver must not rely on that state : at `initialise` it sets every
  register explicitly and clears all 16 DCRAM addresses. Then a restart of the MCU alone (display stays powered) also
  gives a known state.
- Start-up order from the datasheet : general output port, number of digits, display duty, write the RAM, then leave
  "all lights off" (`0x70`).
- The RC reset releases about 1.5 ms after power on (0.7 · RC). The driver has no delay function, so the application
  waits at least 20 ms after power on before it calls `initialise`. To verify on the hardware.

### Character set (p. 20 .. 25)

- The character ROM depends on the chip variant (-001, -002, -003, -005, -006, -007). The variant cannot be read out.
- Assumption : **-007**, to be confirmed by experiment (see step 7).
- -007 font : `0x00..0x07` = the 8 CGRAM characters, `0x08..0x1F` blank, `0x20..0x7F` follows ASCII, `0x80..0xBF`
  accented letters and symbols.
- For plain text the driver sends `0x20..0x7E` unchanged. Other bytes are replaced by a space, so a control character
  never selects an (undefined) CGRAM character.

## 2. Hardware abstraction

The driver never touches hardware and knows no timing. At `initialise` the application gives it one function :

```cpp
using spiWriteBytesFunction = void (*)(const uint8_t* data, uint32_t length);
```

It sends one complete message to one display :

1. CSB low, wait >= 300 ns (tCSS)
2. send the `length` bytes, LSB first, SPI mode 3, <= 1 MHz, with >= 8 µs between two bytes (tDOFF)
3. wait >= 16 µs after the last byte (tCSH), CSB high
4. leave CSB high >= 300 ns before the next message (tCSW)

`length` is at least 1 and at most 17 (DCRAM write : command byte + 16 characters). A single command byte is a message
of length 1.

- All timing, the chip select and the SPI bit order are the application's responsibility. The library cannot check
  them : the unit tests on the host only see the bytes. A logic analyser check on each new platform is part of the
  bring-up (step 7).
- Several displays : each display object gets its own `spiWriteBytes`, which drives the CSB of that display.
- MCU without LSB-first SPI : an option `bitOrder::msbFirst` at `initialise` makes the driver reverse the bits of each
  byte in software before it calls `spiWriteBytes`.
- The driver builds each message in a small buffer of its own (17 bytes) and makes one call per message.

On the host the unit tests replace `spiWriteBytes` by a fake that records every message.

## 3. Class and API

An instance class : one object per display. Nothing is static, except the pure encode functions of step 2.

```cpp
class pt6302 {
  public:
    bool initialise(spiWriteBytesFunction spiWriteBytes, uint8_t nmbrOfDigits,
                    bitOrder order = bitOrder::lsbFirst);

    bool setNmbrOfDigits(uint8_t nmbrOfDigits);         // 1..16, see below
    bool setDutyCycle(uint8_t dutyCycle);               // 0..7 = 8/16..15/16
    void setGeneralOutputPort(bool p1, bool p2);
    void setLights(lights mode);                        // normal, allOff, allOn

    bool showString(uint8_t position, const char* text, uint8_t length);
    bool showString(uint8_t position, const char* text); // null terminated
    void clear();                                       // all digits blank

  private:
    // spiWriteBytes, nmbrOfDigits, bitOrder
};
```

- `bool` results only report invalid arguments : a null function, a value out of range, a null `text`, a `position`
  past the last digit. Text that runs past the last digit is cut off and the call returns `false`; the part that fits
  is shown.
- A call before `initialise` does nothing and returns `false`.
- **Displays with fewer than 9 digits** (the 8 digit display) : the PT6302 cannot scan fewer than 9 grids. The driver
  then sets 9 digits and keeps GR9 blank. The duty per grid is 1/9 instead of 1/8, so slightly less bright. The
  driver remembers the real number of digits (8) to cut off text.
- `showString` is one message : the DCRAM write command with `position` as address, followed by the characters. The
  chip increments the address itself.
- Position 0 = GR1. Whether GR1 is the left or the right digit depends on the display board. If it is the right one, an
  option `digitOrder::rightToLeft` makes the driver send the text reversed. To check in step 7.

## 4. Code organisation

Header with the declarations ([pt6302.hpp](../src/pt6302.hpp)) and a `.cpp` with the implementation
([pt6302.cpp](../src/pt6302.cpp)) : the header then reads as the API, without the implementation details in between.
The library becomes `STATIC` in [CMakeLists.txt](../CMakeLists.txt), as its comment describes.

## 5. Steps

1. **Skeleton** : header guards, `<cstdint>`, the `command` enum with the opcodes of section 1, the masks, the
   `lights`, `bitOrder` and `digitOrder` enums, CMake to `STATIC`.
2. **Encoding** : pure functions that build each command byte from its parameters, and the bit reversal for
   `msbFirst`. No hardware, easy to test.
3. **Transport** : one private function that takes a message, reverses the bits if `msbFirst`, and calls
   `spiWriteBytes` once.
4. **API** : `initialise` (port, digits, duty, clear all 16 addresses, lights normal), then the other
   functions of section 3.
5. **Unit tests**, in `tests/generic/test_pt6302.cpp`, with a fake `spiWriteBytes` that logs every message in order :
   - each command byte and its parameter range, including the out of range values
   - the start-up sequence, byte by byte
   - one call per message, with the right length
   - `msbFirst` : every byte reversed
   - `showString` : position, cut off, null pointer, characters outside `0x20..0x7E`, `rightToLeft`
   - 8 and 16 digit displays : digits register 9 and 0, and the cut off at 8 and 16
   - two objects with their own `spiWriteBytes` do not interfere
   - a call before `initialise`

   The template's [test.sh](../scripts/test.sh) requires at least 90 % line coverage.
6. **Documentation** : [pt6302.md](../src/pt6302.md) with the API, the contract of `spiWriteBytes` (section 2),
   the 20 ms wait after power on, and examples of `spiWriteBytes` for STM32 HAL and ESP-IDF. The examples are documentation only, not part of the library.
7. **Bring-up on hardware**, with the 8 and the 16 digit display :
   - check the timing of `spiWriteBytes` with a logic analyser : tCSS, tDOFF, tCSH, tCSW, bit order
   - show `"0123456789ABCDEF"` : gives the digit order (left to right or right to left)
   - show all codes `0x20..0xFF` page by page and compare with the font tables on p. 20 .. 25 : gives the chip variant
   - check that the 20 ms power-on wait is enough

## 6. Not in this version

- Custom characters (CGRAM).
- The 2 symbol outputs per digit (ADRAM).
- Scrolling, blinking.
- Character mapping per chip variant, beyond plain ASCII.

The API leaves room to add these later.
