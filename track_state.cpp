// =====================================================================================
//  Thread-safe track/playback state implementation.
// =====================================================================================
#include "track_state.h"
#include "config.h"
#include <esp_avrc_api.h>

static TrackInfo s_info;
static SemaphoreHandle_t s_mtx = nullptr;

static inline void lock()
{
    if (s_mtx)
        xSemaphoreTake(s_mtx, portMAX_DELAY);
}
static inline void unlock()
{
    if (s_mtx)
        xSemaphoreGive(s_mtx);
}

void trackStateInit()
{
    s_mtx = xSemaphoreCreateMutex();
    s_info.volume = VOL_START;
}

void trackSetField(uint8_t avrcId, const char *text)
{
    if (!text)
        return;
    lock();
    switch (avrcId)
    {
    case ESP_AVRC_MD_ATTR_TITLE:
        s_info.title = text;
        break;
    case ESP_AVRC_MD_ATTR_ARTIST:
        s_info.artist = text;
        break;
    case ESP_AVRC_MD_ATTR_ALBUM:
        s_info.album = text;
        break;
    default:
        break;
    }
    unlock();
}

void trackSetPlaying(bool playing)
{
    lock();
    s_info.playing = playing;
    unlock();
}

void trackSetConnected(bool connected)
{
    lock();
    s_info.connected = connected;
    if (!connected)
    { // clear stale metadata when the phone drops
        s_info.title = "";
        s_info.artist = "";
        s_info.album = "";
        s_info.playing = false;
    }
    unlock();
}

void trackSetVolume(uint8_t volume)
{
    lock();
    s_info.volume = volume;
    unlock();
}

TrackInfo trackGetCopy()
{
    lock();
    TrackInfo copy = s_info;
    unlock();
    return copy;
}
