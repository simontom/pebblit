// A visit (Feature 7): who sits at which table, and who keeps it. The rules are the section "Session state machine" of
// docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md. Pure C++17: the same object runs on the board, in the tests and
// as a virtual friend.
#pragma once
#include <cstddef>
#include <cstdint>

#include "party_lists.h"
#include "party_news.h"
#include "party_wire.h"
#include "pcg32.h"
#include "time_math.h"

namespace pet {

constexpr uint32_t kSendMs = 200, kSendJitterMs = 40, kSendGapMs = 60;  // beacon, up to that much later, shortest gap
constexpr uint32_t kQuietMs = 5000;  // my host is silent for longer: a new one may take its place
constexpr uint32_t kJoinMs = 5000;  // give up knocking
constexpr uint32_t kRingMs = 1000;  // hosts that knock at each other's leaf: one goes back to its own
constexpr uint32_t kClaimMs = 100, kClaimGapMs = 1500;  // after the host's goodbye, and more for each pet before me
constexpr uint32_t kRivalMs = 150;  // a second host of my table counts when it was heard twice, that far apart
constexpr uint32_t kHoldSeatsMs = 4000;  // a stranger waits that long for a seat; shorter than kJoinMs, or it gives up
constexpr uint32_t kConfirmMs = 1000;  // a new host waits that long for its guests before it starts something
constexpr uint32_t kStallMs = 500;  // a longer gap between two calls is my own deafness, nobody else's silence
constexpr uint32_t kPartMs = 250;  // from leave() until the radio may stop, if all goodbyes are out
constexpr uint8_t kGoodbyes = 3, kNoSeat = 0xFF;
// A round or supper number counts when it is at most that far ahead. My host may be further, because I can come back
// after a long evening. From anybody else it is a broken number, and after it all that the others know would look
// newer.
constexpr uint8_t kNumbersAhead = 16, kHostAhead = 127;
constexpr uint8_t kFramesPerLoop = 16;

// Where a session sends its frames: the radio of the board, or a simulated one.
class IPartyAir {
 public:
  virtual ~IPartyAir() = default;
  virtual void send(const uint8_t* data, size_t len) = 0;
};

enum class PartyState : uint8_t { Off, Looking, Joining, Seated, Rejoining, Hosting, Parting };

// Drawn after the radio is on: only then is esp_random() truly random.
struct PartyIdentity {
  uint8_t mac[6] = {};
  uint32_t nonce = 0;  // must not stay 0: that is nobody, and all others drop the frames of nobody
  uint32_t seed = 0;
};

class Party {
 public:
  explicit Party(IPartyAir& air) : air_(&air) {}

  void open(uint32_t now, const PartyIdentity& me, const PartyCard& card);  // while Parting: runs after it
  void setLeaf(uint32_t now);
  bool join(uint32_t now, uint8_t listIndex);  // false: that leaf cannot be joined now
  void cancelJoin(uint32_t now);
  void leave(uint32_t now);

  void setCard(const PartyCard& card);
  void setGamesRev(uint8_t rev) { gamesRev_ = rev; }  // the rules of my games; a friend with others has no game for us
  PartyLive& live() { return live_; }
  const PartyLive& live() const { return live_; }
  void touch() { changed_ = true; }  // call it after a change of live(): the others hear of it at once

  // As the host. A supper or an offer gets the next number, and must wait until readyToStart(). 0 ms: no limit.
  bool setPhase(uint32_t now, PartyPhase phase, uint32_t lengthMs);
  bool setCourse(uint32_t now, Course course, uint32_t lengthMs);  // of the supper that runs
  bool readyToStart(uint32_t now) const;
  // As the host, a game round. The offer gets a number and a seed, the countdown its players. A player that is gone
  // keeps its last score and its seat (Held) until the next Gather or Offer.
  bool offerRound(uint32_t now, Game game, uint8_t proposer, uint32_t lengthMs);
  bool startRound(uint32_t now, uint8_t players, bool slowDance, uint32_t lengthMs);

  // Once per loop: first all waiting frames, then step(). `rxMs` is the radio's stamp and can be later than `now`.
  void onFrame(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const uint8_t* data, size_t len);
  void step(uint32_t now);

