// Sealed phone-portal responses (Feature 5b): every byte after the HTTP headers is encrypted and MACed
// (pet::ResponseSealer); the page script verifies the whole reply before use.
#include <Arduino.h>
#include <WiFi.h>

#include <cstring>

#include "portal_internal.h"

namespace app {
namespace portal {

void ClientOut::flush() {
  sendBytes(buf_, used_);
  used_ = 0;
}

void ClientOut::write(const char* s, size_t n) {
  while (n) {
    size_t take = sizeof(buf_) - used_ < n ? sizeof(buf_) - used_ : n;
    std::memcpy(buf_ + used_, s, take);
    used_ += take;
    s += take;
    n -= take;
    if (used_ == sizeof(buf_)) flush();
  }
}

SealWriter::SealWriter(Reply status) {
  sendHead(200, "application/octet-stream");
  sealer_.begin(g->keys, g->req, uint8_t(status), buf_);
  used_ = 1;
}

void SealWriter::flush() {
  out_.write(reinterpret_cast<const char*>(buf_), used_);  // ciphertext only
  used_ = 0;
}

void SealWriter::write(const char* s, size_t n) {
  while (n) {
    size_t take = sizeof(buf_) - used_ < n ? sizeof(buf_) - used_ : n;
    std::memcpy(buf_ + used_, s, take);
    sealer_.write(buf_ + used_, take);
    used_ += take;
    s += take;
    n -= take;
    if (used_ == sizeof(buf_)) flush();
  }
}

void SealWriter::end() {
  flush();
  size_t n = sealer_.finish(g->sealBuf, sizeof(g->sealBuf));
  out_.write(reinterpret_cast<const char*>(g->sealBuf), n);
  out_.flush();
  std::memset(buf_, 0, sizeof(buf_));
}

}  // namespace portal
}  // namespace app
