// Homie v5 describes the complete device in one retained JSON publication.
// Keep the allocation estimate, revision hash and JSON in the same translation
// unit. They borrow metadata from the nodes and must advertise identical fields.
#if HOMIE_CONVENTION_V5
namespace {
struct V5Property {
  const char* id;
  const char* name;
  const char* datatype;
  const char* format;
  const char* unit;

  V5Property(const char* key, const char* label, const char* type, const char* pattern, const char* symbol)
    : id(key)
    , name(label && label[0] != '\0' ? label : key)
    , datatype(ConventionValidation::advertisedDatatypeName(type, pattern))
    , format(ConventionValidation::shouldAdvertiseFormat(datatype, pattern) ? pattern : nullptr)
    , unit(symbol ? symbol : "") {}
};

char jsonHexDigit(uint8_t value) {
  return value < 10 ? static_cast<char>('0' + value) : static_cast<char>('a' + value - 10);
}

void appendJsonString(String& output, const char* value) {
  output += '"';
  if (value) {
    for (const uint8_t* cursor = reinterpret_cast<const uint8_t*>(value); *cursor; cursor++) {
      const uint8_t c = *cursor;
      switch (c) {
        case '"':
          output.concat(F("\\\""));
          break;
        case '\\':
          output.concat(F("\\\\"));
          break;
        case '\b':
          output.concat(F("\\b"));
          break;
        case '\f':
          output.concat(F("\\f"));
          break;
        case '\n':
          output.concat(F("\\n"));
          break;
        case '\r':
          output.concat(F("\\r"));
          break;
        case '\t':
          output.concat(F("\\t"));
          break;
        default:
          if (c < 0x20) {
            output.concat(F("\\u00"));
            output += jsonHexDigit(c >> 4);
            output += jsonHexDigit(c & 0x0f);
          } else {
            output += static_cast<char>(c);
          }
          break;
      }
    }
  }
  output += '"';
}

void fnv1aUpdateByte(uint32_t& hash, uint8_t value) {
  hash ^= value;
  hash *= 16777619UL;
}

void fnv1aUpdateString(uint32_t& hash, const char* value) {
  if (value) {
    while (*value) {
      fnv1aUpdateByte(hash, static_cast<uint8_t>(*value++));
    }
  }
  fnv1aUpdateByte(hash, 0);
}

void fnv1aUpdateBool(uint32_t& hash, bool value) {
  fnv1aUpdateByte(hash, value ? 1 : 0);
}

void appendV5NodeId(String& output, const HomieNode* node, uint16_t rangeIndex, bool rangeNode) {
  output.concat(node->getId());
  if (rangeNode) {
    // Homie v5 topic IDs may contain hyphens but not underscores. Range nodes
    // therefore use "node-<index>" in v5. Homie v3 keeps the legacy "_<index>".
    output += '-';
    output.concat(rangeIndex);
  }
}

void appendV5NodeName(String& output, const HomieNode* node, uint16_t rangeIndex, bool rangeNode) {
  const char* name = node->getName();
  output.concat(name && name[0] != '\0' ? name : node->getId());
  if (rangeNode) {
    output += ' ';
    output.concat(rangeIndex);
  }
}
}  // namespace
#endif

size_t BootNormal::_estimateV5DescriptionLength() const {
#if HOMIE_CONVENTION_V5
  const auto& config = Interface::get().getConfig().get();
  const char* deviceName = config.name[0] != '\0' ? config.name : config.deviceId;
  size_t length = 160 + strlen(HOMIE_VERSION) + strlen(deviceName) + strlen(HOMIE_V5_RUNTIME_EXTENSION);

  for (HomieNode* node : HomieNode::nodes) {
    const uint16_t firstIndex = node->isRange() ? node->getLower() : 0;
    const uint16_t lastIndex = node->isRange() ? node->getUpper() : 0;
    for (uint16_t rangeIndex = firstIndex; rangeIndex <= lastIndex; rangeIndex++) {
      const bool rangeNode = node->isRange();
      const char* nodeName = node->getName() ? node->getName() : "";
      const char* nodeType = node->getType() ? node->getType() : "";
      length += 96 + strlen(node->getId()) + strlen(nodeName) + strlen(nodeType);
      // Both the ID and the friendly name include the range index.
      if (rangeNode) length += 2 * (1 + decimalDigits16(rangeIndex));

      for (Property* property : node->getProperties()) {
        const V5Property fields(property->getId(), property->getName(), property->getDatatype(),
                                property->getFormat(), property->getUnit());
        length += 112 + strlen(fields.id) + strlen(fields.name) + strlen(fields.datatype)
                    + strlen(fields.unit) + (fields.format ? strlen(fields.format) : 0);
      }

      if (!rangeNode || rangeIndex == lastIndex) break;
    }
  }

  return length;
#else
  return 0;
#endif
}

