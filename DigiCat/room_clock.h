#pragma once
#include <Arduino.h>
#include <time.h>
// Optional: set to 1 and enter your 2.4 GHz Wi-Fi credentials locally.
// Never share this file after entering a password.
#define ROOM_WIFI_ENABLED 0
#if ROOM_WIFI_ENABLED
#include <WiFi.h>
static constexpr char ROOM_WIFI_SSID[] = "YOUR_WIFI";
static constexpr char ROOM_WIFI_PASSWORD[] = "YOUR_PASSWORD";
static constexpr long ROOM_UTC_OFFSET = 8L * 3600;  // China; Vietnam = 7L * 3600
inline void roomClockBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ROOM_WIFI_SSID, ROOM_WIFI_PASSWORD);
  configTime(ROOM_UTC_OFFSET, 0, "pool.ntp.org", "time.google.com");
}
#else
inline void roomClockBegin() {}
#endif
inline bool roomClockRead(tm& local) {
#if ROOM_WIFI_ENABLED
  time_t now = time(nullptr);
  if (now < 1700000000) return false;
  return localtime_r(&now, &local) != nullptr;
#else
  (void)local; return false;
#endif
}
