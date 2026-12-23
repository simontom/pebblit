// Integers are little-endian and go byte by byte, never by copying a struct: every chip and compiler agrees.
#include "party_wire.h"

#include <algorithm>
#include <cstring>

#include "name_rules.h"

namespace pet {
namespace {

constexpr uint8_t kMagic[3] = {'P', 'b', 'G'};
enum class FrameType : uint8_t { Table = 1, Seat = 2 };
constexpr uint8_t kFlagGoodbye = 1u << 0, kFlagSlowDance = 1u << 1;
constexpr size_t kHeaderLen = 16, kTableHeadLen = 32, kSeatRecordLen = 36;
constexpr size_t tableFrameLen(uint8_t seats) { return kTableHeadLen + seats * kSeatRecordLen; }
static_assert(tableFrameLen(kWireSeats) <= kFrameMax, "a full table fits into one frame");

constexpr uint8_t kGameCount = uint8_t(Game::Lamb) + 1, kKnownGames = (1u << kGameCount) - 1u;
constexpr uint8_t kMotifColourMax = 3, kMotifLenMin = 2, kMotifLenMax = 5;  // Pet::motif()
constexpr uint8_t kLookRaindrop = 1u << 0, kLookSick = 1u << 1;
constexpr uint8_t kActsMask = 0x0F, kPlayingMask = 0x7F;  // the other bits are free: a later version may use them
constexpr uint8_t kNoSeat = 0xFF;

constexpr uint8_t nibbles(uint8_t low, uint8_t high) { return uint8_t((low & 0x0Fu) | (high << 4)); }

// Copies the name without the spaces around it; the rest of `out` becomes NUL.
void trimName(const char* raw, char (&out)[kCardNameLen + 1]) {
  const char* end = std::find(raw, raw + kCardNameLen, '\0');
  while (raw < end && *raw == ' ') ++raw;
  while (raw < end && end[-1] == ' ') --end;
  std::fill(std::copy(raw, end, out), out + sizeof(out), '\0');
}

// --- sending

// Puts bytes in wire order. The caller has checked that the whole frame fits.
struct Out {
  uint8_t* at;
  void u8(uint8_t v) { *at++ = v; }
  void u16(uint16_t v) {
    u8(uint8_t(v));
    u8(uint8_t(v >> 8));
  }
  void u32(uint32_t v) {
    u16(uint16_t(v));
    u16(uint16_t(v >> 16));
  }
};

void putHeader(Out& out, FrameType type, uint8_t flags, const FrameHeader& head) {
  for (uint8_t letter : kMagic) out.u8(letter);
  out.u8(kWireVersion);
  out.u8(uint8_t(type));
  out.u8(flags);
  out.u16(head.seq);
  out.u32(head.table);
  out.u32(head.from);
}

void putCard(Out& out, const PartyCard& card) {
  char name[kCardNameLen + 1];
  trimName(card.name, name);
  for (uint8_t i = 0; i < kCardNameLen; ++i) out.u8(uint8_t(name[i]));
  out.u8(uint8_t(card.stage));
  out.u8(uint8_t((card.favourite == Food::Raindrop ? kLookRaindrop : 0u) | (card.sick ? kLookSick : 0u)));
  for (const Pet::MotifStep& step : card.motif) out.u8(nibbles(step.colour, step.len));
  out.u8(card.games);
}

void putLive(Out& out, const PartyLive& live) {
  out.u8(live.gestures);
  out.u8(live.supper);
  out.u8(live.acts);
  out.u8(live.serving);
  out.u8(live.servedMask);
  out.u8(live.round);
  out.u8(live.playing);
  out.u8(live.score);
  out.u8(live.proposal);
}

// An empty seat goes as zeros, whatever its record still holds.
void putSeatRecord(Out& out, const SeatRecord& seat) {
  if (seat.state == SeatState::Empty) {
    for (size_t i = 0; i < kSeatRecordLen; ++i) out.u8(0);
    return;
  }
  out.u8(uint8_t(seat.state));
  for (uint8_t byte : seat.mac) out.u8(byte);
  out.u32(seat.nonce);
  putCard(out, seat.card);
  putLive(out, seat.live);
}

// --- receiving: every take function returns false when a field is out of range

// Takes bytes in wire order. The caller has checked the length.
struct In {
  const uint8_t* at;
  uint8_t u8() { return *at++; }
  uint16_t u16() {
    const uint8_t low = u8();
    return uint16_t(low | (u8() << 8));
  }
  uint32_t u32() {
    const uint16_t low = u16();
    return low | (uint32_t(u16()) << 16);
  }
};

bool takeName(In& in, char (&name)[kCardNameLen + 1]) {
  char raw[kCardNameLen];
  bool ended = false;
  for (char& ch : raw) {
    ch = char(in.u8());
    ended = ended || ch == '\0';
    if (ended ? ch != '\0' : !nameCharOk(ch)) return false;
  }
  trimName(raw, name);
  return true;
}

bool takeCard(In& in, PartyCard& card) {
  if (!takeName(in, card.name)) return false;
  const uint8_t stage = in.u8();
  card.stage = stage < kStageCount ? Stage(stage) : Stage::Cobble;  // a form of a later version
  const uint8_t look = in.u8();
  card.favourite = (look & kLookRaindrop) ? Food::Raindrop : Food::Cracker;
  card.sick = (look & kLookSick) != 0;
  for (Pet::MotifStep& step : card.motif) {
    const uint8_t both = in.u8();
    step.colour = both & 0x0F;
    step.len = both >> 4;
    if (step.colour > kMotifColourMax || step.len < kMotifLenMin || step.len > kMotifLenMax) return false;
  }
  card.games = in.u8() & kKnownGames;
  return card.stage != Stage::Dewstone;  // a Dewstone cannot visit
}

// Its ranges depend on the table: see liveFits().
void takeLive(In& in, PartyLive& live) {
  live.gestures = in.u8();
  live.supper = in.u8();
  live.acts = in.u8() & kActsMask;
  live.serving = in.u8();
  live.servedMask = in.u8();
  live.round = in.u8();
  live.playing = in.u8() & kPlayingMask;
  live.score = in.u8();
  live.proposal = in.u8();
}

// `index` is its place in a table of `seats` seats.
bool takeSeatRecord(In& in, uint8_t index, uint8_t seats, SeatRecord& seat) {
  seat.state = SeatState(in.u8());
  if (seat.state == SeatState::Empty) {
    in.at += kSeatRecordLen - 1;  // not read
    return true;
  }
  for (uint8_t& byte : seat.mac) byte = in.u8();
  seat.nonce = in.u32();
  if (seat.state > SeatState::Held || seat.nonce == 0 || !takeCard(in, seat.card)) return false;
  takeLive(in, seat.live);
  return liveFits(seat.live, index, seats);
}

// The ranges before the seat records; these values are used as indexes.
bool tableHeadOk(const TableFrame& t) {
  return t.hostSeat < t.seatCount && t.guestsHeard < t.seatCount && t.phase <= PartyPhase::Results &&
         uint8_t(t.game) < kGameCount && t.proposer < t.seatCount && t.course <= Course::Card &&
         (t.players >> t.seatCount) == 0;
}

// Only the board on the host's seat may speak for the table.
bool hostOk(const TableFrame& t, const uint8_t srcMac[6]) {
  const SeatRecord& host = t.seats[t.hostSeat];
  return host.state == SeatState::Here && host.nonce == t.head.from &&
         std::memcmp(host.mac, srcMac, sizeof(host.mac)) == 0;
}

// A game on offer or running belongs to somebody; a round that is over may outlive its proposer.
bool proposerOk(const TableFrame& t) {
  const bool needed = t.phase >= PartyPhase::Offer && t.phase <= PartyPhase::Playing;
  return !needed || t.seats[t.proposer].state != SeatState::Empty;
}

bool present(const SeatRecord& seat) { return seat.state == SeatState::Here || seat.state == SeatState::Away; }

// One nonce, one seat. One board, one seat too, but a restarted board may still have its old one held.
bool seatsDiffer(const TableFrame& t) {
  for (uint8_t i = 0; i < t.seatCount; ++i) {
    const SeatRecord& a = t.seats[i];
    if (a.state == SeatState::Empty) continue;
    for (uint8_t k = 0; k < i; ++k) {
      const SeatRecord& b = t.seats[k];
      if (b.state == SeatState::Empty) continue;
      if (a.nonce == b.nonce) return false;
      if (present(a) && present(b) && std::memcmp(a.mac, b.mac, sizeof(a.mac)) == 0) return false;
    }
  }
  return true;
}

// `len` is that of the whole frame.
bool takeTableFrame(In& in, size_t len, TableFrame& t) {
  t.epoch = in.u8();
  const uint8_t host = in.u8();
  t.hostSeat = host & 0x0F;
  t.guestsHeard = host >> 4;
  t.seatCount = in.u8();
  if (t.seatCount < kWireSeatsMin || t.seatCount > kWireSeats || len < tableFrameLen(t.seatCount)) return false;
  t.phase = PartyPhase(in.u8());
  t.left10ms = in.u16();
  t.round = in.u8();
  const uint8_t game = in.u8();
  t.game = Game(game & 0x0F);
  t.proposer = game >> 4;
  t.seed = in.u32();
  t.course = Course(in.u8());
  t.supper = in.u8();
  t.players = in.u8();
  t.gamesRev = in.u8();
  if (!tableHeadOk(t)) return false;
  for (uint8_t i = 0; i < t.seatCount; ++i) {
    if (!takeSeatRecord(in, i, t.seatCount, t.seats[i])) return false;
  }
  return proposerOk(t) && seatsDiffer(t);
}

bool takeSeatFrame(In& in, SeatFrame& seat) {
  seat.to = in.u32();
  const uint8_t want = in.u8();
  if (seat.to == 0 || want < uint8_t(SeatWant::Knock) || want > uint8_t(SeatWant::Leave)) return false;
  seat.want = SeatWant(want);
  seat.epoch = in.u8();
  seat.newestRound = in.u8();
  seat.gamesRev = in.u8();
  if (!takeCard(in, seat.card)) return false;
  takeLive(in, seat.live);
  return liveFits(seat.live, kNoSeat, kWireSeats);  // it does not say on which seat it sits
}

}  // namespace

bool liveFits(const PartyLive& live, uint8_t seat, uint8_t seats) {
  if (live.roundState() > RoundState::Left || live.proposal > kGameCount) return false;
  if (live.servedSeat() >= seats || (live.servedMask >> seats) != 0) return false;
  return seat >= seats || ((live.servedMask >> seat) & 1u) == 0;  // nobody serves itself
}

size_t encode(const TableFrame& frame, uint8_t* out, size_t cap) {
  const size_t len = tableFrameLen(frame.seatCount);
  if (frame.seatCount > kWireSeats || cap < len) return 0;
  Out to{out};
  const uint8_t flags = uint8_t((frame.goodbye ? kFlagGoodbye : 0u) | (frame.slowDance ? kFlagSlowDance : 0u));
  putHeader(to, FrameType::Table, flags, frame.head);
  to.u8(frame.epoch);
  to.u8(nibbles(frame.hostSeat, frame.guestsHeard));
  to.u8(frame.seatCount);
  to.u8(uint8_t(frame.phase));
  to.u16(frame.left10ms);
  to.u8(frame.round);
  to.u8(nibbles(uint8_t(frame.game), frame.proposer));
  to.u32(frame.seed);
  to.u8(uint8_t(frame.course));
  to.u8(frame.supper);
  to.u8(frame.players);
  to.u8(frame.gamesRev);
  for (uint8_t i = 0; i < frame.seatCount; ++i) putSeatRecord(to, frame.seats[i]);
  return len;
}

size_t encode(const SeatFrame& frame, uint8_t* out, size_t cap) {
  if (cap < kSeatFrameLen) return 0;
  Out to{out};
  putHeader(to, FrameType::Seat, 0, frame.head);
  to.u32(frame.to);
  to.u8(uint8_t(frame.want));
  to.u8(frame.epoch);
  to.u8(frame.newestRound);
  to.u8(frame.gamesRev);
  putCard(to, frame.card);
  putLive(to, frame.live);
  return kSeatFrameLen;
}

FrameKind decode(const uint8_t* data, size_t len, const uint8_t srcMac[6], TableFrame& table, SeatFrame& seat) {
  if (data == nullptr || len < kHeaderLen || std::memcmp(data, kMagic, sizeof(kMagic)) != 0) return FrameKind::Bad;
  In in{data + sizeof(kMagic)};
  const uint8_t version = in.u8(), type = in.u8(), flags = in.u8();
  FrameHeader head;
  head.seq = in.u16();
  head.table = in.u32();
  head.from = in.u32();
  if (head.table == 0 || head.from == 0) return FrameKind::Bad;
  if (type == uint8_t(FrameType::Seat)) {
    if (version != kWireVersion || len < kSeatFrameLen) return FrameKind::Bad;
    seat.head = head;
    return takeSeatFrame(in, seat) ? FrameKind::Seat : FrameKind::Bad;
  }
  if (type != uint8_t(FrameType::Table)) return FrameKind::Bad;
  table = {};
  table.head = head;
  if (version != kWireVersion) return FrameKind::OtherVersionTable;
  table.goodbye = (flags & kFlagGoodbye) != 0;
  table.slowDance = (flags & kFlagSlowDance) != 0;
  if (len < kTableHeadLen || !takeTableFrame(in, len, table)) return FrameKind::Bad;
  return hostOk(table, srcMac) ? FrameKind::Table : FrameKind::Bad;
}

}  // namespace pet
