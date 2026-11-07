// =====================================================================================
//  Display side of the UART link to the RadioCore board.
//
//  Inbound : track/playback state, volume-overlay events, forwarded knob events, SLEEP.
//  Outbound: HELLO (on boot / while offline), the UI mode (on change + heartbeat) and
//            touch commands (play/pause).
// =====================================================================================
#pragma once

#include <Arduino.h>

struct CoreState
{
    bool connected = false; // phone connected over A2DP
    bool playing = false;
    uint8_t volume = 64; // 0..127
    String title;
    String artist;
};

void coreLinkBegin();
void coreLinkUpdate(); // call every loop()

bool coreLinkOnline(); // a frame arrived from the core within LINK_OFFLINE_MS
const CoreState &coreLinkState();

void coreLinkSendMode(uint8_t mode); // LINK_MODE_*
void coreLinkSendCmd(uint8_t cmd);   // LINK_CMD_*
