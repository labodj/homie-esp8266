#if HOMIE_USE_LITTLEFS && HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS
#include <memory>
#include <new>

namespace {
// Keep the original bytes for readback. Validate a mutable copy using exactly
// the same zero-copy ArduinoJson capacity and settings checks as Config::load.
size_t readMigrationConfig(const char* path, char* bytes) {
  File file = legacySpiffs.open(path, "r");
  if (!file) return 0;
  const size_t size = file.size();
  if (!size || size >= MAX_JSON_CONFIG_FILE_SIZE || file.readBytes(bytes, size) != size) return 0;
  file.close();

  std::unique_ptr<char[]> json(new (std::nothrow) char[size + 1]);
  if (!json) return 0;
  memcpy(json.get(), bytes, size);
  json[size] = '\0';
  DynamicJsonDocument document(MAX_JSON_CONFIG_ARDUINOJSON_BUFFER_SIZE);
  if (deserializeJson(document, json.get()) || !document.is<JsonObject>()) return 0;
  return Validation::validateConfig(document.as<JsonObject>()).valid ? size : 0;
}
}  // namespace
#endif

bool Config::_migrateSpiffsToLittleFs() {
#if HOMIE_USE_LITTLEFS && HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS
  Interface::get().getLogger() << F("! ") << HOMIE_FS_NAME
                               << F(" mount failed; checking for a SPIFFS configuration to migrate") << endl;

  // Migration is opt-in; probing SPIFFS must never format an unreadable partition.
#ifdef ESP8266
  FSInfo spiffsInfo;
  if (!legacySpiffs.setConfig(SPIFFSConfig(false)) && !legacySpiffs.info(spiffsInfo)) return false;
#endif
  if (!legacySpiffs.begin()) {
    Interface::get().getLogger() << F("! No mountable SPIFFS filesystem found for migration") << endl;
    return false;
  }

  char configBuffer[MAX_JSON_CONFIG_FILE_SIZE];
  size_t configSize = readMigrationConfig(CONFIG_FILE_PATH, configBuffer);
  if (!configSize) configSize = readMigrationConfig(CONFIG_BACKUP_FILE_PATH, configBuffer);
  if (!configSize) {
    legacySpiffs.end();
    Interface::get().getLogger() << F("✖ SPIFFS migration stopped: no complete, valid configuration found") << endl;
    return false;
  }

  // NEXTMODE is optional operational state. Copy it only when it fits in this
  // bounded buffer; a malformed oversized file must not block config migration.
  bool nextModePresent = false;
  char nextModeBuffer[8];
  size_t nextModeSize = 0;
  File nextModeFile = legacySpiffs.open(CONFIG_NEXT_BOOT_MODE_FILE_PATH, "r");
  if (nextModeFile) {
    nextModeSize = nextModeFile.size();
    if (nextModeSize > 0 && nextModeSize < sizeof(nextModeBuffer)) {
      nextModePresent = nextModeFile.readBytes(nextModeBuffer, nextModeSize) == nextModeSize;
    }
    nextModeFile.close();
  }

  const bool uiBundlePresent = legacySpiffs.exists(CONFIG_UI_BUNDLE_PATH);
  legacySpiffs.end();

  // SPIFFS and LittleFS use the same flash partition in the migration image.
  // Once LittleFS is formatted the old SPIFFS contents are gone, so only small,
  // bounded files are copied through RAM.
  if (!HOMIE_FS.format() || !_mountSelectedFilesystem(false) || !_ensureFilesystemDirectories() ||
      !ConfigFile::write(HOMIE_FS, CONFIG_FILE_PATH, CONFIG_TEMP_FILE_PATH, CONFIG_BACKUP_FILE_PATH,
                         configBuffer, configSize)) {
    _recoveryFailed = true;
    _filesystemBegan = false;
    Interface::get().getLogger() << F("✖ SPIFFS migration failed: could not restore and verify the configuration") << endl;
    return false;
  }

  // The verified config has already been promoted, so its temporary path is free.
  if (nextModePresent && !ConfigFile::write(HOMIE_FS, CONFIG_NEXT_BOOT_MODE_FILE_PATH, CONFIG_TEMP_FILE_PATH,
                                            "/homie/NEXTMODE.bak", nextModeBuffer, nextModeSize)) {
    Interface::get().getLogger() << F("! SPIFFS migration skipped NEXTMODE: could not verify the restored file") << endl;
  }

  Interface::get().getLogger() << F("✔ Migrated Homie configuration from SPIFFS to ") << HOMIE_FS_NAME << endl;
  if (uiBundlePresent) {
#if HOMIE_CONFIG
    Interface::get().getLogger() << F("! Custom UI was skipped. The built-in setup page is available in configuration mode.") << endl;
#else
    Interface::get().getLogger() << F("! Custom UI was skipped; configuration mode is disabled in this build.") << endl;
#endif
  }
  return true;
#else
  return false;
#endif
}
