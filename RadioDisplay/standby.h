// =====================================================================================
//  Display-board standby. The core board is the sleep/wake master:
//    - it sends SLEEP over the link -> we blank, latch the backlight off, sleep the panel,
//      hold touch in reset, and deep-sleep;
//    - it wakes us by pulling our link RX pin (GPIO20) LOW for ~20 ms (ext1 wake).
//  We also standby on our own if the core goes silent for LINK_LOST_SLEEP_MS.
//  If the line is being held low when we go to sleep (PC on the "USB" Type-C port, or the
//  core wired but unpowered), we wake when it goes high instead, so we can't boot-loop.
// =====================================================================================
#pragma once

void standbyEnter();       // does not return
bool standbyWokeByLink();  // this boot was a wake from standby (ext1 on the link RX pin)
