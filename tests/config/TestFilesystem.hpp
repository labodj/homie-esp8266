#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>

struct PowerLoss {};
struct Filesystem {
  std::map<std::string, std::string> files;
  std::string shortRead;
  bool shortWrite = false, corruptWrite = false, corruptNextMode = false, failOpen = false;
  std::string failRemove;
  int renameCount = 0, failRename = 0, mutationCount = 0, cutAt = 0;
  void changed() { if (++mutationCount == cutAt) throw PowerLoss{}; }
  struct File {
    Filesystem* fs = nullptr;
    std::string path;
    size_t offset = 0;
    explicit operator bool() const { return fs != nullptr; }
    size_t size() { return fs->files.at(path).size(); }
    size_t write(const uint8_t* data, size_t count) {
      if (fs->shortWrite) --count;
      fs->files[path].assign(reinterpret_cast<const char*>(data), count);
      if (fs->corruptWrite || (fs->corruptNextMode && count && data[0] == '#')) fs->files[path][0] = '!';
      fs->changed();
      return count;
    }
    size_t readBytes(char* data, size_t count) {
      const auto& contents = fs->files.at(path);
      count = std::min(contents.size(), count);
      if (fs->shortRead == path && count) --count;
      contents.copy(data, count);
      return count;
    }
    void flush() { fs->changed(); }
    void close() {}
    int read() { const auto& s = fs->files.at(path); return offset < s.size() ? static_cast<uint8_t>(s[offset++]) : -1; }
  };
  bool exists(const char* path) const { return files.count(path); }
  File open(const char* path, const char* mode) {
    if (failOpen) return {};
    if (mode[0] == 'w') { files[path] = ""; changed(); }
    else if (!exists(path)) return {};
    File result; result.fs = this; result.path = path; return result;
  }
  bool remove(const char* path) {
    if (failRemove == path) return false;
    files.erase(path); changed(); return true;
  }
  bool rename(const char* from, const char* to) {
    if (++renameCount == failRename || !exists(from) || exists(to)) return false;
    files[to] = files[from]; files.erase(from); changed(); return true;
  }
};
