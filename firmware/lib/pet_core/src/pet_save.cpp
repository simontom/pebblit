#include "pet_save.h"

namespace pet {
namespace {

constexpr uint32_t kMagic = 0x544C4250u;  // 'PBLT' little-endian

uint32_t crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

struct Writer {
  uint8_t* b = nullptr;
  size_t cap = 0;
  size_t n = 0;
  bool ok = true;
  void u8(uint8_t v) {
    if (n < cap) b[n++] = v;
    else ok = false;
  }
  void u16(uint16_t v) {
    u8(uint8_t(v));
    u8(uint8_t(v >> 8));
  }
  void u32(uint32_t v) {
    u16(uint16_t(v));
    u16(uint16_t(v >> 16));
  }
  void u64(uint64_t v) {
    u32(uint32_t(v));
    u32(uint32_t(v >> 32));
  }
};

struct Reader {
  const uint8_t* b = nullptr;
  size_t len = 0;
  size_t n = 0;
  bool ok = true;
  uint8_t u8() {
    if (n < len) return b[n++];
    ok = false;
    return 0;
  }
  uint16_t u16() {
    uint16_t lo = u8();
    uint16_t hi = u8();
    return uint16_t(lo | (hi << 8));
  }
  uint32_t u32() {
    uint32_t lo = u16();
    uint32_t hi = u16();
    return lo | (hi << 16);
  }
  uint64_t u64() {
    uint64_t lo = u32();
    uint64_t hi = u32();
    return lo | (hi << 32);
  }
};

struct IOW {
  Writer* w = nullptr;
  Reader* r = nullptr;
  template <class T>
  void b(T& x) {
    if (w) w->u8(uint8_t(x));
    else x = static_cast<T>(r->u8());
  }
  template <class T>
  void h(T& x) {
    if (w) w->u16(uint16_t(x));
    else x = static_cast<T>(r->u16());
  }
  template <class T>
  void l(T& x) {
    if (w) w->u32(uint32_t(x));
    else x = static_cast<T>(r->u32());
  }
  template <class T>
  void q(T& x) {
    if (w) w->u64(uint64_t(x));
    else x = static_cast<T>(r->u64());
  }
};

// Field list: append only. Changing the order or meaning requires a schema bump + migration.
void fields(IOW& io, PetState& s, uint16_t schema) {
  io.b(s.stage);
  for (char& c : s.name) io.b(c);
  io.b(s.full); io.b(s.joy); io.b(s.clean); io.b(s.energy); io.b(s.health); io.b(s.bond);
  io.b(s.sleep);
  io.b(s.sick); io.b(s.dormant); io.b(s.armed); io.b(s.teaGiven); io.b(s.groggy);
  io.h(s.immunityMin); io.h(s.lowCleanMin); io.h(s.restMin); io.h(s.idleMin);
  io.h(s.mossTimer[0]); io.h(s.mossTimer[1]);
  io.l(s.snackAt[0]); io.l(s.snackAt[1]); io.l(s.snackAt[2]);
  io.b(s.reviveActions); io.l(s.reviveStartTick);
  io.b(s.nuzzleToday); io.b(s.bondToday); io.l(s.bondDay);
  for (uint8_t& r : s.routine) io.b(r);
  io.h(s.accFull); io.h(s.accJoy); io.h(s.accEnergy); io.h(s.accHealth);
  for (auto& c : s.calls) {
    io.b(c.active); io.b(c.shown); io.b(c.counted); io.b(c.occasions); io.h(c.ageMin);
  }
  io.h(s.ledger.answered); io.h(s.ledger.unanswered); io.l(s.ledger.sampleSum); io.h(s.ledger.samples);
  io.l(s.lastSimEpoch); io.l(s.tick); io.l(s.stageLivedMin); io.l(s.totalLivedMin);
  io.q(s.rngState); io.q(s.rngInc); io.l(s.motifSeed);
  io.b(s.settings.clock); io.l(s.settings.tzOffsetSec);
  io.h(s.settings.quietStartMin); io.h(s.settings.quietEndMin); io.b(s.settings.paused);
  io.l(s.sendOffAskAtMin);
  io.h(s.inheritedMotif);
  if (schema >= 2) {
    io.b(s.settings.zoneHours); io.b(s.settings.euSummer);
  }
  if (schema >= 3) {
    for (uint8_t& t : s.traits) io.b(t);
  }
  if (schema >= 4) {
    io.b(s.adultForm); io.b(s.inheritedTrait);
  }
  if (schema >= 5) {
    io.h(s.dormantMin); io.b(s.wanderedOff); io.h(s.souvenirs);
  }
  if (schema >= 6) {
    io.b(s.exerciseToday); io.b(s.liftBest); io.b(s.danceBest);
  }
  if (schema >= 7) io.l(s.hatchEpoch);
  if (schema >= 8) {
    io.b(s.dripBest);
    io.h(s.dew);
    io.b(s.dewToday);
    io.b(s.riverBerry);
    io.b(s.roomTheme);
    io.b(s.ownedThemes);
  }
  if (schema >= 9) io.b(s.settings.rotateMode);
  if (schema >= 10) io.b(s.skipBest);
  if (schema >= 11) {
    io.b(s.bedStyle);
    io.b(s.ownedBeds);
    io.b(s.weatherSeenMask);
    io.b(s.seasonSeenMask);
  }
  if (schema >= 12) io.b(s.lambBest);
  if (schema >= 13) io.h(s.ledger.lowSamples);
  if (schema >= 14) {
    io.b(s.formsRaised);
    io.h(s.settings.momentYear);
    io.b(s.settings.momentMask);
  }
}

}  // namespace

size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap) {
  if (!buf || cap < 16) return 0;
  Writer w{buf, cap, 0, true};
  w.u32(kMagic);
  w.u16(kSaveSchema);
  w.u32(seq);
  w.u16(0);  // total length placeholder
  IOW io{&w, nullptr};
  PetState copy = st;
  fields(io, copy, kSaveSchema);
  if (!w.ok || w.n + 4 > cap) return 0;
  uint16_t len = uint16_t(w.n + 4);
  buf[10] = uint8_t(len);
  buf[11] = uint8_t(len >> 8);
  w.u32(crc32(buf, w.n));
  return w.ok ? w.n : 0;
}

bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq) {
  if (!buf || len < 16) return false;
  Reader r{buf, len, 0, true};
  if (r.u32() != kMagic) return false;
  uint16_t schema = r.u16();
  uint32_t seq = r.u32();
  uint16_t total = r.u16();
  if (schema < 1 || schema > kSaveSchema || total != len) return false;
  uint32_t crc = uint32_t(buf[len - 4]) | (uint32_t(buf[len - 3]) << 8) |
                 (uint32_t(buf[len - 2]) << 16) | (uint32_t(buf[len - 1]) << 24);
  if (crc != crc32(buf, len - 4)) return false;
  PetState tmp;
  Reader body{buf, len - 4, r.n, true};
  IOW io{nullptr, &body};
  fields(io, tmp, schema);
  if (!body.ok) return false;
  out = tmp;
  if (outSeq) *outSeq = seq;
  return true;
}

namespace {

int nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool isHexSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

}  // namespace

size_t toHex(const uint8_t* in, size_t n, char* out, size_t cap) {
  if (!in || !out || n == 0 || cap == 0 || n > (cap - 1) / 2) return 0;
  static const char kDigits[] = "0123456789abcdef";
  for (size_t i = 0; i < n; ++i) {
    out[2 * i] = kDigits[in[i] >> 4];
    out[2 * i + 1] = kDigits[in[i] & 0x0Fu];
  }
  out[2 * n] = '\0';
  return 2 * n;
}

size_t fromHex(const char* hex, uint8_t* out, size_t cap) {
  if (!hex || !out) return 0;
  size_t n = 0;
  int hi = -1;
  for (; *hex; ++hex) {
    if (isHexSpace(*hex)) continue;
    int v = nibble(*hex);
    if (v < 0) return 0;
    if (hi < 0) {
      hi = v;
      continue;
    }
    if (n >= cap) return 0;
    out[n++] = uint8_t((hi << 4) | v);
    hi = -1;
  }
  return hi < 0 ? n : 0;
}

}  // namespace pet
