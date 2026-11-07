// =====================================================================================
//  Bluetooth A2DP audio implementation (pschatzmann ESP32-A2DP + AudioTools).
// =====================================================================================
#include "audio_bt.h"
#include "config.h"
#include "track_state.h"

#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

static I2SStream i2s;
static BluetoothA2DPSink a2dp(i2s);
static bool s_started = false; // a2dp.start() has run (the ACC boot gate can sleep before it)

// ---- Serial troubleshooting helpers -------------------------------------------------
static const char *connStateName(esp_a2d_connection_state_t s)
{
    switch (s)
    {
    case ESP_A2D_CONNECTION_STATE_DISCONNECTED:  return "DISCONNECTED";
    case ESP_A2D_CONNECTION_STATE_CONNECTING:    return "CONNECTING";
    case ESP_A2D_CONNECTION_STATE_CONNECTED:     return "CONNECTED";
    case ESP_A2D_CONNECTION_STATE_DISCONNECTING: return "DISCONNECTING";
    default:                                     return "UNKNOWN";
    }
}

// Fires on the BT task for every A2DP audio packet. A once-per-second heartbeat here is
// the fastest way to confirm the phone is actually streaming PCM into the I2S/DAC path:
// if you see "connection: CONNECTED" + "play status: PLAYING" but NO streaming line, the
// phone isn't sending audio. If you DO see it but hear nothing, the fault is downstream
// (DAC mute/SCK pins, wiring, jack, or amp).
static void onAudioDataReceived()
{
    static uint32_t pkts = 0;
    static uint32_t lastLog = 0;
    pkts++;
    uint32_t now = millis();
    if (now - lastLog >= 1000)
    {
        Serial.printf("[BT] audio streaming: %lu pkts/s\n", (unsigned long)pkts);
        pkts = 0;
        lastLog = now;
    }
}

// ---- Bluetooth stack callbacks (run on the BT task) ---------------------------------
static void onMetadata(uint8_t id, const uint8_t *text)
{
    Serial.printf("[BT] metadata id=0x%02X: %s\n", id, reinterpret_cast<const char *>(text));
    trackSetField(id, reinterpret_cast<const char *>(text));
}

static void onConnectionStateChanged(esp_a2d_connection_state_t state, void *)
{
    Serial.printf("[BT] connection: %s\n", connStateName(state));
    trackSetConnected(state == ESP_A2D_CONNECTION_STATE_CONNECTED);
}

static void onPlayStatusChanged(esp_avrc_playback_stat_t status)
{
    Serial.printf("[BT] play status: %s\n",
                  status == ESP_AVRC_PLAYBACK_PLAYING ? "PLAYING" : "PAUSED/STOPPED");
    trackSetPlaying(status == ESP_AVRC_PLAYBACK_PLAYING);
}

// ---- Public API ----------------------------------------------------------------------
void audioBtBegin()
{
    auto cfg = i2s.defaultConfig();
    cfg.pin_bck = PIN_DAC_BCK;
    cfg.pin_ws = PIN_DAC_WS;
    cfg.pin_data = PIN_DAC_DIN;
    cfg.sample_rate = 44100;
    cfg.bits_per_sample = 16;
    cfg.channels = 2;
    i2s.begin(cfg);

    Serial.printf("[BT] I2S start: BCK=%d WS=%d DATA=%d @ %luHz %d-bit %dch\n",
                  PIN_DAC_BCK, PIN_DAC_WS, PIN_DAC_DIN, 44100UL, 16, 2);

    // Ask for the metadata we care about before starting.
    a2dp.set_avrc_metadata_callback(onMetadata);
    a2dp.set_avrc_metadata_attribute_mask(
        ESP_AVRC_MD_ATTR_TITLE | ESP_AVRC_MD_ATTR_ARTIST | ESP_AVRC_MD_ATTR_ALBUM);
    a2dp.set_on_connection_state_changed(onConnectionStateChanged);
    a2dp.set_avrc_rn_playstatus_callback(onPlayStatusChanged);
    a2dp.set_on_data_received(onAudioDataReceived);
    a2dp.set_auto_reconnect(true);

    a2dp.start(const_cast<char *>(BT_DEVICE_NAME));
    s_started = true;

    // Apply the stored volume once the stack is up.
    uint8_t v0 = trackGetCopy().volume;
    a2dp.set_volume(v0);
    Serial.printf("[BT] started as \"%s\", initial volume=%u/%d\n", BT_DEVICE_NAME, v0, VOL_MAX);
}

void audioBtAdjustVolume(int delta)
{
    int v = static_cast<int>(trackGetCopy().volume) + delta;
    if (v < 0)
        v = 0;
    if (v > VOL_MAX)
        v = VOL_MAX;
    a2dp.set_volume(static_cast<uint8_t>(v));
    trackSetVolume(static_cast<uint8_t>(v));
    Serial.printf("[BT] volume -> %d/%d (delta %+d)\n", v, VOL_MAX, delta);
}

void audioBtNext()
{
    Serial.println("[BT] transport: next");
    a2dp.next();
}
void audioBtPrev()
{
    Serial.println("[BT] transport: prev");
    a2dp.previous();
}

void audioBtTogglePlayPause()
{
    TrackInfo t = trackGetCopy();
    Serial.printf("[BT] transport: %s\n", t.playing ? "pause" : "play");
    if (t.playing)
        a2dp.pause();
    else
        a2dp.play();
    trackSetPlaying(!t.playing); // optimistic; corrected by the play-status callback
}

void audioBtDisconnect()
{
    if (!s_started)
        return; // boot-gate standby: the BT stack was never started
    Serial.println("[BT] disconnect");
    a2dp.disconnect();
}

uint8_t audioBtGetVolume() { return trackGetCopy().volume; }
