#include "save.h"

#include <Preferences.h>

#include <cstring>

namespace save {
namespace {

constexpr uint32_t kMagic = 0x544C4250;  // 'PBLT' little-endian
constexpr uint16_t kSchema = 9;  // 9: + rotate180; 8: + dripBest, dew, shop; 7: + hatchEpoch; 6: + exercise  // 5: + wandering off + souvenirs; 4: + adultForm, inheritedTrait
// earlier:  // 2: + zoneHours, euSummer; 3: + traits (older schemas load with defaults)
constexpr size_t kMax = 512;

Preferences prefs;
uint32_t g_seq = 0;
bool g_nextIsA = true;

uint32_t crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

struct W {
  uint8_t* b;
  size_t cap, n = 0;
  bool ok = true;
  void u8(uint8_t v) { if (n < cap) b[n++] = v; else ok = false; }
  void u16(uint16_t v) { u8(v); u8(v >> 8); }
  void u32(uint32_t v) { u16(v); u16(v >> 16); }
  void u64(uint64_t v) { u32(uint32_t(v)); u32(uint32_t(v >> 32)); }
};
struct R {
  const uint8_t* b;
  size_t len, n = 0;
  bool ok = true;
  uint8_t u8() { if (n < len) return b[n++]; ok = false; return 0; }
  uint16_t u16() { uint16_t v = u8(); return v | (uint16_t(u8()) << 8); }
  uint32_t u32() { uint32_t v = u16(); return v | (uint32_t(u16()) << 16); }
  uint64_t u64() { uint64_t v = u32(); return v | (uint64_t(u32()) << 32); }
};

struct IOW {
  W* w;
  R* r;
  template <class T> void b(T& x) { if (w) w->u8(uint8_t(x)); else x = static_cast<T>(r->u8()); }
  template <class T> void h(T& x) { if (w) w->u16(uint16_t(x)); else x = static_cast<T>(r->u16()); }
  template <class T> void l(T& x) { if (w) w->u32(uint32_t(x)); else x = static_cast<T>(r->u32()); }
  template <class T> void q(T& x) { if (w) w->u64(uint64_t(x)); else x = static_cast<T>(r->u64()); }
};

// Field list: append only. Changing the order or meaning needs a schema bump + migration.
void fields(IOW& io, pet::PetState& s, uint16_t schema) {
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
  if (schema >= 3)
    for (uint8_t& t : s.traits) io.b(t);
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
}

}  // namespace

size_t encode(const pet::PetState& st, uint8_t* buf, size_t cap) {
  W w{buf, cap};
  w.u32(kMagic);
  w.u16(kSchema);
  w.u32(g_seq);
  w.u16(0);  // length placeholder
  IOW io{&w, nullptr};
  pet::PetState copy = st;
  fields(io, copy, kSchema);
  uint16_t len = uint16_t(w.n + 4);
  buf[10] = uint8_t(len);
  buf[11] = uint8_t(len >> 8);
  w.u32(crc32(buf, w.n));
  return w.ok ? w.n : 0;
}

bool decode(const uint8_t* buf, size_t len, pet::PetState& out) {
  if (len < 16) return false;
  R r{buf, len};
  if (r.u32() != kMagic) return false;
  uint16_t schema = r.u16();
  uint32_t seq = r.u32();
  uint16_t total = r.u16();
  if (schema < 1 || schema > kSchema || total != len) return false;
  uint32_t crc = buf[len - 4] | (buf[len - 3] << 8) | (buf[len - 2] << 16) | (uint32_t(buf[len - 1]) << 24);
  if (crc != crc32(buf, len - 4)) return false;
  pet::PetState tmp;
  R body{buf, len - 4};
  body.n = r.n;
  IOW io{nullptr, &body};
  fields(io, tmp, schema);  // older schemas: new fields keep their defaults
  if (!body.ok) return false;
  out = tmp;
  (void)seq;
  return true;
}

void begin() { prefs.begin("pebblit", false); }

uint32_t lastSeq() { return g_seq; }

static bool readSlot(const char* key, pet::PetState& st, uint32_t& seq, uint8_t* raw, size_t& rawLen) {
  rawLen = prefs.getBytesLength(key);
  if (rawLen == 0 || rawLen > kMax) return false;
  prefs.getBytes(key, raw, rawLen);
  if (!decode(raw, rawLen, st)) return false;
  seq = raw[6] | (raw[7] << 8) | (raw[8] << 16) | (uint32_t(raw[9]) << 24);
  return true;
}

LoadResult load(pet::PetState& out) {
  static uint8_t ra[kMax], rb[kMax];
  size_t la = 0, lb = 0;
  pet::PetState a, b;
  uint32_t sa = 0, sb = 0;
  bool okA = readSlot("petA", a, sa, ra, la);
  bool okB = readSlot("petB", b, sb, rb, lb);
  if (!okA && !okB) {
    if (la || lb) {  // something was there but nothing is valid: keep it for inspection
      if (la) prefs.putBytes("corrupt", ra, la);
      else prefs.putBytes("corrupt", rb, lb);
      return LoadResult::Corrupt;
    }
    return LoadResult::Empty;
  }
  bool useA = okA && (!okB || sa >= sb);
  out = useA ? a : b;
  g_seq = useA ? sa : sb;
  g_nextIsA = !useA;  // overwrite the older slot next time
  return LoadResult::Ok;
}

bool store(const pet::PetState& st) {
  static uint8_t buf[kMax];
  ++g_seq;
  size_t n = encode(st, buf, sizeof(buf));
  if (!n) return false;
  bool ok = prefs.putBytes(g_nextIsA ? "petA" : "petB", buf, n) == n;
  if (ok) g_nextIsA = !g_nextIsA;
  return ok;
}

void appendPast(const char* line) {
  char buf[400];
  size_t n = readPast(buf, sizeof(buf));
  size_t add = strlen(line) + 1;
  while (n + add >= sizeof(buf)) {  // drop the oldest line
    char* nl = strchr(buf, '\n');
    if (!nl) { n = 0; break; }
    size_t cut = size_t(nl - buf) + 1;
    memmove(buf, buf + cut, n - cut + 1);
    n -= cut;
  }
  snprintf(buf + n, sizeof(buf) - n, "%s\n", line);
  prefs.putString("past", buf);
}

size_t readPast(char* out, size_t cap) {
  size_t n = prefs.getString("past", out, cap);
  if (!n) out[0] = 0;
  return strlen(out);
}

void erase() {
  prefs.remove("petA");
  prefs.remove("petB");
  g_seq = 0;
  g_nextIsA = true;
}

}  // namespace save
