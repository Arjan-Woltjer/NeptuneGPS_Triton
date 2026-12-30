/*
  test_SerialGuidanceChannel - Tests for the shared SerialGuidanceChannel and
  GuidanceSource (MeijWorks Libs/VehicleGuidance), fed through a fake UART.
  Sentences match test/native/tests/known_good_sentences.txt.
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
#include <AUnit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SerialGuidanceChannel.hpp"

using namespace aunit;
using namespace triton;

namespace
{

// A HardwareSerial whose receive side is a byte queue the test fills.
class FakeGpsSerial : public HardwareSerial {
public:
    void Feed(const char* s) { Feed((const uint8_t*)s, strlen(s)); }
    void Feed(const uint8_t* bytes, size_t n) {
        for (size_t i = 0; i < n && len < sizeof(buf); i++) buf[len++] = bytes[i];
    }
    int available() override { return int(len - pos); }
    int read() override      { return pos < len ? buf[pos++] : -1; }

private:
    uint8_t buf[512] = {};
    size_t  len = 0;
    size_t  pos = 0;
};

// A debug Stream that records what was written to it instead of printing.
class CaptureStream : public Stream {
public:
    size_t write(uint8_t c) override {
        if (len < sizeof(text) - 1) text[len++] = (char)c;
        text[len] = '\0';
        return 1;
    }
    char   text[512] = {};
    size_t len = 0;
};

bool near(float a, float b, float eps = 1e-4f) {
    float d = a - b;
    return d > -eps && d < eps;
}

const char* kGga = "$GPGGA,151503.00,5326.480207,N,00645.193203,E,2,09,1.0,44.05,M,0.00,M,,*67\r\n";
const char* kVtg = "$GPVTG,213.4,T,,M,002.91,N,005.39,K*61\r\n";
const char* kCanPos = "$0CFEF31C,00072A9C80652680*52\r\n";

// Cross-track error packets as a Trimble display sent them (recorded 2026-04-23,
// tractor standing 1.02 m beside its line). TrimbleFrame.hpp has the format.
// The text is 13 characters long, so the length byte is 16 -- the DLE value,
// sent twice -- and the checksum's high byte is 3, the ETX value.
const uint8_t kTrimbleRecorded[] = { 0x10, 0xBF, '@', 0x14, 0x00, 'R', 'O', 'X', 'T', 'E', ':', ' ', '1', '.', '0', '1', '8', '8',
                                     0x10, 0x10, 0x03, 0x80, 0x10, 0x03 };

// A Trimble display packet with this text, framed as the display frames it.
struct TrimblePacket {
    uint8_t bytes[80];
    size_t  len = 0;
    uint8_t checksumLow = 0;

    explicit TrimblePacket(const char* text, int lengthError = 0, int checksumError = 0) {
        bytes[len++] = 0x10;
        bytes[len++] = 0xBF;
        Data('@');
        Data(0x14);
        Data(0x00);
        while (*text) Data(uint8_t(*text++));
        Data(uint8_t(count + lengthError));
        const uint16_t checksum = uint16_t(sum + checksumError);
        checksumLow = uint8_t(checksum & 0xFF);
        Data(uint8_t(checksum >> 8));
        Data(checksumLow);
        bytes[len++] = 0x10;
        bytes[len++] = 0x03;
    }

private:
    uint8_t  count = 0;
    uint16_t sum = 0;
    void Data(uint8_t c) {
        bytes[len++] = c;
        if (c == 0x10) bytes[len++] = c;
        count++;
        sum = uint16_t(sum + c);
    }
};

}  // namespace

// ---------------------------------------------------------------------------
// GuidanceSource -- the one calibratable value, and the default state
// ---------------------------------------------------------------------------

test(GuidanceSource, rtk_quality_accepts_4_and_2_only) {
    GuidanceSource g;
    assertEqual((int)g.GetRtkQuality(), 4);
    g.SetRtkQuality(2);
    assertEqual((int)g.GetRtkQuality(), 2);
    g.SetRtkQuality(3);   // neither RTK fixed nor DGPS -> falls back to 4
    assertEqual((int)g.GetRtkQuality(), 4);
    g.SetRtkQuality(0);
    assertEqual((int)g.GetRtkQuality(), 4);
}

test(GuidanceSource, is_rtk_quality_compares_against_calibrated_value) {
    GuidanceSource g;
    g.SetQuality(4);
    assertTrue(g.IsRtkQuality());
    g.SetRtkQuality(2);
    assertFalse(g.IsRtkQuality());
    g.SetQuality(2);
    assertTrue(g.IsRtkQuality());
}

// ---------------------------------------------------------------------------
// SerialGuidanceChannel -- whole sentences through the character loop
// ---------------------------------------------------------------------------

test(SerialGuidanceChannel, gga_and_vtg_commit_to_source) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed(kGga);
    assertTrue(ch.Update());
    assertTrue(near(g.GetLatitude(), 53.4413f));
    assertTrue(near(g.GetLongitude(), 6.7532f));
    assertEqual((int)g.GetQuality(), 2);
    assertTrue(near(g.GetAltitude(), 44.05f));

    serial.Feed(kVtg);
    assertTrue(ch.Update());
    assertTrue(near(g.GetCourse(), 213.4f));
    assertTrue(near(g.GetSpeed(), 2.91f));
}

test(SerialGuidanceChannel, sentence_split_across_two_updates) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPVTG,213.4,T,,M,00");
    assertFalse(ch.Update());
    assertTrue(near(g.GetSpeed(), 0.0f));

    serial.Feed("2.91,N,005.39,K*61\r\n");
    assertTrue(ch.Update());
    assertTrue(near(g.GetSpeed(), 2.91f));
}

test(SerialGuidanceChannel, bad_nmea_checksum_is_not_committed) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPVTG,213.4,T,,M,002.91,N,005.39,K*62\r\n");   // should be *61
    assertFalse(ch.Update());
    assertTrue(near(g.GetSpeed(), 0.0f));
    assertEqual(g.GetVtgTimestamp(), (unsigned long)0);
}

// The checksum digits must be hex: ';' to '?' follow '9' in ASCII, so read
// as digits they are worth 11 to 15, the same as 'B' to 'F', and a corrupted
// "*6C" arriving as "*6<" would still verify.
test(SerialGuidanceChannel, non_hex_nmea_checksum_is_not_committed) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPVTG,213.0,T,,M,002.98,N,005.39,K*6<\r\n");   // really *6C
    assertFalse(ch.Update());
    assertTrue(near(g.GetSpeed(), 0.0f));
    assertEqual(g.GetVtgTimestamp(), (unsigned long)0);

    serial.Feed("$GPVTG,213.0,T,,M,002.98,N,005.39,K*6C\r\n");
    assertTrue(ch.Update());
    assertTrue(near(g.GetSpeed(), 2.98f));
}

test(SerialGuidanceChannel, can_over_serial_position) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed(kCanPos);
    assertTrue(ch.Update());
    assertTrue(near(g.GetLatitude(), 52.0f, 1e-5f));
    assertTrue(near(g.GetLongitude(), 5.0f, 1e-5f));
}

test(SerialGuidanceChannel, trimble_recorded_packet_is_read) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed(kTrimbleRecorded, sizeof(kTrimbleRecorded));
    assertTrue(ch.Update());
    assertEqual(g.GetXte(), 101);
}

// The packet builder these tests use makes the recorded packet byte for byte.
test(SerialGuidanceChannel, trimble_test_packets_match_the_recording) {
    TrimblePacket packet("ROXTE: 1.0188");
    assertEqual(packet.len, sizeof(kTrimbleRecorded));
    assertEqual(memcmp(packet.bytes, kTrimbleRecorded, packet.len), 0);
}

// Values within 10 m of the line, in one to eleven digits (the display uses
// five): whatever the length and checksum bytes come out as, the packet has to
// be read. The low checksum byte also gets every value that means something
// else to the reader: a marker, a separator or a byte it skips.
test(SerialGuidanceChannel, trimble_every_xte_near_the_line_is_read) {
    bool lowByteSeen[256] = {};
    int  lost = 0, wrong = 0;
    for (long i = -100000 * 8; i <= 100000 * 8; i += 37) {
        const int digits = 1 + int((i + 100000 * 8) % 11);
        char      text[32];
        snprintf(text, sizeof(text), "ROXTE: %.*g", digits, double(i) * 0.0000125);
        TrimblePacket packet(text);
        lowByteSeen[packet.checksumLow] = true;

        FakeGpsSerial serial;
        GuidanceSource g;
        SerialGuidanceChannel ch(nullptr, &serial, &g);
        serial.Feed(packet.bytes, packet.len);
        if (!ch.Update()) lost++;
        if (g.GetXte() != int(atof(text + 7) * 100)) wrong++;   // whole centimetres
    }
    assertEqual(lost, 0);
    assertEqual(wrong, 0);
    const uint8_t specials[] = { 0x00, 0x03, 0x0A, 0x0D, 0x10, 0x14, 0x24, 0x2A, 0x2C, 0x3A, 0x40, 0xBF };
    for (uint8_t special : specials) {
        assertTrue(lowByteSeen[special]);
    }
}

test(SerialGuidanceChannel, trimble_packet_split_across_updates) {
    TrimblePacket packet("ROXTE: -0.0512");
    for (size_t cut = 1; cut < packet.len; cut++) {
        FakeGpsSerial serial;
        GuidanceSource g;
        SerialGuidanceChannel ch(nullptr, &serial, &g);
        serial.Feed(packet.bytes, cut);
        assertFalse(ch.Update());
        serial.Feed(packet.bytes + cut, packet.len - cut);
        assertTrue(ch.Update());
        assertEqual(g.GetXte(), -5);
    }
}

test(SerialGuidanceChannel, trimble_packet_with_bad_checksum_or_length_is_not_committed) {
    const TrimblePacket bad[] = {
        TrimblePacket("ROXTE: 0.0512", 0, 1),     // checksum one too high
        TrimblePacket("ROXTE: 0.0512", 0, 256),   // only its high byte wrong
        TrimblePacket("ROXTE: 0.0512", 1, 0),     // length one too high
    };
    for (const TrimblePacket& packet : bad) {
        FakeGpsSerial serial;
        GuidanceSource g;
        SerialGuidanceChannel ch(nullptr, &serial, &g);
        g.SetXte(-99);
        serial.Feed(packet.bytes, packet.len);
        assertFalse(ch.Update());
        assertEqual(g.GetXte(), -99);
    }
}

// Listening can start in the middle of a packet, or just behind its first 10.
test(SerialGuidanceChannel, trimble_packet_without_its_first_byte_is_read) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);
    serial.Feed(kTrimbleRecorded + 1, sizeof(kTrimbleRecorded) - 1);
    assertTrue(ch.Update());
    assertEqual(g.GetXte(), 101);
}

// Most packets are longer than TrimbleFrame's buffer (a GGA one is 96 bytes).
// None may write outside it, and the next short one has to be read.
test(TrimbleFrame, long_packets_stay_inside_the_buffer) {
    struct {
        uint8_t      before[8];
        TrimbleFrame frame;
        uint8_t      after[400];
    } guarded;
    memset(guarded.before, 0x5A, sizeof(guarded.before));
    memset(guarded.after, 0x5A, sizeof(guarded.after));

    const int lengths[] = { 32, 33, 39, 96, 300 };
    for (int length : lengths) {
        bool good = guarded.frame.Push(0x10) || guarded.frame.Push(0xBF);
        for (int i = 0; i < length; i++) good = guarded.frame.Push('A') || good;
        good = guarded.frame.Push(0x10) || guarded.frame.Push(0x03) || good;
        assertFalse(good);
        for (uint8_t b : guarded.before) assertEqual((int)b, 0x5A);
        for (uint8_t b : guarded.after) assertEqual((int)b, 0x5A);

        for (uint8_t b : kTrimbleRecorded) good = guarded.frame.Push(b);
        assertTrue(good);
        assertEqual(guarded.frame.Text(), "ROXTE: 1.0188");
    }
}

// Same text, good length and checksum, but a packet of another kind.
test(TrimbleFrame, only_text_packets_are_taken) {
    const uint8_t kinds[][3] = { { 0x40, 0x14, 0x00 }, { 0x41, 0x14, 0x00 }, { 0x40, 0x15, 0x00 }, { 0x40, 0x14, 0x01 } };
    for (const auto& kind : kinds) {
        TrimbleFrame frame;
        frame.Push(0x10);
        frame.Push(0xBF);
        for (uint8_t b : kind) frame.Push(b);
        for (const char* c = "ABC"; *c; c++) frame.Push(uint8_t(*c));
        frame.Push(6);
        const uint16_t total = uint16_t(kind[0] + kind[1] + kind[2] + 'A' + 'B' + 'C' + 6);
        frame.Push(uint8_t(total >> 8));
        frame.Push(uint8_t(total & 0xFF));
        frame.Push(0x10);
        const bool good = frame.Push(0x03);
        assertEqual(good, kind[0] == 0x40 && kind[1] == 0x14 && kind[2] == 0x00);
    }
}

// The display sends more than the XTE, in the same packets.
test(SerialGuidanceChannel, trimble_other_packets_leave_the_xte_alone) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);
    g.SetXte(-99);

    const char* const others[] = { "ROATE: 395.4", "ROSwathOffset: -1", "ROMeasSteeringAngleScaled: 24.988",
                                   "pfq: 5", "ROXTEX: 0.5", "ROXTE", "" };
    for (const char* text : others) {
        TrimblePacket packet(text);
        serial.Feed(packet.bytes, packet.len);
    }
    assertFalse(ch.Update());
    assertEqual(g.GetXte(), -99);
}

// Nothing to report is not 0 cm: the old XTE has to grow stale.
test(SerialGuidanceChannel, trimble_packet_with_blank_xte_keeps_the_timestamp) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);
    millisValue(1000);
    g.SetXte(25);

    millisValue(3000);
    TrimblePacket packet("ROXTE: ");
    serial.Feed(packet.bytes, packet.len);
    ch.Update();
    assertEqual(g.GetXte(), 25);
    assertEqual(g.GetXteTimestamp(), (unsigned long)1000);
}

// A packet that lost its end costs itself, not the one after it. Only a cut
// right behind a 10 costs the next one too, because its first 10 then looks
// like the second half of a pair. The one after that is read.
test(SerialGuidanceChannel, trimble_packet_after_a_cut_one_is_read) {
    TrimblePacket cut("ROXTE: 0.9");
    TrimblePacket good("ROXTE: 0.0512");
    for (size_t n = 1; n < cut.len; n++) {
        const bool behindDle = n > 1 && cut.bytes[n - 1] == 0x10;
        FakeGpsSerial serial;
        GuidanceSource g;
        SerialGuidanceChannel ch(nullptr, &serial, &g);
        g.SetXte(-99);
        serial.Feed(cut.bytes, n);
        serial.Feed(good.bytes, good.len);
        if (behindDle) {
            if (!ch.Update()) assertEqual(g.GetXte(), -99);
            serial.Feed(good.bytes, good.len);
        }
        assertTrue(ch.Update());
        assertEqual(g.GetXte(), 5);
    }
}

// The same display wraps its NMEA sentences in packets of their own
// (0x1A 0x01 <length>), so both kinds arrive through each other.
test(SerialGuidanceChannel, nmea_inside_trimble_packets_is_read) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    const uint8_t open[]  = { 0x10, 0xBF, 0x1A, 0x01, 0x28 };
    const uint8_t close[] = { ']', 0x0D, 0x58, 0x10, 0x03 };
    TrimblePacket xte("ROXTE: 0.0512");
    serial.Feed(xte.bytes, xte.len);
    serial.Feed(open, sizeof(open));
    serial.Feed(kVtg);
    serial.Feed(close, sizeof(close));
    assertTrue(ch.Update());
    assertEqual(g.GetXte(), 5);
    assertTrue(near(g.GetSpeed(), 2.91f));

    xte = TrimblePacket("ROXTE: -0.0512");
    serial.Feed(xte.bytes, xte.len);
    assertTrue(ch.Update());
    assertEqual(g.GetXte(), -5);
}

test(SerialGuidanceChannel, unknown_sentence_is_ignored) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPRMC,151503.00,A,5326.480207,N,00645.193203,E,2.91,213.4,140926,,,D*5A\r\n");
    assertFalse(ch.Update());
    assertTrue(near(g.GetLatitude(), 0.0f));
}

// ---------------------------------------------------------------------------
// Diagnostics: sentence tap, raw echo, runtime baudrate change
// ---------------------------------------------------------------------------

test(SerialGuidanceChannel, sentence_tap_keeps_last_line_and_counts) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    assertEqual(ch.GetSentenceSeq(), (uint32_t)0);
    assertEqual(ch.GetLastSentence(), "");

    serial.Feed(kGga);
    serial.Feed(kVtg);
    ch.Update();
    assertEqual(ch.GetSentenceSeq(), (uint32_t)2);
    assertEqual(ch.GetLastSentence(), "$GPVTG,213.4,T,,M,002.91,N,005.39,K*61");
}

// Two lines in one Update() overwrite each other in GetLastSentence(); the
// callback sees both, in order (NeptuneGPS_Triton#185).
struct TapRecorder {
    int  calls = 0;
    char lines[2][100] = {};
    static void Record(void* context, const char* sentence) {
        TapRecorder* self = static_cast<TapRecorder*>(context);
        if (self->calls < 2) strncpy(self->lines[self->calls], sentence, sizeof(self->lines[0]) - 1);
        ++self->calls;
    }
};

test(SerialGuidanceChannel, sentence_tap_callback_sees_every_line_in_order) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);
    TapRecorder rec;
    ch.SetSentenceTap(&TapRecorder::Record, &rec);

    serial.Feed(kGga);
    serial.Feed(kVtg);
    ch.Update();
    assertEqual(rec.calls, 2);
    assertEqual(strncmp(rec.lines[0], "$GPGGA,", 7), 0);
    assertEqual(rec.lines[1], "$GPVTG,213.4,T,,M,002.91,N,005.39,K*61");
}

test(SerialGuidanceChannel, sentence_tap_shows_trimble_frame_as_printable_remains) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed(kTrimbleRecorded, sizeof(kTrimbleRecorded));
    serial.Feed("\r\n");
    ch.Update();
    assertEqual(ch.GetSentenceSeq(), (uint32_t)1);
    assertEqual(ch.GetLastSentence(), "@ROXTE: 1.0188");
}

test(SerialGuidanceChannel, sentence_tap_caps_at_nmea_maximum) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    char line[130];
    line[0] = '$';
    for (int i = 1; i < 120; i++) line[i] = 'A';
    line[120] = '\r'; line[121] = '\n'; line[122] = '\0';
    serial.Feed(line);
    ch.Update();
    assertEqual(strlen(ch.GetLastSentence()), (size_t)90);
}

test(SerialGuidanceChannel, raw_echo_off_by_default_and_verbatim_when_on) {
    FakeGpsSerial serial;
    CaptureStream debug;
    GuidanceSource g;
    SerialGuidanceChannel ch(&debug, &serial, &g);

    assertFalse(ch.GetRawEcho());
    serial.Feed(kVtg);
    ch.Update();
    assertEqual(debug.len, (size_t)0);

    ch.SetRawEcho(true);
    assertTrue(ch.GetRawEcho());
    serial.Feed(kVtg);
    ch.Update();
    assertEqual(debug.text, kVtg);
}

test(SerialGuidanceChannel, raw_echo_with_no_debug_stream_does_not_crash) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    ch.SetRawEcho(true);
    serial.Feed(kVtg);
    assertTrue(ch.Update());
}

test(SerialGuidanceChannel, apply_baudrate_reopens_port_and_drops_partial_sentence) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPVTG,213.4,T,,M,00");   // read at the old rate, never completed
    ch.Update();

    ch.ApplyBaudrate(9600);
    assertEqual(serial.begunBaud, (unsigned long)9600);

    // The next complete sentence decodes cleanly instead of being glued to
    // the leftover term.
    serial.Feed(kVtg);
    assertTrue(ch.Update());
    assertTrue(near(g.GetSpeed(), 2.91f));
    assertEqual(ch.GetLastSentence(), "$GPVTG,213.4,T,,M,002.91,N,005.39,K*61");
}

test(SerialGuidanceChannel, apply_baudrate_drops_partial_trimble_packet) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    TrimblePacket packet("ROXTE: 0.0512");
    serial.Feed(packet.bytes, 10);
    ch.Update();
    ch.ApplyBaudrate(9600);
    serial.Feed(packet.bytes + 10, packet.len - 10);   // the rest alone is nothing
    assertFalse(ch.Update());

    serial.Feed(packet.bytes, packet.len);
    assertTrue(ch.Update());
    assertEqual(g.GetXte(), 5);
}

test(SerialGuidanceChannel, apply_baudrate_rejects_zero_and_negative) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    ch.ApplyBaudrate(0);
    ch.ApplyBaudrate(-4800);
    assertEqual(serial.begunBaud, (unsigned long)0);
}

// ---------------------------------------------------------------------------
// GPTXT through the character loop -- NeptuneGPS_Triton#61 case 7
// ---------------------------------------------------------------------------
//
// The ATGM336H's antenna supervisor is the first sentence handled here whose
// text contains a space, and the tokenizer used to bitbucket ' ' outright.
// That broke it twice over: the space never reached parity, so the sentence's
// real checksum (*25) never matched the 0x05 the channel computed and the
// whole sentence was dropped before commitTo(); and the space never reached
// term[], so NmeaParser compared "ANTENNAOPEN" against "ANTENNA OPEN".
//
// The existing NmeaParser TXT tests call parseTerm(4, "ANTENNA OPEN")
// directly, so they exercised neither half. On the #61 field log the pump ran
// on through a real antenna pull, duty climbing, while the console showed
// ANTENNA OPEN arriving on schedule.
//
// Trimble packets have a reader of their own, see the trimble_* tests above.

test(SerialGuidanceChannel, gptxt_antenna_open_survives_the_space_in_its_text) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    assertTrue(g.GetAntennaOk());   // default: assume the antenna is fine

    serial.Feed("$GPTXT,01,01,01,ANTENNA OPEN*25\r\n");
    assertTrue(ch.Update());        // checksum must verify, not just parse
    assertFalse(g.GetAntennaOk());
}

test(SerialGuidanceChannel, gptxt_antenna_short_survives_the_space_in_its_text) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    serial.Feed("$GPTXT,01,01,01,ANTENNA SHORT*63\r\n");
    assertTrue(ch.Update());
    assertFalse(g.GetAntennaOk());
}

test(SerialGuidanceChannel, gptxt_antenna_ok_clears_the_flag_again) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    g.SetAntennaOk(false);          // a prior OPEN already latched this

    serial.Feed("$GPTXT,01,01,01,ANTENNA OK*35\r\n");
    assertTrue(ch.Update());
    assertTrue(g.GetAntennaOk());
}

// A space inside the text must not be silently dropped from the term either:
// an unrelated TXT banner still has to leave the flag alone rather than be
// mangled into one of the antenna strings.
test(SerialGuidanceChannel, gptxt_unrelated_banner_leaves_the_flag_alone) {
    FakeGpsSerial serial;
    GuidanceSource g;
    SerialGuidanceChannel ch(nullptr, &serial, &g);

    g.SetAntennaOk(false);

    serial.Feed("$GPTXT,01,01,02,ANTENNA IS FINE*0C\r\n");
    assertTrue(ch.Update());
    assertFalse(g.GetAntennaOk());   // untouched, not reset to the default
}
