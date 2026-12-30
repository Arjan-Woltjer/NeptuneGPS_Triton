/*
  test_IsobusGuidanceChannel - Tests for the ISOBUS guidance gateway: what each
  PGN callback commits to the GuidanceSource, what it counts, what it refuses,
  and the All Implement Stop path that stops the plough
  (NeptuneGPS_Triton#98).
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
#ifdef ISOBUS

// Standard headers first: the Arduino stub behind AUnit.h defines min/max as
// macros, and GCC's <vector> uses std::min/max with three arguments (and
// GCC's <chrono> and <memory>, via <limits>, numeric_limits<>::min()/max()).
#include <chrono>
#include <memory>
#include <vector>

#include <AUnit.h>

// Same reason, for the library headers this file reaches directly.
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include <isobus/isobus/can_identifier.hpp>
#include <isobus/isobus/can_message.hpp>
#pragma pop_macro("max")
#pragma pop_macro("min")

#include "TestBus.hpp"
#include "IsobusGuidanceChannel.hpp"
#include "isobus/PloughName.hpp"
#include "implement/ImplementPlough.hpp"
#include "PloughGates.hpp"

using namespace aunit;
using namespace triton;

namespace triton
{
// The hook IsobusGuidanceChannel declares a friend. Each helper builds the
// CANMessage AgIsoStack would have handed the callback and calls it directly:
// the source control function is null on purpose, because every callback
// reads the sender's address off the identifier rather than through
// get_source_control_function() -- that accessor was permanently null for
// these legacy senders on real hardware (2026-08-08), which is why the code
// stopped using it.
struct IsobusGuidanceChannelTestAccess {
    using Callback = void (*)(const isobus::CANMessage&, void*);

    static void Deliver(Callback callback, IsobusGuidanceChannel& channel,
                        std::uint32_t identifier, const std::uint8_t* data, std::uint8_t length) {
        const isobus::CANMessage message(isobus::CANMessage::Type::Receive,
                                         isobus::CANIdentifier(identifier),
                                         data, length, nullptr, nullptr, 0);
        callback(message, &channel);
    }

    static Callback PositionNmea2000()  { return IsobusGuidanceChannel::OnPositionNmea2000; }
    static Callback SpeedNmea2000()     { return IsobusGuidanceChannel::OnSpeedNmea2000; }
    static Callback XteNmea2000()       { return IsobusGuidanceChannel::OnXteNmea2000; }
    static Callback LegacyPosition()    { return IsobusGuidanceChannel::OnLegacyPosition; }
    static Callback LegacySpeed()       { return IsobusGuidanceChannel::OnLegacySpeed; }
    static Callback LegacyXteJohnDeere(){ return IsobusGuidanceChannel::OnLegacyXteJohnDeere; }
    static Callback LegacyXteTrimble()  { return IsobusGuidanceChannel::OnLegacyXteTrimble; }
    static Callback AllImplementStop()  { return IsobusGuidanceChannel::OnAllImplementStop; }
    static Callback GnssPositionData()  { return IsobusGuidanceChannel::OnGnssPositionData; }
};
}  // namespace triton

namespace {

// A CAN identifier carrying the source address in its low byte, which is all
// these callbacks read out of it. The PGN half does not matter: AgIsoStack
// dispatched on it already to pick the callback.
std::uint32_t IdFrom(std::uint8_t sourceAddress) {
    return 0x0CFF0000u | sourceAddress;
}

GuidanceSource   gcGuidance;
ImplementPlough* gcImplement = nullptr;
IsobusGuidanceChannel* gcChannel = nullptr;

IsobusGuidanceChannel& Channel() {
    if (gcChannel == nullptr) {
        EEPROM.eepromReset();
        gcImplement = new ImplementPlough(nullptr, &gcGuidance);
        // Begin() is not called: it claims an address and registers callbacks
        // with the network manager, neither of which these tests need, and
        // the claim would cost real wall-clock time.
        gcChannel = new IsobusGuidanceChannel(nullptr, nullptr, &gcGuidance, [] { gcImplement->Stop(); }, BuildPloughName());
    }
    return *gcChannel;
}

void Reset() {
    millisValue(0);
    gcGuidance = GuidanceSource();
    Channel().ResetMessageCounters();
}

void Deliver(IsobusGuidanceChannelTestAccess::Callback callback,
             std::uint8_t sourceAddress, const std::vector<std::uint8_t>& data) {
    IsobusGuidanceChannelTestAccess::Deliver(callback, Channel(), IdFrom(sourceAddress),
                                             data.data(), static_cast<std::uint8_t>(data.size()));
}

}  // namespace

// ---------------------------------------------------------------------------
// Standard NMEA2000
// ---------------------------------------------------------------------------

test(IsobusGuidanceChannel, nmea2000Position_commitsFixAndCoordinates) {
    Reset();
    millisValue(1234);
    // 52.0 N, 5.0 E as two int32 LE in 1e-7 degree units.
    Deliver(IsobusGuidanceChannelTestAccess::PositionNmea2000(), 0x1C,
            { 0x00, 0x92, 0xFE, 0x1E, 0x80, 0xF0, 0xFA, 0x02 });
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)1234);
    assertNear(gcGuidance.GetLatitude(), 52.0f, 1e-4f);
    assertNear(gcGuidance.GetLongitude(), 5.0f, 1e-4f);
    assertEqual(Channel().GetMessageCounters().positionNmea2000, (uint32_t)1);
    millisValue(0);
}

// The fix-age timer drives the plough's HOLD interlock, so an implausible
// coordinate must never cost us a fix: the timestamp still moves, the
// position does not.
test(IsobusGuidanceChannel, nmea2000Position_implausibleCoordinatesStillCountAsAFix) {
    Reset();
    gcGuidance.SetPosition(52.0f, 5.0f);
    millisValue(2000);
    // Latitude far outside +-90 degrees, longitude valid.
    Deliver(IsobusGuidanceChannelTestAccess::PositionNmea2000(), 0x1C,
            { 0x00, 0xE4, 0x0B, 0x54, 0x80, 0xF0, 0xFA, 0x02 });
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)2000);
    assertNear(gcGuidance.GetLatitude(), 52.0f, 1e-4f);   // untouched
    millisValue(0);
}

test(IsobusGuidanceChannel, nmea2000Position_notAvailableIsNoFixAtAll) {
    Reset();
    millisValue(3000);
    Deliver(IsobusGuidanceChannelTestAccess::PositionNmea2000(), 0x1C,
            { 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x7F });
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)0);
    assertEqual(Channel().GetMessageCounters().positionNmea2000, (uint32_t)1);   // still counted
    millisValue(0);
}

// COG travels in the same frame as SOG. Each field commits on its own flag,
// so an unavailable speed must not cost us a good course (#37).
test(IsobusGuidanceChannel, nmea2000Speed_commitsCourseEvenWhenSpeedIsUnavailable) {
    Reset();
    // COG 15708 x 0.0001 rad = 90 degrees; SOG 0xFFFF = not available.
    Deliver(IsobusGuidanceChannelTestAccess::SpeedNmea2000(), 0x1C,
            { 0x00, 0x00, 0x5C, 0x3D, 0xFF, 0xFF, 0xFF, 0xFF });
    assertNear(gcGuidance.GetCourse(), 90.0f, 0.1f);
    assertEqual(gcGuidance.GetVtgTimestamp(), (unsigned long)0);   // speed never committed
    assertEqual(Channel().GetMessageCounters().speedNmea2000, (uint32_t)1);
}

test(IsobusGuidanceChannel, nmea2000Speed_commitsBothWhenBothArePresent) {
    Reset();
    millisValue(500);
    // COG 90 degrees, SOG 103 x 0.01 m/s = about 2 knots.
    Deliver(IsobusGuidanceChannelTestAccess::SpeedNmea2000(), 0x1C,
            { 0x00, 0x00, 0x5C, 0x3D, 0x67, 0x00, 0xFF, 0xFF });
    assertNear(gcGuidance.GetCourse(), 90.0f, 0.1f);
    assertNear(gcGuidance.GetSpeed(), 2.0f, 0.05f);
    assertEqual(gcGuidance.GetVtgTimestamp(), (unsigned long)500);
    millisValue(0);
}

test(IsobusGuidanceChannel, nmea2000Xte_commitsHundredthsOfAMetre) {
    Reset();
    // int32 LE, 0.01 m units: 123 -> 1.23 m.
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0x1C,
            { 0x00, 0x00, 0x7B, 0x00, 0x00, 0x00, 0xFF, 0xFF });
    assertEqual(gcGuidance.GetXte(), 123);
    assertEqual(Channel().GetMessageCounters().xteNmea2000, (uint32_t)1);
}

// Bits 6-7 of byte 1 are Navigation Terminated, 1 = yes: the sender has stopped
// navigating this leg, so whatever number rides along is stale.
test(IsobusGuidanceChannel, nmea2000Xte_navigationTerminatedCommitsNothing) {
    Reset();
    gcGuidance.SetXte(999);
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0x1C,
            { 0x00, 0x40, 0x7B, 0x00, 0x00, 0x00, 0xFF, 0xFF });
    assertEqual(gcGuidance.GetXte(), 999);
    assertEqual(Channel().GetMessageCounters().xteNmea2000, (uint32_t)1);
}

// #201: the dump keeps the last 129283 frame -- sender, length, bytes -- and
// counts the outcome per frame, so "the screen says 220 cm, what does the frame
// say" is one line at the rig, and a count of rejected frames says why.

// Sessions 13-17 (van Mastwijk): the CNH 0xCD answers each of our requests for
// 129283 with a zero-length frame. Counted as 129283 traffic, it read as an
// XTE source on the bus; recorded, it is plainly an empty answer.
test(IsobusGuidanceChannel, nmea2000Xte_emptyAnswerIsRecordedAsALengthReject) {
    Reset();
    gcGuidance.SetXte(999);
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0xCD, {});
    const auto& c = Channel().GetMessageCounters();
    assertEqual(gcGuidance.GetXte(), 999);
    assertEqual(c.xteNmea2000, (uint32_t)1);
    assertEqual((int)c.lastXteNmea2000SourceAddress, 0xCD);
    assertEqual((int)c.lastXteNmea2000Length, 0);
    assertEqual(c.xteNmea2000Outcome[kXteRejectLength], (uint32_t)1);
    assertEqual(c.xteNmea2000Outcome[kXteRejectNone], (uint32_t)0);
}

// A committed frame (2.25 m, the value the Raven showed on 2026-10-02) is kept
// byte for byte with its sender, and counted as committed.
test(IsobusGuidanceChannel, nmea2000Xte_keepsTheLastFrameForTheDump) {
    Reset();
    const std::vector<std::uint8_t> frame = { 0x01, 0x00, 0xE1, 0x00, 0x00, 0x00, 0xFF, 0xFF };
    millisValue(5000);
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0x1C, frame);
    const auto& c = Channel().GetMessageCounters();
    millisValue(0);
    assertEqual(gcGuidance.GetXte(), 225);
    assertEqual((int)c.lastXteNmea2000SourceAddress, 0x1C);
    assertEqual((int)c.lastXteNmea2000Length, 8);
    for (int i = 0; i < 8; i++) assertEqual((int)c.lastXteNmea2000Payload[i], (int)frame[i]);
    assertEqual(c.lastXteNmea2000Ms, (uint32_t)5000);
    assertEqual(c.xteNmea2000Outcome[kXteRejectNone], (uint32_t)1);
}

// The "no line" value of AgOpenGPS's TC, 32.00 m, neither replaces the last XTE
// nor refreshes its age, and has its own count.
test(IsobusGuidanceChannel, nmea2000Xte_noLineValueCommitsNothingAndIsCounted) {
    Reset();
    millisValue(4000);
    gcGuidance.SetXte(12);
    millisValue(5000);
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0xF7,
            { 0x01, 0x31, 0x80, 0x0C, 0x00, 0x00, 0xFF, 0xFF });
    const auto& c = Channel().GetMessageCounters();
    const unsigned long xteAt = gcGuidance.GetXteTimestamp();
    millisValue(0);
    assertEqual(gcGuidance.GetXte(), 12);
    assertEqual((uint32_t)xteAt, (uint32_t)4000);
    assertEqual(c.xteNmea2000Outcome[kXteRejectOutOfRange], (uint32_t)1);
    assertEqual(c.xteNmea2000Outcome[kXteRejectNone], (uint32_t)0);
}

// Navigation Terminated is counted under its own reason, not as committed.
test(IsobusGuidanceChannel, nmea2000Xte_navigationTerminatedIsCountedByReason) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0x1C,
            { 0x00, 0x40, 0x7B, 0x00, 0x00, 0x00, 0xFF, 0xFF });
    const auto& c = Channel().GetMessageCounters();
    assertEqual(c.xteNmea2000Outcome[kXteRejectNavigationTerminated], (uint32_t)1);
    assertEqual(c.xteNmea2000Outcome[kXteRejectNone], (uint32_t)0);
}

// ---------------------------------------------------------------------------
// The plough's ISOBUS NAME (#202)
// ---------------------------------------------------------------------------

// ISO 11783-1, industry group 2: device class 2 is Tillage (8 is Root
// Harvesters -- a John Deere registered the plough as a harvester in session
// 12), and in class 2 function 132 is Tillage Machine Control ("control of
// outputs ... for VT or TC control, combines several control functions that
// communicate from the same SA"). The old function 16 is the global Steering
// Controller, steer-by-wire. Source: isobus.net "IG Specific NAME Function",
// archived in NeptuneGPS Documentation/ISOBUS/reference/parameters-csv.
test(IsobusGuidanceChannel, name_isATillageMachineControl) {
    const isobus::NAME name = BuildPloughName();
    assertEqual((int)name.get_industry_group(), 2);
    assertEqual((int)name.get_device_class(), 2);
    assertEqual((int)name.get_function_code(), 132);
}

// The rest of the NAME stays as it was: changing any of it is a change of
// identity for every terminal's stored pools (#45, #162). The identity number
// is the board's own (1 on the host build, which has no fuses).
test(IsobusGuidanceChannel, name_keepsTheRestOfTheIdentity) {
    const isobus::NAME name = BuildPloughName();
    assertTrue(name.get_arbitrary_address_capable());
    assertEqual((int)name.get_manufacturer_code(), 1407);
    assertEqual((long)name.get_identity_number(), (long)IsobusGuidanceChannel::BoardIdentityNumber());
    assertEqual((int)name.get_ecu_instance(), 0);
    assertEqual((int)name.get_function_instance(), 0);
    assertEqual((int)name.get_device_class_instance(), 0);
}

// ---------------------------------------------------------------------------
// Our NAME's identity number (#45)
// ---------------------------------------------------------------------------

// From the board's 24-bit serial: its low 21 bits, the width of the NAME's
// identity field, so the mapping stays traceable by hand.
test(IsobusGuidanceChannel, identityNumber_isTheSerialsLow21Bits) {
    assertEqual(IsobusGuidanceChannel::IdentityNumberFromSerial(1234567UL), (uint32_t)1234567UL);  // under 2^21: unchanged
    assertEqual(IsobusGuidanceChannel::IdentityNumberFromSerial(0xABCDEFUL), (uint32_t)0x0BCDEFUL);
    assertEqual(IsobusGuidanceChannel::IdentityNumberFromSerial(0x1FFFFFUL), (uint32_t)0x1FFFFFUL);
    assertEqual(IsobusGuidanceChannel::IdentityNumberFromSerial(0x200000UL), (uint32_t)0);
}

// Two boards, two NAMEs: the identity a machine passes is the one claimed.
// Teensy Loader shows a fuse serial under 10 000 000 multiplied by 10: the
// Kilverbak 4.0's 17321460 is over 2^24, so it is raw 1732146 shown x10, and
// the rig 4.1's 13249100 is most likely raw 1324910 (the boot log prints the
// raw number). Under 2^21, the identity is the raw serial itself.
test(IsobusGuidanceChannel, buildName_carriesTheIdentityItIsGiven) {
    const isobus::NAME rig       = IsobusGuidanceChannel::BuildName(2, 132, IsobusGuidanceChannel::IdentityNumberFromSerial(1324910UL));
    const isobus::NAME kilverbak = IsobusGuidanceChannel::BuildName(2, 132, IsobusGuidanceChannel::IdentityNumberFromSerial(1732146UL));
    assertEqual((long)rig.get_identity_number(), 1324910L);
    assertEqual((long)kilverbak.get_identity_number(), 1732146L);
    assertTrue(rig.get_full_name() != kilverbak.get_full_name());
}

// ---------------------------------------------------------------------------
// Requests addressed to us (#23)
// ---------------------------------------------------------------------------

// A request for address claim addressed to us must get our address claim and
// nothing else. AgIsoStack's address-claim code answers it with the claim
// (ISO 11783-5); its PGN request protocol, finding no callback for PGN 60928,
// also sent a NACK -- "I don't support address claiming" -- in the same
// millisecond (3 at the session 17 replug, from 0x81). End to end on the fake
// bus: a control function of our own claims 0x3E for real (the claim takes
// ~250 ms of wall-clock time inside AgIsoStack), gets the plough's request
// handlers, and is asked for its claim by 0x2B, the InCommand's inventory
// function that sends exactly this every 2 s.
test(IsobusGuidanceChannel, claimRequest_isAnsweredWithTheClaimAndNoNack) {
    FakeCanPlugin* bus = SharedTestBus();

    isobus::NAME name(0);
    name.set_arbitrary_address_capable(true);
    name.set_industry_group(2);
    name.set_device_class(6);
    name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::RateControl));
    name.set_identity_number(5);
    name.set_manufacturer_code(1407);
    static std::shared_ptr<isobus::InternalControlFunction> icf;
    if (!icf) icf = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0, 0x3E);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!icf->get_address_valid() && std::chrono::steady_clock::now() < deadline) {
        isobus::CANHardwareInterface::update();
    }
    assertTrue(icf->get_address_valid());
    assertEqual((int)icf->get_address(), 0x3E);
    IsobusGuidanceChannel::RegisterRequestHandlers(icf);

    // Straight into the network manager's receive path, as the VT tests'
    // ClaimAddress() does; what we send comes back out on the fake bus.
    // 0x2B claims first, with its NAME from the session 17 capture: AgIsoStack
    // only acknowledges (or NACKs) a request from a control function it knows.
    isobus::CANMessageFrame claim = {};
    claim.identifier      = 0x18EEFF2Bu;
    claim.isExtendedFrame = true;
    claim.dataLength      = 8;
    const std::uint64_t inCommand2B = 0x800081000C206EB1ULL;
    for (int i = 0; i < 8; i++) claim.data[i] = static_cast<std::uint8_t>(inCommand2B >> (8 * i));
    isobus::CANNetworkManager::CANNetwork.process_receive_can_message_frame(claim);
    isobus::CANNetworkManager::CANNetwork.update();

    bus->Clear();
    isobus::CANMessageFrame request = {};
    request.identifier      = 0x18EA3E2Bu;                  // PGN 59904, 0x2B -> 0x3E
    request.isExtendedFrame = true;
    request.dataLength      = 3;
    request.data[0] = 0x00; request.data[1] = 0xEE; request.data[2] = 0x00;   // asks for PGN 60928
    isobus::CANNetworkManager::CANNetwork.process_receive_can_message_frame(request);
    for (int i = 0; i < 50; i++) {
        isobus::CANNetworkManager::CANNetwork.update();
        isobus::CANHardwareInterface::update();
    }

    bool claimed = false, nacked = false;
    for (const auto& frame : bus->tx) {
        if ((frame.identifier & 0xFF) != 0x3E) continue;
        if (((frame.identifier >> 8) & 0xFFFF) == 0xEEFF) claimed = true;
        const bool isAck = ((frame.identifier >> 16) & 0xFF) == 0xE8;
        if (isAck && frame.dataLength >= 8 && frame.data[0] == 0x01 &&
            frame.data[5] == 0x00 && frame.data[6] == 0xEE && frame.data[7] == 0x00) {
            nacked = true;
        }
    }
    assertTrue(claimed);
    assertFalse(nacked);
}

// ---------------------------------------------------------------------------
// Legacy proprietary
// ---------------------------------------------------------------------------

// PGN 65267: latitude and longitude are *unsigned* 32-bit, 1e-7 degree, offset
// -210 degrees. The frame is 52.0 N, 5.0 E. Before #98 phase 3 this path had no
// test at all through the ISOBUS channel.
test(IsobusGuidanceChannel, legacyPosition_commitsFixAndCoordinates) {
    Reset();
    millisValue(1234);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyPosition(), 0x1C,
            { 0x00, 0x07, 0x2A, 0x9C, 0x80, 0x65, 0x26, 0x80 });
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)1234);
    assertNear(gcGuidance.GetLatitude(), 52.0f, 1e-4f);
    assertNear(gcGuidance.GetLongitude(), 5.0f, 1e-4f);
    assertEqual(Channel().GetMessageCounters().positionLegacy, (uint32_t)1);
    millisValue(0);
}

// Same split as the NMEA2000 position, and for the same reason: an
// implausible coordinate must still count as a fix, because the fix age
// drives the plough's HOLD interlock. Raw 0 decodes to -210 degrees.
test(IsobusGuidanceChannel, legacyPosition_implausibleCoordinatesStillCountAsAFix) {
    Reset();
    millisValue(1234);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyPosition(), 0x1C,
            { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 });
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)1234);
    assertNear(gcGuidance.GetLatitude(), 0.0f, 1e-6f);   // untouched
    assertNear(gcGuidance.GetLongitude(), 0.0f, 1e-6f);
    millisValue(0);
}

test(IsobusGuidanceChannel, legacySpeed_skipsNotAvailableFieldsAndKeepsTheRest) {
    Reset();
    // Course 0x2D00/128 = 90 degrees, speed 0xFFFF not available, altitude
    // 0x4F80/8 - 2500 = 44 m.
    Deliver(IsobusGuidanceChannelTestAccess::LegacySpeed(), 0x1C,
            { 0x00, 0x2D, 0xFF, 0xFF, 0x00, 0x00, 0x80, 0x4F });
    assertNear(gcGuidance.GetCourse(), 90.0f, 0.1f);
    assertEqual(gcGuidance.GetVtgTimestamp(), (unsigned long)0);
    assertNear(gcGuidance.GetAltitude(), 44.0f, 0.1f);
    assertEqual(Channel().GetMessageCounters().speedLegacy, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastSpeedLegacySourceAddress, 0x1C);
}

test(IsobusGuidanceChannel, legacySpeed_shortFrameIsCountedButNotDecoded) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::LegacySpeed(), 0x1C, { 0x00, 0x2D, 0x00, 0x02 });
    assertEqual(gcGuidance.GetVtgTimestamp(), (unsigned long)0);
    assertNear(gcGuidance.GetCourse(), 0.0f, 1e-6f);
    assertEqual(Channel().GetMessageCounters().speedLegacy, (uint32_t)1);
}

// PGN 0xFFFF is shared by several manufacturers and several messages. Only
// source address 0x2A carrying selector 0x77 is cross-track error; issues #20
// and #30 are both this filter. A frame from Ag Leader/Raven (0x80) must not
// commit anything, but its raw bytes must still reach the debug readout,
// because deriving that vendor's real layout needs them.
test(IsobusGuidanceChannel, johnDeereXte_commitsOnlyFromSourceAddress0x2A) {
    Reset();
    const std::vector<std::uint8_t> frame = { 0x77, 0x15, 0x00, 0x00, 0x7D, 0x00, 0x00, 0x00 };
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80, frame);
    assertEqual(gcGuidance.GetXte(), 0);                                   // nothing committed
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacySourceAddress, 0x80);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyPayload[0], 0x77);  // diagnostics kept

    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A, frame);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacySourceAddress, 0x2A);
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)2);
}

// The InCommand (0x80) sends its GNSS status on this PGN as selector 0x51 at
// 10 Hz; byte 2 is the fix mode, 2 = RTK fixed. Frames from CANedge sessions
// 57 and 61 (van Mastwijk): byte 2 steps 1 -> 2 at the second the operator
// called "RTK fixed", and stationary position noise is 0.2-0.3 cm with 2 and
// 3-50 cm with 1. It is the only quality source on that bus (no 129029), so
// without it the plough can never leave HOLD there.
test(IsobusGuidanceChannel, agLeaderGnssStatus_fixModeSetsQuality) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80,
            { 0x51, 0x03, 0x02, 0xFF, 0x0B, 0x05, 0x0A, 0xFF });   // RTK fixed
    assertTrue(gcGuidance.IsRtkQuality());
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertEqual(gcGuidance.GetXteTimestamp(), (unsigned long)0);   // no cross-track in it

    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80,
            { 0x51, 0x03, 0x01, 0xFF, 0x0A, 0x05, 0x08, 0xFF });   // converging after a boot
    assertFalse(gcGuidance.IsRtkQuality());
    assertEqual((int)gcGuidance.GetQuality(), 1);

    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80,
            { 0x51, 0x01, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF });   // display booting
    assertEqual((int)gcGuidance.GetQuality(), 0);
    assertEqual(Channel().GetMessageCounters().agLeaderGnssStatus, (uint32_t)3);
    assertEqual((int)Channel().GetMessageCounters().lastAgLeaderGnssFixMode, 0);
}

// Selector 0x51 means this only from the InCommand; from anyone else, or with
// another selector from 0x80, the stored quality stays as it was.
test(IsobusGuidanceChannel, agLeaderGnssStatus_onlySelector0x51From0x80) {
    Reset();
    gcGuidance.SetQuality(4);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x51, 0x03, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF });
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80,
            { 0x52, 0x03, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF });
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertEqual(Channel().GetMessageCounters().agLeaderGnssStatus, (uint32_t)0);
}

// Session 18's D4: on the InCommand rig the plough stayed in HOLD with RTK
// fixed. Position and speed came from 0x80's 65267/65256 and the XTE from the
// lightbar channel, but nothing set the quality. These are the rig's own frames
// while driving (session 61, 10:11): 53.442 N 6.755 E, 2.08 km/h.
test(IsobusGuidanceChannel, agLeaderRig_readyToSteerWithGnssStatus) {
    Reset();
    millisValue(10000);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyPosition(), 0x80,
            { 0x57, 0x17, 0x06, 0x9D, 0xCC, 0x42, 0x32, 0x81 });
    Deliver(IsobusGuidanceChannelTestAccess::LegacySpeed(), 0x80,
            { 0x35, 0x96, 0x14, 0x02, 0xFF, 0xFF, 0x2A, 0x4E });
    gcGuidance.SetXte(-46);                                         // as IsobusLightbarChannel commits it
    assertTrue(SpeedReadyToSteer(gcGuidance));
    assertFalse(GpsReadyToSteer(gcGuidance, millis()));             // no quality yet: HOLD

    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x80,
            { 0x51, 0x03, 0x02, 0xFF, 0x0B, 0x05, 0x0A, 0xFF });
    assertTrue(GpsReadyToSteer(gcGuidance, millis()));
    millisValue(0);
}

// Source address 0x2A also sends other messages under this PGN, 0x92 at 1 Hz
// among them. Running those through the XTE decode is what produced a
// +162.87 m error on a rig (#30).
test(IsobusGuidanceChannel, johnDeereXte_otherSelectorsFromTheSameSenderAreIgnored) {
    Reset();
    gcGuidance.SetXte(42, 4);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x92, 0x15, 0x00, 0x00, 0xFF, 0x7F, 0x00, 0x00 });
    assertEqual(gcGuidance.GetXte(), 42);   // untouched
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyPayload[0], 0x92);
}

test(IsobusGuidanceChannel, johnDeereXte_shortFrameIsCountedAndNothingElse) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A, { 0x77, 0x15, 0x00 });
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)1);
    assertEqual(Channel().GetMessageCounters().lastXteJohnDeereLegacyPayloadMs, (uint32_t)0);
}

// The tests above use frames that decode to 0 cm, which cannot tell
// "committed 0" from "committed nothing", and none reads the quality back.
// This is a real session-8 frame (the #20 closing analysis): raw word
// 0x7D16 = 32022 -> 11 cm, negated to -11 since #304, and byte 1 = 0x15, whose high nibble 1 means RTK
// quality 4.
test(IsobusGuidanceChannel, johnDeereXte_commitsValueAndRtkQuality) {
    Reset();
    millisValue(1234);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x77, 0x15, 0x10, 0x16, 0x7D, 0x3F, 0x89, 0xFF });
    assertEqual(gcGuidance.GetXte(), -11);
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertEqual(gcGuidance.GetXteTimestamp(), (unsigned long)1234);
    millisValue(0);
}

// The other sign from the same session (raw 0x7CD6 = 31958 -> +21 cm since #304), with
// byte 1's high nibble changed to 0 so the quality branch reads 0. Quality is
// primed to 4 first, so the assert proves it is written, not merely left.
test(IsobusGuidanceChannel, johnDeereXte_commitsTheOtherSignAndNonRtkQuality) {
    Reset();
    gcGuidance.SetXte(0, 4);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x77, 0x05, 0x10, 0xD6, 0x7C, 0x59, 0x89, 0xFF });
    assertEqual(gcGuidance.GetXte(), 21);
    assertEqual((int)gcGuidance.GetQuality(), 0);
}

// PGN 0xFFFF is busy: on the John Deere rig 0xF0 alone sends ~64 frames/s of
// it (session 11). The decoder only captures raw bytes from the senders it
// recognises (0x2A, and Ag Leader's 0x80 for #20), so a frame from anyone else
// must not overwrite the capture with an empty placeholder -- which is what
// the dump's all-zero "full payload" was (#153).
test(IsobusGuidanceChannel, johnDeereXte_otherSendersDoNotOverwriteTheRawCapture) {
    Reset();
    millisValue(1000);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x77, 0x15, 0x10, 0x16, 0x7D, 0x3F, 0x89, 0xFF });
    millisValue(1100);
    // A real 0xF0 frame shape from log 30: selector 0x55, never all zeros.
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0xF0,
            { 0x55, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 });
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyPayload[0], 0x77);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyPayload[4], 0x7D);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyRawWord, 0x7D16);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyRawByte1, 0x15);
    assertEqual(Channel().GetMessageCounters().lastXteJohnDeereLegacyPayloadMs, (uint32_t)1000);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacyPayloadSourceAddress, 0x2A);
    // The all-senders fields still follow every frame.
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)2);
    assertEqual((int)Channel().GetMessageCounters().lastXteJohnDeereLegacySourceAddress, 0xF0);
    millisValue(0);
}

// The carrier count answers "is the cross-track feed alive?", which the
// all-senders count cannot: a frame from 0x2A with another selector, or from
// another sender entirely, must not move it.
test(IsobusGuidanceChannel, johnDeereXte_carrierCountsOnlyFramesThatDecodedToXte) {
    Reset();
    millisValue(500);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x77, 0x15, 0x10, 0x16, 0x7D, 0x3F, 0x89, 0xFF });   // XTE
    millisValue(600);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x92, 0x15, 0x00, 0x00, 0xFF, 0x7F, 0x00, 0x00 });   // 0x2A, other selector
    millisValue(700);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0xF0,
            { 0x55, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 });   // another sender
    assertEqual(Channel().GetMessageCounters().xteJohnDeereCarrier, (uint32_t)1);
    assertEqual(Channel().GetMessageCounters().lastXteJohnDeereCarrierMs, (uint32_t)500);
    assertEqual(Channel().GetMessageCounters().xteJohnDeereLegacy, (uint32_t)3);
    millisValue(0);
}

test(IsobusGuidanceChannel, trimbleXte_recordsItsSourceAddress) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteTrimble(), 0xAA,
            { 0x02, 0x00, 0x00, 0x80, 0x3F, 0x07, 0x00, 0x00 });
    assertEqual(Channel().GetMessageCounters().xteTrimbleLegacy, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastXteTrimbleLegacySourceAddress, 0xAA);
}

// Bytes 1-4 are a big-endian IEEE float in metres. The frame above has them
// as 00 00 80 3F, a denormal -- 0 cm -- so it pins nothing about the commit.
// 0x3E800000 is exactly 0.25 m and 0xBF000000 exactly -0.5 m, so the x100
// truncation cannot blur either.
test(IsobusGuidanceChannel, trimbleXte_commitsValueWithRtkQuality) {
    Reset();
    millisValue(1234);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteTrimble(), 0xAA,
            { 0x02, 0x3E, 0x80, 0x00, 0x00, 0x07, 0x00, 0x00 });
    assertEqual(gcGuidance.GetXte(), 25);
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertEqual(gcGuidance.GetXteTimestamp(), (unsigned long)1234);

    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteTrimble(), 0xAA,
            { 0x02, 0xBF, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00 });
    assertEqual(gcGuidance.GetXte(), -50);
    millisValue(0);
}

// Only selector 2 with byte 5 = 7, and only from 0xAA, is cross-track error.
test(IsobusGuidanceChannel, trimbleXte_wrongSelectorOrSenderCommitsNothing) {
    Reset();
    gcGuidance.SetXte(42, 4);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteTrimble(), 0xAA,
            { 0x02, 0x3E, 0x80, 0x00, 0x00, 0x06, 0x00, 0x00 });   // byte 5 != 7
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteTrimble(), 0x1C,
            { 0x02, 0x3E, 0x80, 0x00, 0x00, 0x07, 0x00, 0x00 });   // not 0xAA
    assertEqual(gcGuidance.GetXte(), 42);
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertEqual(Channel().GetMessageCounters().xteTrimbleLegacy, (uint32_t)2);
}

// ---------------------------------------------------------------------------
// PGN 129029 GNSS Position Data -- the fast-packet callback
// ---------------------------------------------------------------------------

// This is the only callback that commits GNSS quality from an NMEA2000 message,
// and so the one that can let IsRtkQuality() go true and the plough leave HOLD
// on a rig without the John Deere or Trimble legacy XTE. No rig visited so far
// sends 129029 at all (session 11 confirmed it again), so until these tests it
// had never executed anywhere. The decoder is covered in
// test_IsobusPgnDecode.cpp; these pin what the callback commits. Frames are the
// same spec-built fixtures (Groningen test site), not captures.
namespace {
std::vector<std::uint8_t> GnssFrame(std::uint8_t byte31) {
    // byte 31: high nibble = method (4 = RTK fixed, 0 = no fix, 0xF = n/a),
    // low nibble = type of system.
    return { 0x2A, 0xE1, 0x50, 0x00, 0x51, 0x25, 0x02, 0x40, 0x50, 0x5F, 0x7F, 0xF7, 0x12, 0x6A, 0x07,
             0x00, 0x8E, 0xF0, 0x4A, 0x38, 0xC3, 0xEE, 0x00, 0x90, 0xD9, 0x40, 0x00, 0x00, 0x00, 0x00,
             0x00, byte31, 0xFC, 0x12, 0x55, 0x00, 0x96, 0x00, 0xCC, 0x10, 0x00, 0x00, 0x00 };
}
}  // namespace

test(IsobusGuidanceChannel, gnssPositionData_rtkFixed_commitsFixPositionAltitudeAndQuality) {
    Reset();
    millisValue(1234);
    Deliver(IsobusGuidanceChannelTestAccess::GnssPositionData(), 0x1C, GnssFrame(0x40));
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)1234);
    assertNear(gcGuidance.GetLatitude(), 53.426036f, 1e-4f);
    assertNear(gcGuidance.GetLongitude(), 6.7205691f, 1e-4f);
    assertNear(gcGuidance.GetAltitude(), 4.25f, 0.01f);
    assertEqual((int)gcGuidance.GetQuality(), 4);
    assertTrue(gcGuidance.IsRtkQuality());
    assertEqual(Channel().GetMessageCounters().gnssPositionData, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastGnssMethod, 4);
    assertEqual((int)Channel().GetMessageCounters().lastGnssSvCount, 18);
    millisValue(0);
}

// The safety property: a receiver saying "no fix" (method 0) must drop the RTK
// quality, so the interlock puts the plough back in HOLD rather than keeping a
// stale 4.
test(IsobusGuidanceChannel, gnssPositionData_lostFix_dropsRtkQuality) {
    Reset();
    gcGuidance.SetQuality(4);
    assertTrue(gcGuidance.IsRtkQuality());
    Deliver(IsobusGuidanceChannelTestAccess::GnssPositionData(), 0x1C, GnssFrame(0x00));
    assertEqual((int)gcGuidance.GetQuality(), 0);
    assertFalse(gcGuidance.IsRtkQuality());
}

// "Not available" (method 0xF) is no RTK statement, so it must not leave an old
// quality 4 standing while this same frame keeps the fix age fresh -- that
// could hold the plough in AUTO on a claim nothing confirms any more. Owner's
// decision on #98: treat it as not-RTK.
test(IsobusGuidanceChannel, gnssPositionData_methodNotAvailable_isNotRtk) {
    Reset();
    gcGuidance.SetQuality(4);
    assertTrue(gcGuidance.IsRtkQuality());
    Deliver(IsobusGuidanceChannelTestAccess::GnssPositionData(), 0x1C, GnssFrame(0xF0));
    assertFalse(gcGuidance.IsRtkQuality());
    assertEqual((int)gcGuidance.GetQuality(), 0);
    // The diagnostic still says what the receiver actually sent.
    assertEqual((int)Channel().GetMessageCounters().lastGnssMethod, 0x0F);
}

// Same split as every other position path: an implausible coordinate must not
// cost the fix, because the fix age drives the HOLD interlock. Latitude here
// is 95 degrees.
test(IsobusGuidanceChannel, gnssPositionData_implausibleCoordinatesStillCountAsAFix) {
    Reset();
    millisValue(1234);
    std::vector<std::uint8_t> frame = GnssFrame(0x40);
    const std::uint8_t lat95[8] = { 0x00, 0x00, 0x9F, 0x78, 0xF7, 0x13, 0x2F, 0x0D };
    for (int i = 0; i < 8; i++) frame[7 + i] = lat95[i];
    Deliver(IsobusGuidanceChannelTestAccess::GnssPositionData(), 0x1C, frame);
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)1234);
    assertNear(gcGuidance.GetLatitude(), 0.0f, 1e-6f);   // untouched
    assertNear(gcGuidance.GetLongitude(), 0.0f, 1e-6f);
    millisValue(0);
}

// 129029 is 43 bytes; anything shorter is counted and otherwise ignored.
test(IsobusGuidanceChannel, gnssPositionData_shortFrameIsCountedAndCommitsNothing) {
    Reset();
    millisValue(1234);
    gcGuidance.SetQuality(4);
    std::vector<std::uint8_t> frame = GnssFrame(0x00);
    frame.pop_back();   // 42 bytes
    Deliver(IsobusGuidanceChannelTestAccess::GnssPositionData(), 0x1C, frame);
    assertEqual(Channel().GetMessageCounters().gnssPositionData, (uint32_t)1);
    assertEqual(gcGuidance.GetGgaTimestamp(), (unsigned long)0);
    assertEqual((int)gcGuidance.GetQuality(), 4);   // the method-0 byte was never read
    millisValue(0);
}

// ---------------------------------------------------------------------------
// Re-requesting the guidance PGNs (#153)
// ---------------------------------------------------------------------------

// The retry interval is 10 s: a family counts as arriving if it produced a
// committed message within the last 10 s.
test(IsobusGuidanceChannel, retry_nothingYet_requestsOncePaced) {
    assertTrue(IsobusGuidanceChannel::NeedsGuidanceRequest(10000, 0, 0, 0, 0));
    assertFalse(IsobusGuidanceChannel::NeedsGuidanceRequest(5000, 0, 0, 0, 0));      // paced
    assertFalse(IsobusGuidanceChannel::NeedsGuidanceRequest(25000, 20000, 0, 0, 0)); // asked 5 s ago
}

test(IsobusGuidanceChannel, retry_allArriving_asksNothing) {
    assertFalse(IsobusGuidanceChannel::NeedsGuidanceRequest(30000, 0, 29000, 29500, 29900));
}

// Any one family missing is enough, and "missing" includes one that stopped:
// a receiver rebooting mid-session may need asking again.
test(IsobusGuidanceChannel, retry_oneFamilyStale_requests) {
    assertTrue(IsobusGuidanceChannel::NeedsGuidanceRequest(30000, 0, 29000, 29500, 0));      // no XTE ever
    assertTrue(IsobusGuidanceChannel::NeedsGuidanceRequest(30000, 0, 29000, 29500, 15000));  // XTE stopped
    assertTrue(IsobusGuidanceChannel::NeedsGuidanceRequest(30000, 0, 5000, 29500, 29900));   // position stopped
}

// The #153 regression, end to end through the callbacks: another sender's
// traffic on PGN 0xFFFF must not count as the cross-track feed arriving. It
// used to -- the retry keyed off the all-senders counter.
test(IsobusGuidanceChannel, retry_otherTrafficOnXtePgns_isNotXte) {
    Reset();
    // Commit at t = 1 s and ask at t = 10.5 s, so everything committed is
    // fresh. The mocked clock stays under AUnit's 10 s test timeout, which
    // runs on that same clock: a failing assert must not leave it far ahead,
    // or every later test reports a timeout instead of its own result.
    millisValue(1000);
    gcGuidance.NoteGgaFixReceived();
    gcGuidance.SetSpeedKnots(2.0f);
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0xF0,
            { 0x55, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 });
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x92, 0x15, 0x00, 0x00, 0xFF, 0x7F, 0x00, 0x00 });    // 0x2A, not XTE
    assertTrue(IsobusGuidanceChannel::NeedsGuidanceRequest(10500, 0, gcGuidance.GetGgaTimestamp(),
               gcGuidance.GetVtgTimestamp(), gcGuidance.GetXteTimestamp()));

    // A real cross-track frame is what satisfies it.
    Deliver(IsobusGuidanceChannelTestAccess::LegacyXteJohnDeere(), 0x2A,
            { 0x77, 0x15, 0x10, 0x16, 0x7D, 0x3F, 0x89, 0xFF });
    assertFalse(IsobusGuidanceChannel::NeedsGuidanceRequest(10500, 0, gcGuidance.GetGgaTimestamp(),
                gcGuidance.GetVtgTimestamp(), gcGuidance.GetXteTimestamp()));
    millisValue(0);
}

// ---------------------------------------------------------------------------
// All Implement Stop -- the safety path
// ---------------------------------------------------------------------------

// The state is two bits in byte 7, not a byte of its own: 00 stop, 01 permit,
// 10 error, 11 not available. The rest of the frame is padding.
namespace {
std::vector<std::uint8_t> AisoFrame(std::uint8_t state) {
    return { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, static_cast<std::uint8_t>(0xFC | (state & 0x03)) };
}
}  // namespace

test(IsobusGuidanceChannel, allImplementStop_stopRequestedStopsThePlough) {
    Reset();
    // Drive the plough first, so Stop() has something to undo.
    gcImplement->Wider(200);
    assertEqual(digitalWriteValue(OUTPUT_WIDE_2), HIGH);

    millisValue(4000);
    Deliver(IsobusGuidanceChannelTestAccess::AllImplementStop(), 0xF0, AisoFrame(0));
    assertEqual(digitalWriteValue(OUTPUT_WIDE_2), LOW);      // the safety path ran
    assertEqual(digitalWriteValue(OUTPUT_NARROW_2), LOW);
    assertEqual(Channel().GetMessageCounters().allImplementStop, (uint32_t)1);
    assertEqual(Channel().GetMessageCounters().lastAllImplementStopMs, (unsigned long)4000);
    assertEqual((int)Channel().GetMessageCounters().lastAllImplementStopState, 0);
    millisValue(0);
}

// AISO is a roughly 1 Hz broadcast and most frames carry Permit. Treating any
// state but 00 as a stop would halt the plough on routine traffic.
test(IsobusGuidanceChannel, allImplementStop_permittedStateIsRecordedButStopsNothing) {
    Reset();
    gcImplement->Wider(200);
    millisValue(5000);
    Deliver(IsobusGuidanceChannelTestAccess::AllImplementStop(), 0xF0, AisoFrame(1));
    assertEqual(digitalWriteValue(OUTPUT_WIDE_2), HIGH);       // still driving
    assertEqual(Channel().GetMessageCounters().allImplementStop, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastAllImplementStopState, 1);
    assertEqual(Channel().GetMessageCounters().lastAllImplementStopMs, (unsigned long)0);
    gcImplement->Stop();
    millisValue(0);
}

test(IsobusGuidanceChannel, allImplementStop_notAvailableStopsNothingEither) {
    Reset();
    gcImplement->Wider(200);
    millisValue(6000);
    Deliver(IsobusGuidanceChannelTestAccess::AllImplementStop(), 0xF0, AisoFrame(3));
    assertEqual(digitalWriteValue(OUTPUT_WIDE_2), HIGH);
    assertEqual((int)Channel().GetMessageCounters().lastAllImplementStopState, 3);
    assertEqual(Channel().GetMessageCounters().lastAllImplementStopMs, (unsigned long)0);
    gcImplement->Stop();
    millisValue(0);
}

test(IsobusGuidanceChannel, allImplementStop_shortFrameRecordsNoState) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::AllImplementStop(), 0xF0, {});
    assertEqual(Channel().GetMessageCounters().allImplementStop, (uint32_t)1);
    assertEqual((int)Channel().GetMessageCounters().lastAllImplementStopState, 0xFF);
}

// ---------------------------------------------------------------------------
// Counters
// ---------------------------------------------------------------------------

test(IsobusGuidanceChannel, counters_totalAddsUpAndResets) {
    Reset();
    Deliver(IsobusGuidanceChannelTestAccess::XteNmea2000(), 0x1C,
            { 0x00, 0x00, 0x7B, 0x00, 0x00, 0x00, 0xFF, 0xFF });
    Deliver(IsobusGuidanceChannelTestAccess::SpeedNmea2000(), 0x1C,
            { 0x00, 0x00, 0x5C, 0x3D, 0x67, 0x00, 0xFF, 0xFF });
    Deliver(IsobusGuidanceChannelTestAccess::AllImplementStop(), 0xF0, AisoFrame(1));
    assertEqual(Channel().GetMessageCounters().Total(), (uint32_t)3);

    Channel().ResetMessageCounters();
    assertEqual(Channel().GetMessageCounters().Total(), (uint32_t)0);
    assertEqual((int)Channel().GetMessageCounters().lastAllImplementStopState, 0xFF);
}

#endif  // ISOBUS

// #248: without threads (Arduino, and this native build) the stack used to
// take ONE frame off the CAN driver per CANHardwareInterface::update(), and
// the plough calls update() once per loop pass. The bus brings bursts of 7
// frames in 4 ms (the lightbar plus the 1200's GNSS group, 10 Hz); the
// Teensy's driver holds 4, so a loop pass longer than ~1.4 ms during a burst
// lost frames, and when the lost one was the VT's answer the VT client waited
// out its 1.5 s timeout. One update must drain everything the driver holds.
test(IsobusGuidanceChannel, canReceive_oneUpdateReadsEveryQueuedFrame) {
    FakeCanPlugin* bus = SharedTestBus();
    bus->Clear();
    const std::uint8_t d[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    for (int i = 0; i < 10; i++) bus->Feed(0x18FEF100u, d, 8);   // PGN 65265 from 0x00: nobody listens
    isobus::CANHardwareInterface::update();
    assertEqual((int)bus->GetReadCount(), 10);
    bus->Clear();
}