uint32_t BootNormal::_computeV5DescriptionVersion() const {
#if HOMIE_CONVENTION_V5
  const auto& config = Interface::get().getConfig().get();
  const char* deviceName = config.name[0] != '\0' ? config.name : config.deviceId;
  uint32_t hash = 2166136261UL;

  fnv1aUpdateString(hash, HOMIE_VERSION);
  fnv1aUpdateString(hash, deviceName);
  fnv1aUpdateString(hash, HOMIE_V5_RUNTIME_EXTENSION);

  for (HomieNode* node : HomieNode::nodes) {
    const uint16_t firstIndex = node->isRange() ? node->getLower() : 0;
    const uint16_t lastIndex = node->isRange() ? node->getUpper() : 0;
    for (uint16_t rangeIndex = firstIndex; rangeIndex <= lastIndex; rangeIndex++) {
      const bool rangeNode = node->isRange();
      String nodeId;
      String nodeName;
      appendV5NodeId(nodeId, node, rangeIndex, rangeNode);
      appendV5NodeName(nodeName, node, rangeIndex, rangeNode);

      fnv1aUpdateString(hash, nodeId.c_str());
      fnv1aUpdateString(hash, nodeName.c_str());
      fnv1aUpdateString(hash, node->getType() ? node->getType() : "");

      for (Property* property : node->getProperties()) {
        const V5Property fields(property->getId(), property->getName(), property->getDatatype(),
                                property->getFormat(), property->getUnit());
        fnv1aUpdateString(hash, fields.id);
        fnv1aUpdateString(hash, fields.name);
        fnv1aUpdateString(hash, fields.datatype);
        fnv1aUpdateBool(hash, property->isSettable());
        fnv1aUpdateBool(hash, property->isRetained());
        fnv1aUpdateString(hash, fields.unit);
        fnv1aUpdateString(hash, fields.format);
      }

      if (!rangeNode || rangeIndex == lastIndex) break;
    }
  }

  return hash == 0 ? 1 : hash;
#else
  return 0;
#endif
}

uint16_t BootNormal::_publishV5Description() {
#if HOMIE_CONVENTION_V5
  const auto& config = Interface::get().getConfig().get();
  const char* deviceName = config.name[0] != '\0' ? config.name : config.deviceId;

  String description;
  if (!description.reserve(_estimateV5DescriptionLength())) {
    Interface::get().getLogger() << F("✖ Cannot allocate Homie v5 $description buffer") << endl;
    return 0;
  }

  description.concat(F("{\"homie\":"));
  appendJsonString(description, HOMIE_VERSION);
  description.concat(F(",\"name\":"));
  appendJsonString(description, deviceName);
  description.concat(F(",\"version\":"));
  description.concat(static_cast<unsigned long>(_computeV5DescriptionVersion()));
  description.concat(F(",\"extensions\":["));
  appendJsonString(description, HOMIE_V5_RUNTIME_EXTENSION);
  description.concat(F("],\"nodes\":{"));

  bool firstNode = true;
  for (HomieNode* node : HomieNode::nodes) {
    const uint16_t firstIndex = node->isRange() ? node->getLower() : 0;
    const uint16_t lastIndex = node->isRange() ? node->getUpper() : 0;
    for (uint16_t rangeIndex = firstIndex; rangeIndex <= lastIndex; rangeIndex++) {
      const bool rangeNode = node->isRange();
      String nodeId;
      String nodeName;
      appendV5NodeId(nodeId, node, rangeIndex, rangeNode);
      appendV5NodeName(nodeName, node, rangeIndex, rangeNode);

      if (!firstNode) description += ',';
      firstNode = false;
      appendJsonString(description, nodeId.c_str());
      description.concat(F(":{\"name\":"));
      appendJsonString(description, nodeName.c_str());
      if (node->getType() && node->getType()[0] != '\0') {
        description.concat(F(",\"type\":"));
        appendJsonString(description, node->getType());
      }
      description.concat(F(",\"properties\":{"));

      bool firstProperty = true;
      for (Property* property : node->getProperties()) {
        const V5Property fields(property->getId(), property->getName(), property->getDatatype(),
                                property->getFormat(), property->getUnit());
        if (!firstProperty) description += ',';
        firstProperty = false;
        appendJsonString(description, fields.id);
        description.concat(F(":{\"name\":"));
        appendJsonString(description, fields.name);
        description.concat(F(",\"datatype\":"));
        appendJsonString(description, fields.datatype);
        description.concat(F(",\"settable\":"));
        description.concat(property->isSettable() ? F("true") : F("false"));
        description.concat(F(",\"retained\":"));
        description.concat(property->isRetained() ? F("true") : F("false"));
        if (fields.unit[0] != '\0') {
          description.concat(F(",\"unit\":"));
          appendJsonString(description, fields.unit);
        }
        if (fields.format) {
          description.concat(F(",\"format\":"));
          appendJsonString(description, fields.format);
        }
        description += '}';
      }

      description.concat(F("}}"));
      if (!rangeNode || rangeIndex == lastIndex) break;
    }
  }

  description.concat(F("}}"));
  return Interface::get().getMqttClient().publish(_prefixMqttTopic(PSTR("/$description")), 1, true, description.c_str());
#else
  return 0;
#endif
}
