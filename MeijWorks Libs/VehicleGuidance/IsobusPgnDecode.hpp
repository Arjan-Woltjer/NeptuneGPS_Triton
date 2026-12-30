/*
  IsobusPgnDecode - pure byte-level decode for the guidance PGNs IsobusGuidanceChannel consumes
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
#include <stdint.h>  // not <cstdint>: avr-gcc has no C++ standard library (micro_serial)

namespace triton
{

// ------------------------------------------------------------------
// PGN / source-address table -- shared between the decode functions below
// (source-address filtering) and IsobusGuidanceChannel's PGN callback
// registration/request calls.
// ------------------------------------------------------------------
// Standard NMEA2000 (confirmed broadcast by the reference Fendt 6240):
static constexpr uint32_t kPgnPositionNmea2000 = 129025;  // Position, Rapid Update
static constexpr uint32_t kPgnSpeedNmea2000    = 129026;  // COG & SOG, Rapid Update
static constexpr uint32_t kPgnXteNmea2000      = 129283;  // Cross Track Error
// Added 2026-09-09 so a Raven rig is covered: Raven publishes this set on the
// bus according to a setting on its own VT screen, and neither of the two rigs
// captured so far broadcast any of it.
static constexpr uint32_t kPgnPositionDeltaNmea2000 = 129027;  // Position Delta, High Precision Rapid Update
static constexpr uint32_t kPgnGnssPositionData      = 129029;  // GNSS Position Data -- FAST PACKET, 43 bytes

// Legacy proprietary, ported from VehicleGps.cpp's CAN_POS_ID/CAN_SPD_ID/
// CAN_XTE_ID/CAN_XTE_ID2 (0x0CFEF31C/0x18FEF31C, 0x0CFEE81C/0x18FEE81C,
// 0x0CFFFF2A, 0x1CEBACAA) -- kept for backwards compatibility with equipment
// that only broadcasts these instead of the NMEA2000 set. PGN extracted from
// the 29-bit CAN ID (PF>=240 -> PDU2, PGN=(PF<<8)|PS; PF<240 -> PDU1,
// PGN=(PF<<8), PS is a destination address, not part of the PGN).
static constexpr uint32_t kPgnPositionLegacy     = 0xFEF3;  // 65267, PDU2
static constexpr uint32_t kPgnSpeedLegacy        = 0xFEE8;  // 65256, PDU2
static constexpr uint32_t kPgnXteJohnDeereLegacy = 0xFFFF;  // 65535, PDU2 -- heavily overloaded
// Ag Leader InCommand: cross-track error for an external lightbar, proprietary
// B, global, 5 Hz from the display's control function (SA 0xF5, manufacturer
// 97, function 128 instance 5 on the 2026-10-08 rig). Only sent once a
// lightbar has identified itself -- see AgLeaderLightbarEmulation.
static constexpr uint32_t kPgnXteAgLeaderLightbar = 0xFFB6;  // 65462, PDU2
                                                                 // proprietary PGN, source address
                                                                 // must be rechecked in the callback
// PGN 0xFFFF is heavily overloaded across manufacturers. Two source
// addresses have been seen broadcasting XTE on it, and they are NOT
// interchangeable -- only one of them is decoded:
//  - 0x2A: John Deere (implied by the old fixed CAN ID 0x0CFFFF2A, and by
//    the captured fixture known_good_sentences.txt:32, whose xte/quality
//    math is cross-tested against CanSerialParser). Confirmed years ago
//    against a real John Deere system, and re-confirmed 2026-09-05.
//    DECODED.
//  - 0x80: Ag Leader/Raven, seen 2026-08-08 via IsobusDebugMenu's per-PGN
//    "last SA=" readout. Session 1 widened the John Deere decoder to accept
//    it, assuming both vendors shared this PGN's payload layout. Session 6
//    (2026-09-05) disproved that against live ground truth -- see
//    DecodeLegacyXteJohnDeere() and GitHub issue #20. No cross-track error:
//    its raw bytes are still captured, and its selector 0x51 GNSS status
//    is decoded for the fix quality only (DecodeGnssStatusAgLeader()).
//
// Note this is only John Deere's *proprietary* XTE path. The same equipment
// family also broadcasts standard NMEA2000 XTE (PGN 129283, legacy CAN ID
// 1DF9031C, SA 0x1C) alongside its position/speed PGNs -- that path is
// handled by DecodeXteNmea2000() below, which needs no source-address
// filter because the PGN is not overloaded.
static constexpr uint8_t  kSourceAddressJohnDeere     = 0x2A;
static constexpr uint8_t  kSourceAddressAgLeaderRaven = 0x80;

// PGN 0xFFFF does not carry one message: data[0] is a message selector, and a
// single source address sends several different messages under it. 0x77 is the
// cross-track error message; everything else on this PGN has a different
// layout and must not be run through the XTE decode (GitHub issue #30).
//
// Established from the CANedge full-bus captures in Documentation/canlogs/ and
// card sessions 7/8/9: John Deere's guidance source (0x2A) interleaves 0x77 at
// ~5 Hz with 0x92 at ~1 Hz, and SA 0x1C and 0xF0 on the same bus use eight and
// seven distinct selectors respectively. Ag Leader/Raven (0x80) sends 0x51,
// which issue #20's closing analysis identified as a DOP-like triple rather
// than cross-track error at all -- so on that rig this PGN carries no XTE.
// It is the InCommand's GNSS status instead: see GnssStatusResult.
static constexpr uint8_t  kMessageSelectorXte         = 0x77;
static constexpr uint8_t  kMessageSelectorGnssStatusAgLeader = 0x51;
static constexpr uint32_t kPgnXteTrimbleLegacy = 0xEB00;  // 60160, PDU1 -- legacy filter required
                                                                 // destination address 0xAC (fixed); our
                                                                 // claimed SA is dynamic, so whether this
                                                                 // is actually delivered needs real-bus
                                                                 // verification (see plan's open risk)
static constexpr uint8_t  kSourceAddressTrimble = 0xAA;

// AISO (All Implement Stop Operations) -- DBC arbitration ID 2365391614 =
// 0x8CFD02FE with the SocketCAN EFF flag (0x80000000) masked off ->
// 0x0CFD02FE: PF=0xFD (253, PDU2) -> PGN=(0xFD<<8)|0x02=0xFD02=64770.
static constexpr uint32_t kPgnAllImplementStop = 0xFD02;  // 64770, PDU2

// PGN 44032 (0xAC00, PDU1) -- Agricultural Guidance Machine Info, the standard
// ISO 11783-7 guidance channel. Broadcast at 10 Hz by the tractor ECU on every
// rig captured so far, John Deere and CNH alike, with no Task Controller
// session, no DDOP and no handshake needed.
//
// **This is not cross-track error and must never be treated as one.** It
// carries estimated *curvature* -- the reciprocal of the turning radius -- plus
// the steering system's own status. Committing it to GuidanceSource::xte would
// be the same category error the design doc warns about for DDI 513, so
// nothing here reaches the control path; it is read for diagnostics and for
// the interlock states, which say *why* guidance is or is not happening.
static constexpr uint32_t kPgnGuidanceMachineInfo = 0xAC00;  // 44032, PDU1

// ------------------------------------------------------------------
// Decode results. Each carries a `valid` flag: whether IsobusGuidanceChannel
// should commit the decoded value to GuidanceSource/ImplementPlough. Fields
// marked "diagnostic" are populated whenever the length guard passes,
// independent of `valid`, matching IsobusDebugMenu's existing per-PGN raw
// readouts (they show what actually arrived on the wire even when a
// handler's own filtering would otherwise drop the message).
// ------------------------------------------------------------------
struct PositionResult {
    bool fixPresent = false;  // true => NoteGgaFixReceived() should be called
    // true => latitude/longitude below are meaningful and SetPosition() should
    // be called. Separate from fixPresent on purpose: fixPresent drives the
    // GGA fix-age timer that InterfacePlough gates plough control on, and must
    // keep its existing meaning exactly. Coordinates are diagnostics only --
    // nothing in the control path reads them (checked 2026-09-05: the sole
    // consumer of GuidanceSource::GetLatitude/GetLongitude is
    // IsobusDebugMenu's dump) -- so a coordinate that fails the plausibility
    // check must never cost us a fix.
    bool  hasCoordinates = false;
    // Degrees. float, matching GuidanceSource's own storage and the serial
    // parsers' behaviour -- which caps useful precision at roughly 1e-5 deg
    // (~1 m). Fine for confirming a receiver is sane on the debug dump; not
    // good enough to do geodesy with.
    float latitude  = 0.0f;
    float longitude = 0.0f;
};

// Both speed-bearing PGNs carry more than speed: the legacy PGN 65256 frame is
// course + speed + altitude, and NMEA2000's 129026 is COG + SOG. Each field is
// independently available or not, so each gets its own has* flag alongside the
// existing lengthOk/valid convention rather than a parallel result type
// (GitHub issue #37). A decoder leaves a field's flag false when its sender
// does not carry it -- 129026 has no altitude, for instance.
// ------------------------------------------------------------------
// Process Data (PGN 0xCB00) command classification -- GitHub issue #21.
//
// Pure so it can be tested: the counters that misled session 9 lived inside a
// CAN callback where nothing could reach them. The command is the low nibble
// of byte 0.
//
// Note the trap this deliberately does NOT fall into: for the Device
// Descriptor command (1) the *high* nibble of byte 0 is a sub-command, not
// element-number bits, so a caller must not read an element or DDI out of
// those frames. Classify() reports them as DeviceDescriptor precisely so the
// caller knows not to.
// ------------------------------------------------------------------
enum class ProcessDataKind : uint8_t {
    TechnicalCapabilities,  // 0
    DeviceDescriptor,       // 1  -- high nibble is a sub-command, not an element
    RequestValue,           // 2  -- the TC asking us for a value
    SetValue,               // 3 and 10 -- the TC writing a value to us
    Measurement,            // 4-8 -- the TC configuring reporting on one of our DPDs
    TaskControllerStatus,   // 14
    WorkingSetTask,         // 15
    Other,
};

ProcessDataKind ClassifyProcessDataCommand(uint8_t byte0);

// DDI carried in bytes 2-3, little-endian. Only meaningful for the kinds where
// bytes 2-3 really are a DDI -- RequestValue, SetValue and Measurement.
inline uint16_t ProcessDataDdi(const uint8_t* data) {
    return static_cast<uint16_t>(data[2] | (data[3] << 8));
}

struct SpeedResult {
    bool     lengthOk = false;   // true once the length guard passed (rawValue meaningful)
    bool     valid = false;      // true => SetSpeedKnots(speedKnots) should be called
    float    speedKnots = 0.0f;  // meaningful only when valid
    uint16_t rawValue = 0;       // diagnostic: pre-scale raw value
    bool     hasCourse = false;  // true => SetCourseDeg(courseDeg) should be called
    float    courseDeg = 0.0f;   // meaningful only when hasCourse
    bool     hasAltitude = false;// true => SetAltitude(altitudeMeters) should be called
    float    altitudeMeters = 0.0f; // meaningful only when hasAltitude
};

// Field layout verified against the CSS Electronics ISOBUS DBC v2.4
// (NeptuneGPS Documentation/ISOBUS/CSS-Electronics-ISOBUS-2022-08_v2.4.dbc,
// message GMS / 2360147710) rather than inferred:
//   bits  0-15  EstimatedCurvature      0.25 km^-1 per bit, offset -8032
//   bits 16-17  MechanicalSystemLockout
//   bits 18-19  GuidanceSteeringSystemReadiness
//   bits 20-21  SteeringInputPositionStatus
//   bits 29-31  GuidanceLimitStatus
//   bits 38-39  GuidanceSystemRemoteEngageSwitchStatus
// The two-bit states share one encoding: 0 = no/not ready, 1 = yes/ready,
// 2 = error, 3 = not available.
// PGN 129027, single frame. Deltas from the previous fix, not an absolute
// position -- a receiver sends these between 129025 fixes to raise the
// effective update rate. Layout from the canboat NMEA2000 DBC
// (PGN_129027_positionDeltaRapidUpd).
struct PositionDeltaResult {
    bool  lengthOk = false;
    uint8_t sid = 0;
    float timeDeltaSeconds = 0.0f;   // 0.005 s per bit
    float latitudeDeltaDeg = 0.0f;   // 2.77778e-09 deg per bit, signed 24-bit
    float longitudeDeltaDeg = 0.0f;
};

PositionDeltaResult DecodePositionDeltaNmea2000(const uint8_t* data, uint8_t length);

// PGN 129029, **fast packet, 43 bytes**. The comprehensive GNSS message, and
// the only one on any of these buses that carries a GNSS quality indicator.
//
// Field order from the NMEA 2000 v1.301 Appendix B PGN field list (archived at
// NeptuneGPS Documentation/ISOBUS/july 2010 nmea2000_v1-301_app_b_pgn_field_list.pdf):
//   1 SID (byte 0), 2 date (1-2), 3 time (3-6), 4 latitude (7-14, int64,
//   1e-16 deg), 5 longitude (15-22), 6 altitude (23-30, int64, 1e-6 m),
//   7 Type of System + 8 Method (byte 31, low and high nibble), 9 integrity
//   (byte 32), 11 number of SVs (byte 33), 12 HDOP (34-35), 13 PDOP (36-37),
//   14 geoidal separation (38-41), 15 reference stations (byte 42).
//
// **Field 8, "Method, GNSS", is the quality.** Its encoding matches NMEA 0183
// GGA for every value we care about -- 0 no fix, 1 GNSS, 2 DGNSS, 3 precise,
// 4 RTK fixed, 5 RTK float -- so it maps onto GuidanceSource::quality with no
// translation, and 4 means the same RTK-fixed that IsRtkQuality() tests for.
struct GnssPositionDataResult {
    bool  lengthOk = false;
    bool  hasCoordinates = false;
    float latitude = 0.0f;
    float longitude = 0.0f;
    bool  hasAltitude = false;
    float altitudeMeters = 0.0f;
    bool  hasQuality = false;
    uint8_t method = 0xFF;      // field 8; 4 = RTK fixed
    uint8_t typeOfSystem = 0xFF;
    uint8_t numberOfSvs = 0xFF;
    bool  hasHdop = false;
    float hdop = 0.0f;
};

GnssPositionDataResult DecodeGnssPositionData(const uint8_t* data, uint8_t length);

struct GuidanceMachineInfoResult {
    bool  lengthOk = false;
    bool  hasCurvature = false;      // false when the field reads its 0xFFFF sentinel
    float curvaturePerKm = 0.0f;     // km^-1, signed; meaningful only when hasCurvature
    uint16_t rawCurvature = 0;  // diagnostic, pre-scale
    // Default to 3 = "not available", so an undersized or absent frame reads as
    // unknown rather than as a confident "not locked out / not ready".
    uint8_t mechanicalLockout     = 3;
    uint8_t steeringReadiness     = 3;
    uint8_t steeringInputPosition = 3;
    uint8_t limitStatus           = 7;
    uint8_t remoteEngageSwitch    = 3;
};

GuidanceMachineInfoResult DecodeGuidanceMachineInfo(const uint8_t* data, uint8_t length);

// Why DecodeXteNmea2000 did not commit a PGN 129283 frame (#201), for the
// debug dump; kXteRejectNone = it did. Also the index into
// IsobusGuidanceChannel's per-outcome counters, hence the fixed values.
static constexpr uint8_t kXteRejectNone                 = 0;
static constexpr uint8_t kXteRejectLength               = 1;  // shorter than 6 bytes (0xCD answers with 0)
static constexpr uint8_t kXteRejectNavigationTerminated = 2;  // byte 1 bits 6-7 = 1
static constexpr uint8_t kXteRejectNotAvailable         = 3;  // XTE 0x7FFFFFFF
static constexpr uint8_t kXteRejectError                = 4;  // XTE 0x7FFFFFFE, or bits 6-7 = 2
static constexpr uint8_t kXteRejectOutOfRange           = 5;  // beyond kXteNmea2000MaxHundredthsMeter
static constexpr uint8_t kXteRejectReasons              = 6;

// The largest PGN 129283 cross-track error taken as one, either way. When
// AgOpenGPS has no guidance line, its TC sends 32.00 m (AOG-TaskController#222);
// taken as an XTE that is the full correction to one side.
static constexpr int32_t kXteNmea2000MaxHundredthsMeter = 3000;  // 30.00 m

struct XteResult {
    bool     lengthOk = false;   // true once the length guard passed
    bool     valid = false;      // true => SetXte(...) should be called
    uint8_t  rejectReason = kXteRejectNone;  // DecodeXteNmea2000 only (#201)
    bool     hasQuality = false; // true => call the two-arg SetXte(xte, quality) overload
    int      xteHundredthsMeter = 0;
    byte     quality = 0;
    uint16_t rawWord = 0;        // diagnostic, JD/AgLeader-Raven legacy only
    byte     rawByte1 = 0;       // diagnostic, JD/AgLeader-Raven legacy only
    // Full 8-byte payload, diagnostic, JD/AgLeader-Raven legacy only. rawWord
    // and rawByte1 above expose only 3 of these 8 bytes, which is not enough
    // to reverse-engineer Ag Leader's layout on this overloaded PGN -- see
    // GitHub issue #20. Deriving it needs every byte logged against
    // ground-truth XTE read off the terminal, so capture the lot.
    // Populated on the same terms as rawWord/rawByte1: length guard passed
    // and the source address is one we recognise, independent of `valid`.
    byte     rawPayload[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    // true once rawWord, rawByte1 and rawPayload above were filled -- only for a
    // sender the decoder recognises. A caller keeping "the last capture" must
    // update it only then: PGN 0xFFFF carries every manufacturer's proprietary
    // traffic, and copying the empty placeholder for everyone else is what
    // showed as an all-zero payload in the debug dump (NeptuneGPS_Triton#153).
    bool     rawCaptured = false;
};

// PGN 65462, decoded from card log 42 (2026-10-08) and upload sessions 56 and 57
// (sessions 16 and 17, van Mastwijk), against the passes the operator drove and read
// off the display (session 17, 2026-10-16):
//   bytes 0-1  |cross-track error|, cm, little-endian; 0xFFFF = not available
//   byte 2     |pass| + 1: the AB line sends 1, 1L and 1R send 2, 2L 3 ...; 0xFF while
//              the display boots. NOT a validity state (session 16 read it as one).
//   byte 3     0 (0xFF while booting)
//   bytes 4-5  vehicle heading, whole degrees, little-endian; unused here
//   byte 6     bit 7 = the 1200 shows "right", bit 6 = "left", neither = exactly on it;
//              bit 5 = the pass is the AB line or right of it, bit 4 = left of it;
//              bit 1 = the tractor's autosteer is engaged; bit 0 repeats byte 7 == 4
//   byte 7     0 = booting, 1 = no line, 4 = line present: the only validity flag
// The 1200's side is the direction to steer: "right" means the vehicle is LEFT of the
// line. Triton's XTE is positive when the vehicle is right of the line, so "right"
// gives a negative XTE. This is the field-proven reference: #304 negated the John
// Deere decoder to match it. Session 19 (#252): with the side read as
// the vehicle's, the control was only right with the plough-side swap set, and then
// the side letter and the VT picture showed the wrong side. The XTE is committed
// whether or not autosteer is engaged (owner's decision 2026-10-13): ploughing is
// usually driven by hand, and the plough only acts on the XTE in AUTO with the hitch
// down. A non-zero magnitude without exactly one side bit was never seen and is not
// committed: a guessed sign would steer the wrong way.
struct LightbarXteResult {
    bool          lengthOk = false;
    bool          valid = false;        // true => SetXte(xteHundredthsMeter) should be called
    bool          hasLine = false;      // byte 7 == 4: the only validity flag
    bool          engaged = false;      // byte 6 bit 1, reported only, not a commit condition
    bool          rightOfLine = false;  // byte 6 bit 7: the 1200 shows "right" (vehicle left of the line)
    bool          leftOfLine = false;   // byte 6 bit 6: the 1200 shows "left" (vehicle right of the line)
    bool          hasPass = false;      // a line and byte 2 in 1..254: pass and passLeftOfAbLine are set
    uint8_t  pass = 0;             // |pass| = byte 2 - 1; 0 = the AB line itself
    bool          passLeftOfAbLine = false;  // byte 6 bit 4 (bit 5 = the AB line or right of it)
    uint16_t magnitudeCm = 0;
    int           xteHundredthsMeter = 0;
    uint8_t  rawStatus = 0;        // byte 6
    uint8_t  rawPayload[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
};

// PGN 0xFFFF selector 0x51 from the Ag Leader InCommand (0x80), 10 Hz, beside
// its 65267/65256/65097. The only fix-quality source on that bus: it sends no
// 129029. Decoded from CANedge sessions 28, 31, 43, 56, 57 and 61 (2026-10-17):
//   byte 0     0x51, the selector
//   byte 1     1 while the display boots, then 3
//   byte 2     fix mode: 0 no fix, 1 fix but not RTK fixed, 2 RTK fixed.
//              2 starts within a second of the operator's "RTK fixed" calls
//              (session 17, 09:21:59 and 09:41:54); stationary position noise
//              is 0.2-0.3 cm with 2 and 3-50 cm with 1. A drop from 2 back to
//              1 mid-session has not been seen yet.
//   bytes 4-6  satellite counts or DOP-like values (0 until the first fix);
//              unused here
// Committed as an NMEA GGA quality: 2 -> 4 (RTK fixed), 1 -> 1, else 0.
struct GnssStatusResult {
    bool    lengthOk = false;
    bool    valid = false;      // selector 0x51 from 0x80: SetQuality(quality) should be called
    uint8_t fixMode = 0;        // byte 2, raw
    byte    quality = 0;
};

struct AisoResult {
    bool    lengthOk = false;
    uint8_t state = 0xFF;         // decoded 2-bit state; 0xFF = frame too short to decode
    bool    stopRequested = false;
};

// ------------------------------------------------------------------
// Pure byte-math decode functions -- no CAN/AgIsoStack/GuidanceSource
// dependency, so they're native-testable exactly like NmeaParser/
// TrimbleParser/CanSerialParser. IsobusGuidanceChannel's On*() callbacks
// extract `data`/`length` (and `sourceAddress`, where a legacy handler needs
// one) from a real isobus::CANMessage and apply the returned result.
// ------------------------------------------------------------------
PositionResult DecodePositionNmea2000(const uint8_t* data, uint8_t length);
SpeedResult    DecodeSpeedNmea2000(const uint8_t* data, uint8_t length);
XteResult      DecodeXteNmea2000(const uint8_t* data, uint8_t length);

PositionResult DecodeLegacyPosition(const uint8_t* data, uint8_t length);
SpeedResult    DecodeLegacySpeed(const uint8_t* data, uint8_t length);
XteResult      DecodeLegacyXteJohnDeere(uint8_t sourceAddress, const uint8_t* data, uint8_t length);
GnssStatusResult DecodeGnssStatusAgLeader(uint8_t sourceAddress, const uint8_t* data, uint8_t length);
XteResult      DecodeLegacyXteTrimble(uint8_t sourceAddress, const uint8_t* data, uint8_t length);
LightbarXteResult DecodeXteAgLeaderLightbar(const uint8_t* data, uint8_t length);

AisoResult DecodeAllImplementStop(const uint8_t* data, uint8_t length);

}  // namespace triton
