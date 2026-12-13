#include <new>

// The mutable input owns the strings. Keep the JSON pool off the stack while
// the filesystem opens and reads the file, even with link-time optimization.
static __attribute__((noinline)) char* serializeSafeConfig(char* buf, const char* effectiveBaseTopic) {
  // Reserve two output fields for an absent mqtt object and its runtime root.
  // The on-disk input must still fit the same limit as Config::_loadFile.
  StaticJsonDocument<MAX_JSON_CONFIG_ARDUINOJSON_BUFFER_SIZE + JSON_OBJECT_SIZE(2)> doc;
  if (deserializeJson(doc, buf) != DeserializationError::Ok || !doc.is<JsonObject>()
      || doc.memoryUsage() > MAX_JSON_CONFIG_ARDUINOJSON_BUFFER_SIZE) {
    doc.to<JsonObject>();
  }
  JsonObject root = doc.as<JsonObject>();
  root["wifi"].as<JsonObject>().remove("password");
  JsonObject mqtt = root["mqtt"].as<JsonObject>();
  mqtt.remove("username");
  mqtt.remove("password");
  // A copied advertisement may contain a stale root. Replace it for v5 and
  // omit it from the portal and v4. Never modify the stored configuration.
  if (effectiveBaseTopic) {
    if (mqtt.isNull()) mqtt = root.createNestedObject("mqtt");
    mqtt["effective_base_topic"] = effectiveBaseTopic;
  } else {
    mqtt.remove("effective_base_topic");
  }

  if (doc.overflowed()) return nullptr;
  const size_t size = measureJson(doc) + 1;
  char* output = new (std::nothrow) char[size];
  if (output) serializeJson(doc, output, size);
  return output;
}

// A short read must never produce a partial configuration, even if the
// bytes read happen to form a complete JSON object.
static bool readConfigJson(File& file, char (&buf)[MAX_JSON_CONFIG_FILE_SIZE]) {
  const size_t size = file.size();
  const bool complete = size < sizeof(buf) && file.readBytes(buf, size) == size;
  file.close();
  if (complete) buf[size] = '\0';
  return complete;
}

char* Config::getSafeConfigFile(const char* effectiveBaseTopic) const {
  File file = HOMIE_FS.open(CONFIG_FILE_PATH, "r");
  char buf[MAX_JSON_CONFIG_FILE_SIZE];
  if (!file || !readConfigJson(file, buf)) buf[0] = '\0';
  return serializeSafeConfig(buf, effectiveBaseTopic);
}

static bool serializeConfig(JsonObject config, String& serialized) {
  const auto validation = Validation::validateConfig(config);
  if (!validation.valid) {
    Interface::get().getLogger() << F("✖ Config file is not valid, reason: ") << validation.reason << endl;
    return false;
  }
  const size_t size = measureJson(config);
  return size < MAX_JSON_CONFIG_FILE_SIZE && serializeJson(config, serialized) == size && serialized.length() == size;
}

bool Config::prepare(JsonDocument& document, const JsonObject changes) {
  if (_recoveryFailed) return false;
  document.to<JsonObject>();
  if (_valid) {
    File file = HOMIE_FS.open(CONFIG_FILE_PATH, "r");
    if (!file || file.size() >= MAX_JSON_CONFIG_FILE_SIZE) return false;
    const auto error = deserializeJson(document, file);
    file.close();
    if (error != DeserializationError::Ok || !document.is<JsonObject>()) return false;
  }
  _patchJsonObject(document.as<JsonObject>(), changes);
  return !document.overflowed();
}

// Keep the ArduinoJson copy machinery out of each recursive merge frame.
static __attribute__((noinline)) void replaceConfigValue(JsonObject object, JsonPairConst item) {
  object[item.key()] = item.value();
}

void Config::_patchJsonObject(JsonObject object, JsonObjectConst patch) {
  for (JsonPairConst item : patch) {
    JsonVariantConst value = item.value();
    if (value.isNull()) {
      object.remove(item.key());
      continue;
    }
    if (value.is<JsonObjectConst>()) {
      JsonObject nested = object[item.key()].as<JsonObject>();
      if (!nested.isNull()) {
        _patchJsonObject(nested, value.as<JsonObjectConst>());
        continue;
      }
    }
    replaceConfigValue(object, item);
  }
}

// Release both JSON pools and the input buffer before entering the filesystem writer.
__attribute__((noinline)) bool Config::_serializePatch(const char* patch, String& serialized) {
  StaticJsonDocument<MAX_JSON_CONFIG_ARDUINOJSON_BUFFER_SIZE> patchJsonDoc;

  if (deserializeJson(patchJsonDoc, patch) != DeserializationError::Ok || !patchJsonDoc.is<JsonObject>()) {
    Interface::get().getLogger() << F("✖ Invalid or too big JSON") << endl;
    return false;
  }

  File file = HOMIE_FS.open(CONFIG_FILE_PATH, "r");
  if (!file) {
    Interface::get().getLogger() << F("✖ Cannot open config file") << endl;
    return false;
  }
  char configJson[MAX_JSON_CONFIG_FILE_SIZE];
  if (!readConfigJson(file, configJson)) return false;
  return _mergePatch(configJson, patchJsonDoc.as<JsonObjectConst>(), serialized);
}

// Keep the second JSON pool out of the filesystem read path under LTO.
__attribute__((noinline)) bool Config::_mergePatch(char* configJson, JsonObjectConst patchObject, String& serialized) {
  StaticJsonDocument<MAX_JSON_CONFIG_ARDUINOJSON_BUFFER_SIZE> configJsonDoc;
  if (deserializeJson(configJsonDoc, configJson) != DeserializationError::Ok || !configJsonDoc.is<JsonObject>()) return false;
  JsonObject configObject = configJsonDoc.as<JsonObject>();

  _patchJsonObject(configObject, patchObject);
  if (configJsonDoc.overflowed()) return false;
  // mqtt.effective_base_topic is published for diagnostics only. If a consumer
  // echoes $implementation/config into /config/set, keep the persisted config
  // clean and let the advertiser regenerate the value from mqtt.base_topic.
  configObject["mqtt"].as<JsonObject>().remove("effective_base_topic");

  return serializeConfig(configObject, serialized);
}
