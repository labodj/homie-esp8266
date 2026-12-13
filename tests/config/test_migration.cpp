// Execute the production migration with independent source/destination faults.
// GCC warns before ArduinoJson 6 initializes the zero-copy string storage.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wuninitialized"
#include <ArduinoJson.h>
#pragma GCC diagnostic pop
#include <cassert>
#include <sstream>
#include "TestFilesystem.hpp"
#include "../../src/Homie/Limits.hpp"
#include "../../src/Homie/Utils/ConfigFile.hpp"

using namespace HomieInternals;
using std::endl;
#define F(text) text
#define HOMIE_FS_NAME "LittleFS"
#define HOMIE_USE_LITTLEFS 1
#define HOMIE_MIGRATE_SPIFFS_TO_LITTLEFS 1
const char CONFIG_FILE_PATH[] = "/homie/config.json";
const char CONFIG_BACKUP_FILE_PATH[] = "/homie/config.bak";
const char CONFIG_TEMP_FILE_PATH[] = "/homie/config.tmp";
const char CONFIG_UI_BUNDLE_PATH[] = "/homie/ui_bundle.gz";
const char CONFIG_NEXT_BOOT_MODE_FILE_PATH[] = "/homie/NEXTMODE";

struct Volume : Filesystem {
  bool begin() const { return true; }
  void end() {}
  unsigned formats = 0;
  bool format() { ++formats; files.clear(); return true; }
} SPIFFS, HOMIE_FS;
static constexpr auto& legacySpiffs = SPIFFS;
using File = Filesystem::File;
struct Interface {
  static Interface& get() { static Interface instance; return instance; }
  std::ostringstream log;
  std::ostream& getLogger() { return log; }
};
struct Validation {
  struct Result { bool valid; };
  static Result validateConfig(JsonObject obj) { return {obj["device_id"].is<const char*>()}; }
};
struct Config {
  bool _filesystemBegan = false, _recoveryFailed = false;
  bool _mountSelectedFilesystem(bool) { return _filesystemBegan = true; }
  bool _ensureFilesystemDirectories() { return true; }
  bool _migrateSpiffsToLittleFs();
};
#include "../../src/Homie/ConfigMigration.ipp"

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string fault = argv[1];
  const std::string data = R"({ "device_id": "kitchen-panel" })";
  Config c;
  SPIFFS.files[CONFIG_FILE_PATH] = data;
  SPIFFS.files[CONFIG_NEXT_BOOT_MODE_FILE_PATH] = "#2";
  if (fault == "short") SPIFFS.shortRead = CONFIG_FILE_PATH;
  if (fault == "invalid") SPIFFS.files[CONFIG_FILE_PATH] = "invalid json";
  if (fault == "schema") SPIFFS.files[CONFIG_FILE_PATH] = "{}";
  if (fault == "backup" || fault == "backup-only") {
    SPIFFS.files[CONFIG_FILE_PATH] = "{}";
    if (fault == "backup-only") SPIFFS.files.erase(CONFIG_FILE_PATH);
    SPIFFS.files[CONFIG_BACKUP_FILE_PATH] = data;
  }
  if (fault == "primary") SPIFFS.files[CONFIG_BACKUP_FILE_PATH] = R"({"device_id":"older"})";
  if (fault == "short-mode") SPIFFS.shortRead = CONFIG_NEXT_BOOT_MODE_FILE_PATH;
  HOMIE_FS.corruptNextMode = fault == "corrupt-mode";
  HOMIE_FS.shortWrite = fault == "full";
  HOMIE_FS.corruptWrite = fault == "corrupt";
  const auto before = SPIFFS.files;
  const bool ok = c._migrateSpiffsToLittleFs();
  if (fault == "short" || fault == "invalid" || fault == "schema") {
    assert(!ok && HOMIE_FS.formats == 0 && SPIFFS.files == before);
  } else if (fault == "full" || fault == "corrupt") {
    assert(!ok && c._recoveryFailed && !c._filesystemBegan);
    assert(!HOMIE_FS.exists(CONFIG_FILE_PATH));
  } else {
    assert(ok && HOMIE_FS.formats == 1);
    assert(HOMIE_FS.files.at(CONFIG_FILE_PATH) == data);
    if (fault == "short-mode" || fault == "corrupt-mode") assert(!HOMIE_FS.exists(CONFIG_NEXT_BOOT_MODE_FILE_PATH));
    else assert(HOMIE_FS.files.at(CONFIG_NEXT_BOOT_MODE_FILE_PATH) == "#2");
  }
}
