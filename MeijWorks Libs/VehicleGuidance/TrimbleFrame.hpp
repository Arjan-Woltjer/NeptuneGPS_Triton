/*
  TrimbleFrame - packet framing of a Trimble display's serial output
  Copyright (C) 2011-2026 J.A. Woltjer.
  All rights reserved.

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU Lesser General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#pragma once

#include <Arduino.h>
#include <string.h>

namespace triton
{

// Takes a Trimble display's text packets out of a serial stream, one byte at a
// time. On the wire (recorded 2026-04-23):
//
//   10 BF | 40 14 00 <text> <length> <sum hi> <sum lo> | 10 03
//
// length counts the bytes from 40 to the end of the text; the sum adds up those
// bytes and the length. A 10 (DLE) between the two markers is sent twice, so
// "10 03" is only the end when its 10 is not half of such a pair. The bytes
// after the text can take any value: they are never separators, line ends or
// markers, whatever they look like.
//
// The display sends its NMEA sentences in packets of another kind. Those are
// left to the NMEA reader, which finds the '$' by itself.
class TrimbleFrame {
public:
    // Returns true when c completed a text packet with a good length and
    // checksum. Text() then holds its text until the next call.
    bool Push(uint8_t c) {
        if (escaped) {
            escaped = false;
            if (c == kEnd) {
                const bool good = inPacket && takeText();
                inPacket = false;
                return good;
            }
            if (c != kEscape) {            // 10 <id> opens a packet
                open(c == kPacketId);
                return false;
            }
        } else if (c == kEscape) {
            escaped = true;
            return false;
        } else if (!inPacket && c == kPacketId) {
            open(true);                    // the 10 in front was sent before we listened
            return false;
        }

        if (inPacket) {
            if (count < sizeof(data)) data[count] = c;
            if (count < 255) count++;
            sum += c;
        }
        return false;
    }

    // Writable, so the caller can split it in place.
    char* Text() { return reinterpret_cast<char*>(data) + kHeaderLength; }

    // Forget a half-received packet.
    void Reset() {
        open(false);
        escaped = false;
    }

private:
    static constexpr uint8_t kEscape        = 0x10;
    static constexpr uint8_t kEnd           = 0x03;
    static constexpr uint8_t kPacketId      = 0xBF;
    static constexpr uint8_t kHeaderLength  = 3;   // 40 14 00
    static constexpr uint8_t kTrailerLength = 3;   // length, sum hi, sum lo

    // The longest packet of interest is "ROXTE: " with a value: 25 bytes.
    // Longer ones are counted to their end and dropped.
    uint8_t  data[32] = {};
    uint8_t  count    = 0;
    uint16_t sum      = 0;
    bool     inPacket = false;
    bool     escaped  = false;   // the last byte was a 10, its meaning still open

    void open(bool wanted) {
        inPacket = wanted;
        count    = 0;
        sum      = 0;
    }

    bool takeText() {
        if (count < kHeaderLength + kTrailerLength || count > sizeof(data)) return false;
        if (data[0] != 0x40 || data[1] != 0x14 || data[2] != 0x00) return false;

        const uint8_t  length   = data[count - 3];
        const uint8_t  sumHigh  = data[count - 2];
        const uint8_t  sumLow   = data[count - 1];
        const uint16_t expected = uint16_t(sum - sumHigh - sumLow);
        if (length != count - kTrailerLength || expected != uint16_t((sumHigh << 8) | sumLow)) return false;

        data[count - kTrailerLength] = '\0';
        return true;
    }
};

}  // namespace triton
