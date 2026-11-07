// =====================================================================================
//  Thread-safe snapshot of the current track / playback state.
//  Written from the Bluetooth stack task (core 0) and read from the loop task (core 1),
//  which forwards it to the display board. Guarded by a FreeRTOS mutex.
// =====================================================================================
#pragma once

#include <Arduino.h>

struct TrackInfo
{
    String title;
    String artist;
    String album;
    bool playing = false;
    bool connected = false;
    uint8_t volume = 64; // 0..127 (AVRCP absolute volume)
};

void trackStateInit();

// Producers (called from BT callbacks / controls)
void trackSetField(uint8_t avrcId, const char *text); // AVRC metadata attribute
void trackSetPlaying(bool playing);
void trackSetConnected(bool connected);
void trackSetVolume(uint8_t volume);

// Consumer (called from the loop task) - returns a consistent copy
TrackInfo trackGetCopy();

// Bumped by every producer call. Lets the display link detect changes cheaply without
// copying the strings every loop.
uint32_t trackRevision();