  PartyState state() const { return state_; }
  bool hosting() const { return state_ == PartyState::Hosting; }
  const LeafList& leaves() const { return leaves_; }
  bool leafNear(uint32_t now) const;  // a guest of some leaf is heard: its host will be listed soon
  const TableFrame& table() const { return table_; }
  const SeatRecord* seat(uint8_t index) const;  // nullptr: there is no such seat, or nobody on it
  bool atLeaf() const;                          // mine or a friend's, also while I knock again for a lost seat
  // I keep the leaf, or sit at it with a host. Not on the way to another one, when the table still shows my old seat.
  bool seatIsSure() const { return hosting() || (state_ == PartyState::Seated && mySeat_ != kNoSeat); }
  uint8_t mySeat() const { return mySeat_; }    // kNoSeat: not at a table
  uint8_t seatOfMine() const;  // also while I knock again and the host still holds my points; kNoSeat: none
  uint8_t gamesRev() const { return gamesRev_; }
  const PartyCard& hostCard() const { return host_.card; }  // of whom I knock at, or sit with
  LeafKey hostKey() const { return {host_.table, host_.nonce}; }
  bool alone() const;  // as the host: every other seat is empty
  uint8_t hereCount() const;                    // pets at the leaf, mine included
  // Friends whose own frames I heard just now: a host counts its guests, a guest only its host.
  uint8_t confirmedFriends(uint32_t now) const;
  bool confirmed(uint8_t seat) const;            // as the host: it is me, or a guest here that has spoken to me
  bool deadline(uint32_t& at) const;             // false: the phase has no limit
  // How well I hear the pet on that seat, guests among each other too. 0: nobody there, or it is me.
  uint8_t lossPercent(uint8_t seat) const;
  int8_t rssi(uint8_t seat) const;  // of its last frame
  bool pollEvent(PartyEvent& event) { return news_.poll(event); }  // false: no news

 private:
  // A goodbye goes out three times, because nobody answers it. The frame is kept as it was when I left: by the time
  // it goes out I may have a new nonce and another table. Both can be on their way: a host that goes to another one
  // of its table may leave that one at once.
  struct Farewell {
    uint8_t toGuests = 0, toHost = 0;  // how often each is still to be sent
    TableFrame table;
    SeatFrame seat;
    bool done() const { return toGuests == 0 && toHost == 0; }
  };

  // The host that I knock at or sit with.
  struct HostLink {
    uint32_t table = 0, nonce = 0;
    uint8_t epoch = 0;
    PartyCard card;
    uint32_t heard = 0;
    bool gone = false;  // it said goodbye
    uint32_t goneSince = 0;
  };
  // The other half of the table that I keep, as its host last described it.
  struct OtherHalf {
    Seating seating;  // nobody: I do not hear it
    uint32_t heard = 0;
  };
  // A stranger that gets no seat now, because the other half needs it.
  struct Waiting {
    bool any = false;
    uint32_t since = 0, heard = 0;
  };
  // The newest numbers I know of one table. Its present host may be behind.
  struct Numbers {
    uint32_t table = 0;
    uint8_t round = 0, supper = 0;
  };
  // How a frame came in.
  struct Rx {
    uint32_t now, at;
    const uint8_t* mac;
  };

  // party.cpp
  bool speaking() const { return state_ > PartyState::Looking && state_ < PartyState::Parting; }
  void start(uint32_t now);
  void forgetTable();
  void forgetLeaves();
  void wake(uint32_t now);
  uint32_t freshNumber();
  void sendWhenDue(uint32_t now);
  void sayGoodbye(uint32_t now);
  template <class Frame>
  void send(Frame& frame);
  SeatFrame seatFrame(SeatWant want) const;
  void noteNumbers(uint32_t table, uint8_t round, uint8_t supper, uint8_t ahead = kNumbersAhead);
  uint8_t newestRound(uint32_t table) const { return newest_.table == table ? newest_.round : uint8_t(0); }

  // party_guest.cpp
  static HostLink linkTo(const Leaf& leaf);
  HostLink linkTo(const Rx& rx, const TableFrame& t) const;
  void knockAt(uint32_t now, const HostLink& host, PartyState why);
  bool followed(uint32_t now, const TableFrame& t) const;
  bool goesWithMe(uint32_t now, uint8_t seat) const;
  bool satDownElsewhere(uint32_t now, const SeatRecord& who) const;
  bool withOtherGuests(uint32_t now) const;
  bool roomForUs(uint32_t now, const Seating& there) const;
  bool deserted(const Leaf& leaf) const;
  const Leaf* halfForUs(uint32_t now) const;  // another host of my table with a seat for each of us
  void onTableAsGuest(const Rx& rx, const TableFrame& t);
  void stand(const Rx& rx, const TableFrame& t);
  void onFull(uint32_t now);
  void sitDown(const Rx& rx, const TableFrame& t, uint8_t seat);
  void takeDeadline(const Rx& rx, const TableFrame& t);

