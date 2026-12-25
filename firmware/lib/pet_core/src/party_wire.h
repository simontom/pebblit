// The bytes that the boards of a party send each other (Feature 7). Pure C++17: no radio in here.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

namespace pet {

constexpr uint8_t kWireMagic[3] = {'P', 'b', 'G'};     // every frame starts with it, in every version
constexpr uint8_t kWireVersion = 1;
constexpr uint8_t kPartyMax = 4;                       // seats at a table of this version
constexpr uint8_t kWireSeatsMin = 2, kWireSeats = 6;   // seats that a frame can carry
constexpr size_t kFrameMax = 249, kSeatFrameLen = 49;  // ESP-NOW takes less than 250 bytes
constexpr uint16_t kNoLimit = 0xFFFF;                  // TableFrame::left10ms
constexpr uint8_t kCardNameLen = 8, kMotifSteps = 5;

constexpr uint8_t bitOf(uint8_t place) { return uint8_t(1u << place); }  // in a mask of seats, games or dishes

// Values on the air: append only.
enum class PartyPhase : uint8_t { Gather, Supper, Offer, Countdown, Playing, Results };
enum class Course : uint8_t { Hello, Bring, Look, Serve, Thanks, Finale, Card };
enum class SeatState : uint8_t { Empty, Here, Away, Held };  // Held: gone, but its points count until Results ends
enum class SeatWant : uint8_t { Knock = 1, Sit, Leave };
enum class RoundState : uint8_t { None, Watch, Ready, Playing, Done, Left };
enum class Dish : uint8_t { None, Cracker, Raindrop, Berry };
enum class ThankYou : uint8_t { None, Splash, Glow, Hop };
static_assert(uint8_t(Dish::Berry) == 3 && uint8_t(ThankYou::Hop) == 3, "two bits each on the air: both are full");

// Who the pet is. A default one is not ready to be sent: motif steps are 2-5 long.
struct PartyCard {
  char name[kCardNameLen + 1] = "";  // "" = unnamed
  Stage stage = Stage::Pebbling;
  Food favourite = Food::Cracker;
  bool sick = false;
  Pet::MotifStep motif[kMotifSteps] = {};
  uint8_t games = 0;  // games it can play, bit int(Game)
};

// What the player is doing: the 9 bytes as they travel. The packed ones are read and set by the functions.
struct PartyLive {
  uint8_t gestures = 0;    // packed: wave and glow counter
  uint8_t supper = 0;      // number of the supper it is eating or ate last, 0 = none
  uint8_t acts = 0;        // packed: dish brought, thank-you
  uint8_t serving = 0;     // packed: serve counter, seat served last
  uint8_t servedMask = 0;  // seats it has served this supper, one bit each
  uint8_t round = 0;       // last game round it answered; without an answer: the round of its proposal
  uint8_t playing = 0;     // packed: round state, new best, choosing a game, had its supper today
  uint8_t score = 0;
  uint8_t proposal = 0;    // proposed game + 1, 0 = none

  // Counters wrap at 16 (wave, glow) and 32 (serves).
  uint8_t wave() const { return bits(gestures, 0, 4); }
  void setWave(uint8_t count) { setBits(gestures, 0, 4, count); }
  uint8_t glow() const { return bits(gestures, 4, 4); }
  void setGlow(uint8_t count) { setBits(gestures, 4, 4, count); }
  uint8_t serves() const { return bits(serving, 0, 5); }
  void setServes(uint8_t count) { setBits(serving, 0, 5, count); }
  uint8_t servedSeat() const { return bits(serving, 5, 3); }
  void setServedSeat(uint8_t seat) { setBits(serving, 5, 3, seat); }

  Dish brought() const { return Dish(bits(acts, 0, 2)); }
  void setBrought(Dish dish) { setBits(acts, 0, 2, uint8_t(dish)); }
  ThankYou thanks() const { return ThankYou(bits(acts, 2, 2)); }
  void setThanks(ThankYou thanks) { setBits(acts, 2, 2, uint8_t(thanks)); }

