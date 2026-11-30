// clang++ -std=c++17 -Wall -Wextra -Werror -I components tests/test_viewer_room.cpp -o /tmp/test_viewer_room && /tmp/test_viewer_room
// (from plugins/screen_camera). Which place a new viewer of the video takes (components/screen_video/viewer_room.h):
// a free one, else the one of the connection that does not play and has been silent longest, never a viewer's who plays.
// And when a place comes free by itself (leaves): a connection that never played, a viewer nothing was heard from for
// the session's time-out, a viewer whose connection took nothing for long; never a viewer that reads and answers.
#include <cstdio>

#include "screen_video/viewer_room.h"

using namespace esphome::screen_video::viewer_room;

static int failures = 0;
static void expect(int got, int want, const char *what) {
  if (got != want) {
    printf("FAIL %s: %d, not %d\n", what, got, want);
    ++failures;
  }
}

int main() {
  Place places[3];
  expect(place_for(places, 3, 1000), 0, "nobody there: the first place");
  places[0] = {true, true, 1000};
  expect(place_for(places, 3, 2000), 1, "one watches: the next free place");
  // Three connections that asked and never played (stills Home Assistant could not make): the one silent longest goes.
  places[0] = {true, false, 5000};
  places[1] = {true, false, 3000};
  places[2] = {true, false, 4000};
  expect(place_for(places, 3, 6000), 1, "all idle: the one silent longest");
  // One of them plays now: it is never the one to go, however long ago it last asked.
  places[1] = {true, true, 3000};
  expect(place_for(places, 3, 6000), 2, "a viewer who plays keeps its place");
  // Two play, one idles: the idle one.
  places[2] = {true, true, 4000};
  expect(place_for(places, 3, 6000), 0, "the only idle connection");
  // Everyone plays: no place.
  places[0] = {true, true, 5000};
  expect(place_for(places, 3, 6000), NONE, "everyone plays: refused");
  // The clock wraps: silent since just before the wrap is longer than since just after it.
  places[0] = {true, false, 0xFFFFFF00u};
  places[1] = {true, false, 100};
  places[2] = {true, true, 50};
  expect(place_for(places, 3, 200), 0, "across the clock's wrap");
  // A free place always comes before pushing an idle connection out.
  places[1] = Place{};
  expect(place_for(places, 3, 200), 1, "a free place before an idle one");

  // ---- A place that comes free by itself ----
  auto why = [](const Place &place, uint32_t now) { return static_cast<int>(leaves(place, now)); };
  const int NO = static_cast<int>(Leaves::NO), NEVER_PLAYED = static_cast<int>(Leaves::NEVER_PLAYED),
            UNHEARD = static_cast<int>(Leaves::UNHEARD), STOPPED_READING = static_cast<int>(Leaves::STOPPED_READING);
  expect(why(Place{}, 500000), NO, "a free place has nobody to let go");
  // A connection that only asked: 30 s, as before.
  expect(why({true, false, 1000}, 1000 + IDLE_MS), NO, "asked 30 s ago: still there");
  expect(why({true, false, 1000}, 1001 + IDLE_MS), NEVER_PLAYED, "asked more than 30 s ago and never played: gone");
  // A viewer that plays and keeps its session alive (go2rtc every 25 s, ffmpeg's RTCP every 5 s): never, however long
  // it watches.
  for (uint32_t t = 0, heard = 0; t < 3600000; t += 1000) {
    if (t - heard >= 25000) heard = t;
    if (why({true, true, heard}, t) != NO) {
      printf("FAIL a viewer with a keep-alive every 25 s was let go after %u s\n", t / 1000);
      ++failures;
      break;
    }
  }
  // One that keeps it alive only just within the session's time-out stays too.
  expect(why({true, true, 1000}, 1000 + SESSION_S * 1000), NO, "heard a whole time-out ago: still there");
  expect(why({true, true, 1000}, 1000 + UNHEARD_MS), NO, "heard the time-out and a quarter ago: still there");
  // Home Assistant's go2rtc gave a connection up and left it open: nothing is heard from it again.
  expect(why({true, true, 1000}, 1001 + UNHEARD_MS), UNHEARD, "nothing heard for longer: its place comes free");
  // Three of those hold every place; a newcomer is refused until the first comes free, and then gets in.
  places[0] = {true, true, 0};
  places[1] = {true, true, 5000};
  places[2] = {true, true, 10000};
  expect(place_for(places, 3, 20000), NONE, "three abandoned viewers: refused at first");
  int freed = 0;
  for (auto &place : places)
    if (leaves(place, UNHEARD_MS + 1) != Leaves::NO) {
      place = Place{};
      ++freed;
    }
  expect(freed, 1, "the one unheard longest is let go first");
  expect(place_for(places, 3, UNHEARD_MS + 1), 0, "and the newcomer takes its place");
  // A connection without room: a slow viewer's drains in between and it stays; one that took nothing for long goes,
  // though it was heard a moment ago (its last receiver report may still have come).
  Place slow = {true, true, 100000, true, 100000};
  expect(why(slow, 100000 + FULL_MS), NO, "full for 15 s: still there");
  expect(why(slow, 100001 + FULL_MS), STOPPED_READING, "full for longer: it stopped reading");
  slow.full = false;  // it had room again in between
  expect(why(slow, 100001 + FULL_MS), NO, "a connection with room again keeps its place");
  slow.silent_since = 100000 + FULL_MS;
  expect(why(slow, 100001 + 2 * FULL_MS), NO, "and so does one heard in between");
  // A connection that does not play is never judged by its room.
  expect(why({true, false, 100000, true, 0}, 100001 + FULL_MS), NO, "one that only asked: by its silence alone");
  // Across the clock's wrap.
  expect(why({true, true, 0xFFFFFF00u}, 0xFFFFFF00u + UNHEARD_MS), NO, "across the wrap: still there");
  expect(why({true, true, 0xFFFFFF00u}, 0xFFFFFF00u + UNHEARD_MS + 1), UNHEARD, "across the wrap: gone");
  expect(why({true, true, 100, true, 0xFFFFFF00u}, 0xFFFFFF00u + FULL_MS + 1), STOPPED_READING, "full across the wrap");
  if (failures) return 1;
  printf("PASS: a new viewer takes a free place, else the idle connection silent longest, never one that plays; a place "
         "comes free when its viewer was not heard for the session's time-out or stopped reading\n");
  return 0;
}
