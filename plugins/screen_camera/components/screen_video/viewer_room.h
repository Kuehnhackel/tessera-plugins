#pragma once
// Which place a new viewer takes (rtsp_server.cpp accept_). The server has a few places (MAX_VIEWERS). A viewer that
// plays keeps its place. A connection that only asked, or asked nothing yet, is a place held for nobody: Home
// Assistant's go2rtc opens several while it finds out how to play a stream, and a still it cannot make leaves one
// behind each time. Such a connection was let go only after 30 s of silence, so a few stills in a row filled every
// place and the next viewer, a person opening the video, was refused ("3 watch already", a Guition 10.1, 2026-11-16).
//
// The rule: a free place first; else the place of the connection that does not play and has been silent longest; and
// only when every place plays is a newcomer refused. Whoever really watches is never pushed out.
//
// And when a place comes free by itself (leaves): a viewer that went away without closing its connection kept its
// place for good, because the server only let go of a viewer that played when a send to it failed. Home Assistant's
// go2rtc does exactly that: a connection it gave up (it read nothing for a few seconds) stays open until its next one
// plays, and with every place held by such a connection the next one never plays. Three of them held every place of a
// Guition 7-inch from its start on, its "being watched" dot lit for nobody (2026-11-30). So a viewer that plays is
// let go when nothing was heard from it for the session's time-out and a quarter (a viewer says something at least
// that often: RTSP's keep-alive, or RTCP, as go2rtc, ffmpeg and VLC do every few seconds), or when its connection took
// nothing for FULL_MS (it stopped reading, or its network is gone). A viewer that reads and answers keeps its place.
// Pure, so a PC tests it (tests/test_viewer_room.cpp).
#include <cstddef>
#include <cstdint>

namespace esphome::screen_video::viewer_room {

constexpr int NONE = -1;

// The session's time-out, as the server says it in its answer to SETUP (seconds): a viewer keeps its session alive
// within it (RFC 2326, 12.37).
constexpr uint32_t SESSION_S = 60;
constexpr uint32_t UNHEARD_MS = SESSION_S * 1250;  // a viewer that plays, and nothing heard from it: the time-out and a quarter
constexpr uint32_t IDLE_MS = 30000;                // a connection that does not play, and asked nothing
// A connection without room for a picture all this time: 32 KB or more waited unsent on it and none of it went. A slow
// viewer's connection drains in between (the sound adds 4 KB a second); one that stopped reading never does.
constexpr uint32_t FULL_MS = 15000;

struct Place {
  bool taken = false;         // a connection holds it
  bool playing = false;       // it asked to play and gets the stream
  uint32_t silent_since = 0;  // ms: when it connected, or last said something (a request, RTCP)
  bool full = false;          // its connection has no room for a picture
  uint32_t full_since = 0;    // ms: since when, while full
};

// Why a place comes free by itself.
enum class Leaves : uint8_t { NO, NEVER_PLAYED, UNHEARD, STOPPED_READING };

// Whether a place's connection is let go now. `now` is in the same ms as the place's times, across its wrap.
inline Leaves leaves(const Place &place, uint32_t now) {
  if (!place.taken) return Leaves::NO;
  const uint32_t silent = now - place.silent_since;
  if (!place.playing) return silent > IDLE_MS ? Leaves::NEVER_PLAYED : Leaves::NO;
  if (place.full && now - place.full_since > FULL_MS) return Leaves::STOPPED_READING;
  return silent > UNHEARD_MS ? Leaves::UNHEARD : Leaves::NO;
}

// The place for a new viewer, NONE when every place plays. `now` is in the same ms as silent_since, across its wrap.
inline int place_for(const Place *places, size_t count, uint32_t now) {
  int idle = NONE;
  uint32_t longest = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!places[i].taken) return static_cast<int>(i);
    if (places[i].playing) continue;
    const uint32_t silent = now - places[i].silent_since;
    if (idle == NONE || silent > longest) {
      idle = static_cast<int>(i);
      longest = silent;
    }
  }
  return idle;
}

}  // namespace esphome::screen_video::viewer_room
