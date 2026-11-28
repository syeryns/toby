// 보드 안 플래시(LittleFS)에 파일로 저장하는 Storage
#pragma once
#include "daylog.h"

struct FlashStorage : Storage {
  bool begin();  // 처음이면 저장 공간을 정리(포맷)해서 준비
  size_t size(const char *path) override;
  bool read(const char *path, void *buf, size_t len) override;
  bool write(const char *path, const void *buf, size_t len) override;
  bool append(const char *path, const void *buf, size_t len) override;
  void remove(const char *path) override;
};
