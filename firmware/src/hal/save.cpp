#include "save.h"

#include <Preferences.h>

#include <cstdio>
#include <cstring>

#include "pet_save.h"

namespace save {
namespace {

constexpr size_t kMax = pet::kSaveMaxBytes;

Preferences prefs;
uint32_t g_seq = 0;
bool g_nextIsA = true;

bool readSlot(const char* key, pet::PetState& st, uint32_t& seq, uint8_t* raw, size_t& rawLen) {
  rawLen = prefs.getBytesLength(key);
  if (rawLen == 0 || rawLen > kMax) return false;
  prefs.getBytes(key, raw, rawLen);
  return pet::decodeSave(raw, rawLen, st, &seq);
}

}  // namespace

size_t encode(const pet::PetState& st, uint8_t* buf, size_t cap) {
  return pet::encodeSave(st, g_seq, buf, cap);
}

bool decode(const uint8_t* buf, size_t len, pet::PetState& out) {
  return pet::decodeSave(buf, len, out, nullptr);
}

void begin() { prefs.begin("pebblit", false); }

uint32_t lastSeq() { return g_seq; }

LoadResult load(pet::PetState& out) {
  static uint8_t ra[kMax], rb[kMax];
  size_t la = 0, lb = 0;
  pet::PetState a, b;
  uint32_t sa = 0, sb = 0;
  bool okA = readSlot("petA", a, sa, ra, la);
  bool okB = readSlot("petB", b, sb, rb, lb);
  if (!okA && !okB) {
    if (la || lb) {
      if (la) prefs.putBytes("corrupt", ra, la);
      else prefs.putBytes("corrupt", rb, lb);
      return LoadResult::Corrupt;
    }
    return LoadResult::Empty;
  }
  bool useA = okA && (!okB || sa >= sb);
  out = useA ? a : b;
  g_seq = useA ? sa : sb;
  g_nextIsA = !useA;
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
  size_t add = std::strlen(line) + 1;
  while (n + add >= sizeof(buf)) {
    char* nl = std::strchr(buf, '\n');
    if (!nl) {
      n = 0;
      break;
    }
    size_t cut = size_t(nl - buf) + 1;
    std::memmove(buf, buf + cut, n - cut + 1);
    n -= cut;
  }
  std::snprintf(buf + n, sizeof(buf) - n, "%s\n", line);
  prefs.putString("past", buf);
}

size_t readPast(char* out, size_t cap) {
  size_t n = prefs.getString("past", out, cap);
  if (!n) out[0] = 0;
  return std::strlen(out);
}

bool loadPals(pet::Pals& out) {
  uint8_t raw[64];  // room for a longer record of a later firmware; getBytes() reads nothing when it is too small
  const size_t n = prefs.getBytes("pals", raw, sizeof(raw));
  return pet::decodePals(raw, n, out);
}

bool storePals(const pet::Pals& pals) {
  uint8_t raw[pet::kPalsBytes];
  const size_t n = pet::encodePals(pals, raw, sizeof(raw));
  return n && prefs.putBytes("pals", raw, n) == n;
}

bool loadKnown(pet::KnownFriends& out) {
  uint8_t raw[128];  // as for `pals`
  const size_t n = prefs.getBytes("friends", raw, sizeof(raw));
  return pet::decodeKnown(raw, n, out);
}

bool storeKnown(const pet::KnownFriends& known) {
  uint8_t raw[pet::kKnownBytes];
  const size_t n = pet::encodeKnown(known, raw, sizeof(raw));
  return n && prefs.putBytes("friends", raw, n) == n;
}

void forgetKnown() { prefs.remove("friends"); }

void mergeJournalForms(pet::PetState& st) {
  char past[400];
  readPast(past, sizeof(past));
  st.formsRaised = uint8_t(st.formsRaised | pet::formsInJournal(past));
}

void erase() {
  prefs.remove("petA");
  prefs.remove("petB");
  forgetKnown();  // `pals` may stay: another pet has other days
  g_seq = 0;
  g_nextIsA = true;
}

}  // namespace save
