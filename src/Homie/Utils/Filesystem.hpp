#pragma once

#ifndef HOMIE_USE_LITTLEFS
#define HOMIE_USE_LITTLEFS 0
#endif

#ifndef HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS
#define HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS 0
#endif

#if HOMIE_USE_LITTLEFS
#include <LittleFS.h>
#endif

// Only migration images need both backends. LittleFS cannot read SPIFFS data.
#if !HOMIE_USE_LITTLEFS || HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS
#ifdef ESP32
#include <SPIFFS.h>
#elif defined(ESP8266)
#include <FS.h>
#endif

namespace HomieInternals {
// The ESP8266 core deprecates this volume, but existing installations need
// the same instance for normal operation and for a non-formatting migration.
#ifdef ESP8266
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
static constexpr auto& legacySpiffs = SPIFFS;
#ifdef ESP8266
#pragma GCC diagnostic pop
#endif
}  // namespace HomieInternals
#endif

#if HOMIE_USE_LITTLEFS
#define HOMIE_FS LittleFS
#define HOMIE_FS_NAME "LittleFS"
#else
#define HOMIE_FS ::HomieInternals::legacySpiffs
#define HOMIE_FS_NAME "SPIFFS"
#endif