  RoundState roundState() const { return RoundState(bits(playing, 0, 4)); }
  void setRoundState(RoundState state) { setBits(playing, 0, 4, uint8_t(state)); }
  bool best() const { return bits(playing, 4, 1) != 0; }
  void setBest(bool on) { setBits(playing, 4, 1, on); }
  bool choosing() const { return bits(playing, 5, 1) != 0; }
  void setChoosing(bool on) { setBits(playing, 5, 1, on); }
  bool fedToday() const { return bits(playing, 6, 1) != 0; }
  void setFedToday(bool on) { setBits(playing, 6, 1, on); }

 private:
  static uint8_t bits(uint8_t byte, unsigned shift, unsigned width) {
    return uint8_t((byte >> shift) & ((1u << width) - 1u));
  }
  static void setBits(uint8_t& byte, unsigned shift, unsigned width, uint8_t value) {
    const unsigned mask = ((1u << width) - 1u) << shift;
    byte = uint8_t((byte & ~mask) | ((unsigned(value) << shift) & mask));
  }
};

struct FrameHeader {
  uint16_t seq = 0;    // +1 per frame sent
  uint32_t table = 0;  // random, never 0
  uint32_t from = 0;   // the sender's nonce of this session, never 0
};

struct SeatRecord {
  SeatState state = SeatState::Empty;
  uint8_t mac[6] = {};
  uint32_t nonce = 0;
  PartyCard card;
  PartyLive live;
};

inline bool present(const SeatRecord& seat) { return seat.state == SeatState::Here || seat.state == SeatState::Away; }

// TABLE, host to all: what everybody draws.
struct TableFrame {
  FrameHeader head;
  bool goodbye = false;     // the host goes home
  bool slowDance = false;
  uint8_t epoch = 0;        // +1 at each handover, compared wrap-safe as int8
  uint8_t hostSeat = 0;
  uint8_t guestsHeard = 0;  // guests the host itself heard in the last 2.5 s
  uint8_t seatCount = kPartyMax;
  PartyPhase phase = PartyPhase::Gather;
  uint16_t left10ms = kNoLimit;  // time left in the phase or course
  uint8_t round = 0;        // game round, skips 0
  Game game = Game::Leaves;
  uint8_t proposer = 0;     // seat that proposed the game; may be Empty by now
  uint32_t seed = 0;        // of the game
  Course course = Course::Hello;
  uint8_t supper = 0;       // supper number, skips 0; 0 = none yet
  uint8_t players = 0;      // of this round, one bit per seat
  uint8_t gamesRev = 0;
  SeatRecord seats[kWireSeats] = {};
};

// SEAT, guest to host.
struct SeatFrame {
  FrameHeader head;
  uint32_t to = 0;  // nonce of the host it means
  SeatWant want = SeatWant::Knock;
  uint8_t epoch = 0;        // the one it saw last
  uint8_t newestRound = 0;  // newest game round it ever saw at this table
  uint8_t gamesRev = 0;
  PartyCard card;
  PartyLive live;
};

// Writes the frame and returns its length; 0 when it does not fit into `cap`.
size_t encode(const TableFrame& frame, uint8_t* out, size_t cap);
size_t encode(const SeatFrame& frame, uint8_t* out, size_t cap);

// May this Live stand on seat `seat` of a table with `seats` seats? Never on a seat that the table does not have.
// Everybody drops a table that holds one which may not, so a host asks before it copies what a guest sent (whose
// seat may have changed since it served somebody).
bool liveFits(const PartyLive& live, uint8_t seat, uint8_t seats);

enum class FrameKind : uint8_t { Bad, Table, Seat, OtherVersionTable };

// The only way in for bytes from the air (`srcMac` = the radio's source address). One bad field drops the whole
// frame, so what is accepted may be used as an enum, as text or as an index into kWireSeats (not kPartyMax!) places
// without another check. Two checks stay with the caller: a table with more than kPartyMax seats counts as one of
// another version, and a guest's Live needs liveFits(). Only the frame that the answer names is filled in, of
// another version's table only `head`, `goodbye` and `slowDance`; after Bad both hold leftovers.
FrameKind decode(const uint8_t* data, size_t len, const uint8_t srcMac[6], TableFrame& table, SeatFrame& seat);

}  // namespace pet
