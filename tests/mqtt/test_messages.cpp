// Exercise the actual BootNormal helpers without Arduino or a broker.
#include <array>
#include <cassert>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>
#include "../../src/Homie/Utils/MqttPublishAck.hpp"

namespace HomieInternals {
struct BootNormal {
  static constexpr size_t PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH = HOMIE_PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH;
  MqttPublishAck _mqttOfflineAck;
  uint16_t _pendingMqttMessagesDropped = 0, _pendingMqttAcksDropped = 0;
  uint32_t _pendingMqttMessagesDroppedTotal = 0, _pendingMqttAcksDroppedTotal = 0;
  std::vector<uint16_t> events;
  bool _enqueuePendingMqttAck(uint16_t id) {
    if (events.size() == 3) return false;
    events.push_back(id);
    return true;
  }
  void _onMqttPublish(uint16_t);
  bool __fillPayloadBuffer(std::unique_ptr<char[]>&, size_t&, const uint8_t*, size_t, size_t, size_t);
#if HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED
  std::array<char, PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH + 1> _mqttPreallocatedPayloadBuffer{};
  static constexpr uint8_t PENDING_MQTT_MESSAGE_MAX_TOPIC_LEVELS = 4;
  std::unique_ptr<char[]> _mqttRootTopic{new char[7]{"homie/"}};
  size_t _mqttRootTopicLength = 6;
  bool __splitTopicFixed(char*, std::array<char*, PENDING_MQTT_MESSAGE_MAX_TOPIC_LEVELS>&, uint8_t&);
  bool __fillPreallocatedPayloadBuffer(const uint8_t*, size_t, size_t, size_t);
#endif
};
}
using HomieInternals::BootNormal;
void incrementDropCounters(uint16_t& current, uint32_t& total) { ++current; ++total; }
#include "../../src/Homie/Boot/BootNormalMqtt.ipp"

void sleepAckSurvivesFullQueue() {
  BootNormal b;
  b._mqttOfflineAck.track(100);
  for (uint16_t id = 1; id <= 100; ++id) b._onMqttPublish(id);
  assert(b.events.size() == 3 && b._pendingMqttAcksDroppedTotal == 97);
  assert(b._mqttOfflineAck.takeAcknowledged());
  assert(!b._mqttOfflineAck.takeAcknowledged());
  b._onMqttPublish(100);  // A duplicate must not trigger a second disconnect.
  assert(!b._mqttOfflineAck.takeAcknowledged());
  b._mqttOfflineAck.track(0);  // Disconnect or failed publish.
  b._onMqttPublish(100);
  b._onMqttPublish(0);
  assert(!b._mqttOfflineAck.takeAcknowledged());
  b._mqttOfflineAck.track(65535);
  b._onMqttPublish(100);
  assert(!b._mqttOfflineAck.takeAcknowledged());
  b._onMqttPublish(65535);
  assert(b._mqttOfflineAck.takeAcknowledged());
  b._mqttOfflineAck.track(1);  // Packet-ID wrap/new request.
  b._onMqttPublish(65535);
  assert(!b._mqttOfflineAck.takeAcknowledged());
  b._onMqttPublish(1);
  assert(b._mqttOfflineAck.takeAcknowledged());
}

void boundedPayload() {
  BootNormal b;
  const size_t limit = b.PENDING_MQTT_MESSAGE_MAX_PAYLOAD_LENGTH;
  std::vector<uint8_t> bytes(limit, 'x');
  std::unique_ptr<char[]> buffer;
  size_t capacity = 0;
  // Oversize declarations must be rejected before allocation, including overflow.
  for (size_t total : {limit + 1, std::numeric_limits<size_t>::max()}) {
    assert(b.__fillPayloadBuffer(buffer, capacity, bytes.data(), 1, 0, total));
    assert(!buffer && capacity == 0);
#if HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED
    assert(b.__fillPreallocatedPayloadBuffer(bytes.data(), 1, 0, total));
#endif
  }
  for (size_t i = 0; i < limit; ++i) {
    assert(b.__fillPayloadBuffer(buffer, capacity, bytes.data() + i, 1, i, limit) == (i + 1 != limit));
#if HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED
    assert(b.__fillPreallocatedPayloadBuffer(bytes.data() + i, 1, i, limit) == (i + 1 != limit));
#endif
  }
  assert(capacity == limit + 1 && buffer[limit] == '\0');
  assert(memcmp(buffer.get(), bytes.data(), limit) == 0);
  char* allocated = buffer.get();
  assert(b.__fillPayloadBuffer(buffer, capacity, bytes.data(), 1, 0, limit + 1));
  assert(b.__fillPayloadBuffer(buffer, capacity, bytes.data(), 1, limit + 1, limit));
  assert(b.__fillPayloadBuffer(buffer, capacity, bytes.data(), 2, limit - 1, limit));
  assert(buffer.get() == allocated && capacity == limit + 1);
  assert(!b.__fillPayloadBuffer(buffer, capacity, bytes.data(), 1, 0, 1));
  assert(buffer[1] == '\0');  // A valid message still works after rejection.
}

#if HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED
void boundedTopicLevels() {
  BootNormal b;
  std::array<char*, BootNormal::PENDING_MQTT_MESSAGE_MAX_TOPIC_LEVELS> levels;
  uint8_t count = 0;
  char full[] = "homie/id/node/property/set";
  assert(b.__splitTopicFixed(full, levels, count) && count == levels.size());
  assert(strcmp(levels[0], "id") == 0 && strcmp(levels[3], "set") == 0);
  char overflow[] = "homie/id/node/property/set/extra";
  assert(!b.__splitTopicFixed(overflow, levels, count) && count == 0);
  char other[] = "other/id/node";
  assert(!b.__splitTopicFixed(other, levels, count) && count == 0);
  char empty[] = "homie/";
  assert(b.__splitTopicFixed(empty, levels, count) && count == 0);
  char broadcast[] = "homie/$broadcast/update";
  assert(b.__splitTopicFixed(broadcast, levels, count) && count == 2);
  assert(strcmp(levels[1], "update") == 0);
}
#endif

int main() {
  sleepAckSurvivesFullQueue();
  boundedPayload();
#if HOMIE_PENDING_MQTT_MESSAGE_PREALLOCATED
  boundedTopicLevels();
#endif
}
