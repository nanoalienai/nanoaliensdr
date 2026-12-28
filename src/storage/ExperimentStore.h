#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <cstring>

namespace nexus {

class ExperimentStore {
 public:
  static constexpr const char* Path = "/experiments.jsonl";
  static constexpr size_t MaxBytes = 65536;
  static constexpr uint16_t MaxRecords = 256;

  bool begin() {
    if (!LittleFS.exists(Path)) {
      File created = LittleFS.open(Path, FILE_WRITE);
      if (!created) return false;
      created.close();
    }
    File f = LittleFS.open(Path, FILE_READ);
    if (!f) return false;
    records_ = 0;
    sequence_ = 0;
    while (f.available()) {
      String line = f.readStringUntil('\n');
      if (line.length() == 0 || !validLine(line)) continue;
      JsonDocument envelope;
      if (deserializeJson(envelope, line)) continue;
      JsonDocument body;
      const char* raw = envelope["body"] | "";
      if (deserializeJson(body, raw)) continue;
      ++records_;
      const uint32_t seq = body["seq"] | 0U;
      if (seq > sequence_) sequence_ = seq;
    }
    f.close();
    return true;
  }

  bool append(const String& kind, const String& note) {
    if (kind.length() == 0 || kind.length() > 24 || note.length() == 0 || note.length() > 220) return false;
    if (records_ >= MaxRecords) return false;
    File existing = LittleFS.open(Path, FILE_READ);
    if (!existing) return false;
    const size_t currentBytes = existing.size();
    bool needsSeparator = false;
    if (currentBytes > 0) {
      if (!existing.seek(currentBytes - 1, SeekSet)) { existing.close(); return false; }
      const int lastByte = existing.read();
      if (lastByte < 0) { existing.close(); return false; }
      needsSeparator = lastByte != '\\n';
    }
    existing.close();
    if (currentBytes >= MaxBytes - 900) return false;

    JsonDocument body;
    body["schema"] = 1;
    body["seq"] = sequence_ + 1;
    body["uptime_ms"] = millis();
    body["kind"] = kind;
    body["note"] = note;
    String raw;
    serializeJson(body, raw);

    JsonDocument envelope;
    envelope["body"] = raw;
    envelope["crc32"] = crc32(reinterpret_cast<const uint8_t*>(raw.c_str()), raw.length());
    String line;
    serializeJson(envelope, line);
    line += '\n';

    File f = LittleFS.open(Path, FILE_APPEND);
    if (!f) return false;
    if (needsSeparator && f.print('\\n') != 1) { f.close(); return false; }
    const size_t written = f.print(line);
    f.flush();
    f.close();
    if (written != line.length()) return false;
    ++sequence_;
    ++records_;
    return true;
  }

  void read(JsonArray destination, const String& query = "") {
    File f = LittleFS.open(Path, FILE_READ);
    if (!f) return;
    while (f.available()) {
      String line = f.readStringUntil('\n');
      if (line.length() == 0 || !validLine(line)) continue;
      JsonDocument envelope;
      if (deserializeJson(envelope, line)) continue;
      JsonDocument body;
      const char* raw = envelope["body"] | "";
      if (deserializeJson(body, raw)) continue;
      if (query.length() && String(raw).indexOf(query) < 0) continue;
      destination.add(body);
    }
    f.close();
  }

  uint16_t count() const { return records_; }
  uint32_t lastSequence() const { return sequence_; }

 private:
  uint16_t records_ = 0;
  uint32_t sequence_ = 0;

  static uint32_t crc32(const uint8_t* data, size_t length) {
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0; i < length; ++i) {
      crc ^= data[i];
      for (uint8_t bit = 0; bit < 8; ++bit)
        crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));
    }
    return ~crc;
  }

  static bool validLine(const String& line) {
    JsonDocument envelope;
    if (deserializeJson(envelope, line)) return false;
    const char* raw = envelope["body"] | nullptr;
    if (!raw) return false;
    const uint32_t expected = envelope["crc32"] | 0U;
    return crc32(reinterpret_cast<const uint8_t*>(raw), strlen(raw)) == expected;
  }
};

} // namespace nexus
