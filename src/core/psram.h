#pragma once
// Keep the ESP32's fast internal memory free for Wi-Fi: large or long-lived data goes in PSRAM.
#include <Arduino.h>
#include <new>
#include "esp_heap_caps.h"
inline void* psAlloc(size_t n) {                      // PSRAM, or internal memory if PSRAM is unavailable
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(n);
}
template <class T> T* psNew() { return new (psAlloc(sizeof(T))) T(); }
template <class T> T* psNewArray(size_t n) { T* a = (T*)psAlloc(sizeof(T) * n); for (size_t i = 0; i < n; i++) new (&a[i]) T(); return a; }