  void guestStep(uint32_t now);
  uint8_t petsBeforeMe() const;
  void knockingStep(uint32_t now);
  void noteKnockAtMyLeaf(const SeatFrame& s);
  void giveUp(uint32_t now);
  void giveUp(uint32_t now, PartyEventKind why);
  uint8_t mySeatAt(const TableFrame& t) const;
  static bool newerEpoch(uint8_t a, uint8_t b) { return int8_t(a - b) > 0; }  // epochs wrap: 0 follows 255

  // party_host.cpp
  void keepTable(uint32_t table, uint8_t epoch);
  void takeOver(uint32_t now);
  bool outranks(const TableFrame& t) const;
  void onRival(const Rx& rx, const TableFrame& t);
  void noteOtherHalf(uint32_t now, const TableFrame& t);
  bool mustWait(uint32_t now, const uint8_t mac[6]);
  void rememberFriend(const uint8_t mac[6]);
  bool isFriend(const uint8_t mac[6]) const;
  void becomeHost();
  void onGuest(const Rx& rx, const SeatFrame& s);
  uint8_t seatNewGuest(const Rx& rx, const SeatFrame& s);
  bool boardIsHere(const uint8_t mac[6]) const;
  bool roundRuns() const { return table_.phase >= PartyPhase::Countdown; }  // Results too: its points still count
  void clearSeat(uint8_t seat);
  void freeHeldSeats();
  void hostStep(uint32_t now);
  uint8_t guestsHeard() const;
  void setEnd(uint32_t now, uint32_t lengthMs);
  void refreshMySeat();
  void refreshTable(uint32_t now);

  IPartyAir* air_;
  PartyIdentity me_ = {};  // its nonce is my present one
  Pcg32 rng_;
  PartyCard card_;
  PartyLive live_;
  uint8_t gamesRev_ = 0;

  SenderList senders_;
  LeafList leaves_;
  bool guestNear_ = false;
  uint32_t guestHeardAt_ = 0;

  PartyState state_ = PartyState::Off;
  TableFrame table_;  // the newest I know; no seat is taken while I am at no table
  uint8_t mySeat_ = kNoSeat;

  Numbers newest_;
  HostLink host_;
  uint32_t knockingSince_ = 0;

  // The last table I kept.
  struct OwnLeaf {
    uint32_t table = 0;
    uint8_t epoch = 0;
    Numbers numbers;  // while newest_ is about another one
  };
  OwnLeaf own_;
  bool ownLeafWaits_ = false;    // I knock from there and go back to it when nobody answers
  uint32_t lowestKnocker_ = 0;   // the lowest nonce that knocks at it meanwhile; 0: nobody

  bool tookOver_ = false;  // the table that I keep was somebody else's until tookOverAt_
  uint32_t tookOverAt_ = 0;
  OtherHalf half_;
  Waiting waiting_;
  // A board that sat at that table, in any half of it. It is no stranger there.
  struct Friend {
    uint32_t table = 0;
    uint8_t mac[6] = {};
  };
  Friend friends_[kRecent] = {};
  uint8_t nextFriend_ = 0;
  uint32_t guestHeard_[kPartyMax] = {};
  uint8_t confirmed_ = 0;  // guests that have spoken to me as their host, one bit per seat
  bool timed_ = false;     // the phase ends at deadline_
  uint32_t deadline_ = 0;
  uint32_t deadlineFrom_ = 0;  // the host that told it

  uint32_t awakeAt_ = 0;  // the last call
  uint32_t partingSince_ = 0;
  PartyIdentity next_ = {};  // of the visit that starts after Parting
  bool openAgain_ = false;

  PartyNews news_;

  Farewell farewell_;
  uint16_t seq_ = 0;
  uint32_t lastSent_ = 0, nextSend_ = 0;
  bool changed_ = false;
};

// Gives a session the frames that wait. `receive(frame)` is false when there is none. A sender that floods the channel
// must not hold the loop up, so the rest waits for the next one.
template <class Frame, class Receive>
void takeFrames(uint32_t now, Party& party, Frame& frame, Receive receive) {
  for (uint8_t i = 0; i < kFramesPerLoop && receive(frame); ++i) {
    party.onFrame(now, frame.rxMs, frame.mac, frame.rssi, frame.data, frame.len);
  }
}

}  // namespace pet
