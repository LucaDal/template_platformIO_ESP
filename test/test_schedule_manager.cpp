#include "ScheduleManager.h"
#include <cassert>
#include <cstdlib>

int firstCalls = 0;
int secondCalls = 0;
void firstAction() { ++firstCalls; }
void secondAction() { ++secondCalls; }

time_t localTime(int year, int month, int day, int hour, int minute, int second = 0, int isDst = -1) {
  struct tm local = {};
  local.tm_year = year - 1900;
  local.tm_mon = month - 1;
  local.tm_mday = day;
  local.tm_hour = hour;
  local.tm_min = minute;
  local.tm_sec = second;
  local.tm_isdst = isDst;
  return mktime(&local);
}

void testWindowAndStartup() {
  const auto today = localTime(2026, 11, 12, 3, 0);
  ScheduleManager::Job jobs[] = {{"0 3 * * *", firstAction, 15}};
  ScheduleManager schedules(jobs);
  assert(!schedules.isDue(today));
  assert(schedules.begin());
  assert(!schedules.isDue(0));
  assert(!schedules.isDue(today - 1));
  assert(schedules.isDue(today));
  assert(schedules.isDue(today + 899));
  assert(!schedules.isDue(today + 900));
  assert(!schedules.take(1, today));
  assert(!schedules.take(0, today - 1));
  assert(schedules.take(0, today + 300));
  schedules.run(today + 301);
  assert(firstCalls == 0);
  assert(!schedules.isDue(localTime(2026, 11, 11, 3, 0)));
  assert(schedules.take(0, localTime(2026, 11, 13, 3, 14)));
  assert(!schedules.isDue(localTime(2026, 11, 14, 4, 0)));
  assert(schedules.isDue(localTime(2026, 11, 15, 3, 5)));

  // A reboot forgets the last scheduled check because it lives only in RAM.
  assert(schedules.begin() && schedules.take(0, today + 400));
  assert(!schedules.take(0, today + 401));
}

void testRepeatedRuns() {
  firstCalls = secondCalls = 0;
  ScheduleManager::Job jobs[] = {
      {"0 3,15 * * *", firstAction, 15},
      {"*/15 8-18 * * 1-5", secondAction},
  };
  ScheduleManager schedules(jobs);
  assert(schedules.begin());
  const auto morning = localTime(2026, 11, 12, 3, 5);
  schedules.run(morning);
  schedules.run(morning + 1);
  assert(firstCalls == 1 && secondCalls == 0);
  schedules.run(localTime(2026, 11, 12, 8, 0));
  schedules.run(localTime(2026, 11, 12, 8, 14, 59));
  assert(secondCalls == 1);
  schedules.run(localTime(2026, 11, 12, 8, 15));
  schedules.run(localTime(2026, 11, 12, 8, 30));
  const auto afternoon = localTime(2026, 11, 12, 15, 0);
  schedules.run(afternoon);
  schedules.run(afternoon + 59);
  assert(firstCalls == 2 && secondCalls == 4 && !schedules.isDue(afternoon + 59));
  schedules.run(localTime(2026, 11, 14, 8, 15));
  assert(secondCalls == 4);
}

void testCalendar() {
  ScheduleManager::Job jobs[] = {
      {"5-35/15,50 9 10 11 4", firstAction},
      {"0 12 * * 7", secondAction},
  };
  ScheduleManager schedules(jobs);
  assert(schedules.begin());
  assert(schedules.take(0, localTime(2026, 11, 10, 9, 20)));
  assert(schedules.take(0, localTime(2026, 11, 12, 9, 5)));
  assert(!schedules.take(0, localTime(2026, 11, 12, 9, 21)));
  assert(schedules.take(0, localTime(2026, 11, 12, 9, 50)));
  assert(!schedules.take(0, localTime(2026, 11, 13, 9, 5)));
  assert(!schedules.take(0, localTime(2026, 12, 10, 9, 5)));
  assert(schedules.take(1, localTime(2026, 11, 15, 12, 0)));
  assert(!schedules.take(1, localTime(2026, 11, 16, 12, 0)));
}

void testExtendedWindows() {
  ScheduleManager::Job jobs[] = {
      {"0,5 3 * * *", firstAction, 15},
      {"55 3,23 * * *", secondAction, 15},
  };
  ScheduleManager schedules(jobs);
  assert(schedules.begin());
  assert(schedules.take(0, localTime(2026, 11, 12, 3, 10)));
  assert(!schedules.take(0, localTime(2026, 11, 12, 3, 16)));
  assert(schedules.take(1, localTime(2026, 11, 12, 4, 3)));
  assert(!schedules.take(1, localTime(2026, 11, 13, 0, 3)));
}

void testDaylightSaving() {
  ScheduleManager::Job jobs[] = {{"30 2 * * *", firstAction, 15}};
  ScheduleManager schedules(jobs);
  assert(schedules.begin());

  // The same local hour can occur twice when daylight saving time ends.
  const auto first = localTime(2026, 10, 25, 2, 30, 0, 1);
  const auto second = localTime(2026, 10, 25, 2, 30, 0, 0);
  assert(second - first == 3600);
  assert(schedules.take(0, first) && !schedules.isDue(second));
  assert(schedules.take(0, localTime(2026, 10, 26, 2, 30)));
}

void testInvalidRules() {
  const char *invalid[] = {
      nullptr, "", "0 3 * *", "0 3 * * * 0", "60 3 * * *", "0 24 * * *",
      "0 3 0 * *", "0 3 * 13 *", "0 3 * * 8", "*/0 3 * * *",
      "30-10 3 * * *", "0, 3 * * *", "0/2 3 * * *", "999999 3 * * *", "*0 3 * * *",
  };
  const auto now = localTime(2026, 11, 12, 3, 0);
  for (const char *expression : invalid) {
    ScheduleManager::Job jobs[] = {{expression, firstAction}, {"0 3 * * *", secondAction}};
    ScheduleManager schedules(jobs);
    assert(!schedules.begin());
    assert(!schedules.take(0, now) && schedules.take(1, now));
  }
  ScheduleManager::Job jobs[] = {
      {"0 3 * * *", nullptr}, {"0 3 * * *", firstAction, 0}, {"0 3 * * *", firstAction, 1441},
  };
  ScheduleManager schedules(jobs);
  assert(!schedules.begin() && !schedules.isDue(now));
}

int main() {
  setenv("TZ", "CET-1CEST,M3.5.0/2,M10.5.0/3", 1);
  tzset();
  testWindowAndStartup();
  testRepeatedRuns();
  testCalendar();
  testExtendedWindows();
  testDaylightSaving();
  testInvalidRules();
}
