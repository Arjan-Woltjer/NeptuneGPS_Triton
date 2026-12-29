/*
  SerialGuidanceChannel - NMEA/Trimble/CAN-over-serial guidance data acquisition
  Based on work by Maarten Lamers and Mikal Hart.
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
#include "SerialGuidanceChannel.hpp"

#include <string.h>

namespace triton
{

SerialGuidanceChannel::SerialGuidanceChannel(Stream* serialDebug, HardwareSerial* serialGps, GuidanceSource* guidance)
    : serialDebug(serialDebug), serialGps(serialGps), guidance(guidance) {
#ifdef DEBUG
    serialDebug->println("-------------------------------");
    serialDebug->println("Initialising GPS");
    serialDebug->println("-------------------------------");
    rawEcho = true;
#endif

    parsers[0] = &nmeaParser;
    parsers[1] = &canSerialParser;
    activeParse = nullptr;
    // term/termNumber/termOffset/parity/isChecksumTerm and the
    // sentence-tap buffers carry default member initializers in the header
    // instead of being assigned here.
}

bool SerialGuidanceChannel::Update() {
    // Unsigned deliberately: a plain char is signed on some targets, and byte
    // 191 (a Trimble packet's id) would then never compare equal.
    uint8_t c;
    bool validSentence = false;

    while (serialGps->available()) {
        c = uint8_t(serialGps->read());
        if (rawEcho && serialDebug) serialDebug->write(c);

        // Sentence tap, independent of the parser below.
        if (c == '$' || c == '@' || c == 191) {
            rawLen = 0;
        }
        if (c == '\n' || c == '\r') {
            if (rawLen > 0) {
                memcpy(lastSentence, rawSentence, rawLen);
                lastSentence[rawLen] = '\0';
                sentenceSeq++;
                rawLen = 0;
                if (sentenceTap) sentenceTap(sentenceTapContext, lastSentence);
            }
        } else if (c >= 32 && c < 127 && rawLen < kMaxSentence) {
            rawSentence[rawLen++] = (char)c;
        }

        // Trimble packets, independent of the sentences below: the same bytes
        // go to both, because the display's NMEA sentences come in packets too.
        if (trimbleFrame.Push(c) && commitTrimbleText()) validSentence = true;

        switch (c) {
            // Start of a sentence. '@' and 191 start a Trimble packet, which
            // ends whatever sentence was still open.
            case '$':
            case '@':
            case 191:
                termNumber = 0;
                termOffset = 0;
                parity = 0;
                activeParse = nullptr;
                isChecksumTerm = false;
                break;

            // Never part of a sentence
            case 20:
            case 0:
                break;

            // Term separators -- commit the current term to the active parser
            case ',':
                // Comma is a term separator and part of the parity calculation (fall through)
                parity ^= c;
                // fall through
            case ':':
            case '*':
            case '\r':
            case '\n':
                term[termOffset] = '\0';
                if (dispatchTerm()) validSentence = true;
                termNumber++;
                termOffset = 0;
                isChecksumTerm = (c == '*');
                break;

            // A space is an ordinary character here: "ANTENNA OPEN" in the
            // ATGM336H's $GPTXT needs it in the term and in the checksum
            // (NeptuneGPS_Triton#61 case 7).
            default:
                if (termOffset < sizeof(term) - 1)
                    term[termOffset++] = c;
                if (!isChecksumTerm) parity ^= c;
                break;
        }
    }
    return validSentence;
}

void SerialGuidanceChannel::ApplyBaudrate(long baud) {
    if (serialGps == nullptr || baud <= 0) return;
#if defined(ESP32)
    // Keeps the pins main.cpp assigned; end()/begin() would need them again.
    serialGps->updateBaudRate((unsigned long)baud);
#else
    serialGps->end();
    serialGps->begin((unsigned long)baud);
#endif
    // A partial sentence read at the old rate is garbage; start clean.
    termNumber  = 0;
    termOffset  = 0;
    rawLen      = 0;
    activeParse = nullptr;
    isChecksumTerm = false;
    trimbleFrame.Reset();
}

// Route the current null-terminated term to the active parser.
// Returns true when a valid sentence was just committed to state.
bool SerialGuidanceChannel::dispatchTerm() {
    if (isChecksumTerm) {
        if (!activeParse) {
            return false;
        }

        if (GpsParser::termIsHex(term, 2) &&
            (GpsParser::hexToInt(term[0]) << 4) + GpsParser::hexToInt(term[1]) == parity) {
            activeParse->commitTo(guidance);
            return true;
        }
        return false;
    }

    if (termNumber == 0) {
        // First term of a new sentence: find which parser claims it
        activeParse = nullptr;
        for (GpsParser* parser : parsers) {
            if (parser->claimsSentenceType(term)) {
                activeParse = parser;
                break;
            }
        }
        return false;
    }

    if (activeParse && term[0] != '\0') {
        activeParse->parseTerm(termNumber, term);
    }
    return false;
}

// "ROXTE: 1.0188": a name, a colon and a value.
bool SerialGuidanceChannel::commitTrimbleText() {
    char* const name  = trimbleFrame.Text();
    char*       value = strpbrk(name, ":,");
    if (value == nullptr) return false;
    *value++ = '\0';
    while (*value == ' ') value++;

    if (!trimbleParser.claimsSentenceType(name)) return false;
    trimbleParser.parseTerm(1, value);
    trimbleParser.commitTo(guidance);
    return true;
}

}  // namespace triton
