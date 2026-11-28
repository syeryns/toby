#include "flashstore.h"
#include <LittleFS.h>

bool FlashStorage::begin() { return LittleFS.begin(true); }

size_t FlashStorage::size(const char *path) {
  if (!LittleFS.exists(path)) return 0;
  File f = LittleFS.open(path, "r");
  if (!f) return 0;
  size_t n = f.size();
  f.close();
  return n;
}

bool FlashStorage::read(const char *path, void *buf, size_t len) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  size_t got = f.read((uint8_t *)buf, len);
  f.close();
  return got == len;
}

bool FlashStorage::write(const char *path, const void *buf, size_t len) {
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  size_t put = f.write((const uint8_t *)buf, len);
  f.close();
  return put == len;
}

bool FlashStorage::append(const char *path, const void *buf, size_t len) {
  File f = LittleFS.open(path, "a");
  if (!f) return false;
  size_t put = f.write((const uint8_t *)buf, len);
  f.close();
  return put == len;
}

void FlashStorage::remove(const char *path) {
  if (LittleFS.exists(path)) LittleFS.remove(path);
}
