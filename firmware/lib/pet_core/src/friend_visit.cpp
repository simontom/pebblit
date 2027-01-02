#include "friend_visit.h"

#include "time_math.h"

namespace pet {
namespace {

using T = PartyText;

struct NoStamp final : IPalsStore {
  bool storePals(const Pals&) override { return false; }  // and without the stamp there is no reward
};

}  // namespace

// ---------------------------------------------------------------- the radio and the session
void FriendVisit::askForRadio(uint32_t now) {
  drawn_ = false;
  request_ = RadioRequest(now);
}

void FriendVisit::open(uint32_t now, uint8_t gamesRev) {
  dropGame();
  roundShow_ = RoundShow();
  board_.pet().keepCompany(true);  // now: the next minute may be bedtime
  open_ = true;
  met_ = toldLate_ = false;
  leaveBox_.close();
  card_ = cardFor(board_.pet(), gamesFor(board_.pet().s.stage));
  party_.setGamesRev(gamesRev);
  patience_ = PartyPatience(now);
  guard_ = KeyGuard();
  news_ = NewsLine();
  supperShow_ = SupperShow();
  board_.loadPals(pals_);  // unreadable: "no supper yet"
  board_.loadKnown(known_);
  askForRadio(now);
  board_.showLeaf(now);
  preparePage(now);  // or the first frame would show the last page of the last visit
}

void FriendVisit::step(uint32_t now) {
  Pet& pet = board_.pet();
  if (open_ && !board_.leafShown() && !playing()) end(now);  // the console, a restored backup
  if (open_ && pet.s.dormant) goHome(now, T::Bye);
  if (open_) card_ = cardFor(pet, gamesFor(pet.s.stage));
  stepRadio(now);
  if (open_) {
    if (playing()) patience_.pressed(now);
    else preparePage(now);
    const T home = patience_.step(now, radioState(now), party_);
    if (home != kNoText && !playing()) goHome(now, home);
  }
  pet.keepCompany(open_);
}

void FriendVisit::stepRadio(uint32_t now) {
  if (open_ && !radio_.on() && drawn_ && request_.ask(now) && radio_.start()) request_.got();
  if (!radio_.on()) return;
  if (radioState(now) == RadioState::Ready) stepSession(now);
  if (!open_ && party_.state() == PartyState::Off) radio_.stop();
}

// Frames that my friends sent, then my own turn. Also after the way home, until the goodbye is out.
void FriendVisit::stepSession(uint32_t now) {
  if (open_ && !met_) {
    met_ = true;
    party_.open(now, radio_.comeOut(now), card_);
    lobby_.open(now);
  } else if (!sameCard(card_, told_)) {  // it grew up, or a sniffle came
    party_.setCard(card_);
  }
  told_ = card_;
  radio_.deliver(now, party_);
  party_.step(now);
  stepRound(now);
  stepSupper(now);
  moves_.step(now, party_);
}

// After each Party::step(), and once after Party::leave().
SupperGain FriendVisit::stepSupper(uint32_t now) {
  Pet& pet = board_.pet();
  const bool fed = fedToday(pet, pals_);
  supper_.setFedToday(fed);
  supper_.step(now);
  if (!supper_.settled()) pay_ = {false, fed, {}};
  if (supper_.takeTea() && pet.friendTea()) board_.petChanged();
  SupperGain gain;
  Keepsake keepsake;
  if (supper_.takeSettlement()) {
    NoStamp none;
    pay_ = paySupper(pet, pals_, pays_ ? static_cast<IPalsStore&>(board_) : none);
    gain = pay_.gain;
    // Also at the second supper of the day: each friend counts only once.
    if (pays_) keepsake = meetFriend(pet, known_, supper_.settledWith(), board_);
    // Stamp and friend are stored already: a power cut now costs the rewards at most.
    if (pay_.paid || keepsake.found) board_.savePet();
  }
  supperShow_.step(now, party_, supper_);
  const bool cardSaysIt = !playing() && cardLine(now) == CardLine::Gain;
  const bool told = !open_ || cardSaysIt;  // !open_: the goodbye says it
  if (!told) news_.say(gain);
  if (keepsake.from[0] != '\0') news_.sayAbout(T::NewFriend, keepsake.from);  // the souvenir itself is told at Home
  return gain;
}

bool FriendVisit::forgetSupper() {
  pals_ = {};
  return board_.storePals(pals_);
}

bool FriendVisit::forgetFriends() {
  known_ = {};
  return board_.storeKnown(known_);
}

// ---------------------------------------------------------------- the way home
SupperGain FriendVisit::end(uint32_t now) {
  dropGame();
  open_ = false;
  party_.leave(now);
  return stepSupper(now);
}

void FriendVisit::goHome(uint32_t now, T words) {
  const SupperGain gain = end(now);
  char line[kBoxChars + 1];
  goodbyeLine(words, gain, line, sizeof(line));
  board_.showHome(now, line);
}

// ---------------------------------------------------------------- my game
void FriendVisit::stepRound(uint32_t now) {
  round_.step(now);
  if (open_) startMine(now);
  if (playing()) {
    if (!round_.rested(now)) {
      round_.report(board_.pointsSoFar(game_.game), RoundState::Playing, false);
    } else {
      dropGame();
      news_.say(T::Rested);  // or nobody would know why the game is gone
      showLeaf(now);
    }
  }
  roundShow_.step(now, party_, round_);
}

void FriendVisit::startMine(uint32_t now) {
  MyGame mine;
  uint32_t startMs = 0;
  if (!round_.takeStart(mine.game, mine.seed, startMs, mine.slowDance)) return;
  if (!fit()) {
    round_.report(0, RoundState::Watch, false);
    news_.say(T::TooSleepy);
    return;
  }
  leaveBox_.close();
  board_.letGoOfKeys();  // a held MIDDLE would leave the game at once
  mine.seat = party_.mySeat();
  mine.startMs = timeReached(now, startMs) ? startMs : now;
  game_ = {true, mine.game, now};
  board_.startGame(mine);
}

// The round hears how my game went.
void FriendVisit::finishMine(uint8_t points, RoundState how, bool best) {
  game_.running = false;
  round_.report(points, how, best);
  if (how == RoundState::Left) roundShow_.iLeft();
  board_.gameOver();
}

void FriendVisit::dropGame() {
  if (game_.running) finishMine(board_.pointsSoFar(game_.game), RoundState::Left, false);
}

bool FriendVisit::gameKey(uint32_t now) {
  if (now == game_.startedAt) return false;
  round_.pressed(now);
  return true;
}

void FriendVisit::gameEnded(uint32_t now, uint8_t points, bool best) {
  finishMine(points, RoundState::Done, best);
  if (round_.missesCard()) news_.say(best ? T::YouMadeBest : T::YouMade, points);
  showLeaf(now);
}

void FriendVisit::gameLeft(uint32_t now) {
  dropGame();
  showLeaf(now);
}

// Back from a game: the page is ready for the next picture.
void FriendVisit::showLeaf(uint32_t now) {
  board_.showLeaf(now);
  guard_ = KeyGuard();
  roundShow_.step(now, party_, round_);
  preparePage(now);
}

// ---------------------------------------------------------------- keys and commands
const char* FriendVisit::run(uint32_t now, const PartyCommand& command, PartyCrowd* crowd) {
  const char* answer = runPartyCommand(now, command, {party_, supper_, round_, crowd, page_.leaf, fit()});
  if (standsForKey(command.verb)) touched(now);
  return answer;
}

void FriendVisit::touched(uint32_t now) {
  patience_.pressed(now);
  supper_.pressed(now);
}

bool FriendVisit::key(uint32_t now, Button button, Press how) {
  touched(now);
  if (!guard_.takes(now, button, how == Press::Down)) return false;
  if (button == Button::Mid && how == Press::Long) {
    if (roundShow_.listOpen()) roundShow_.closeList(round_);
    else if (!leaveBox_.ask(party_)) goHome(now, kNoText);
  } else if (how == (button == Button::Mid ? Press::Short : Press::Down)) {
    // The side keys act at once. MIDDLE waits for the release, because holding it means leaving.
    press(now, page_.keys[int(button)]);
  }
  if (open_) preparePage(now);  // the board may draw before the next step
  return true;
}

void FriendVisit::press(uint32_t now, T key) {
  if (key != kNoText) news_.keyActs();
  if (pressSupper(now, key)) return;
  if (roundShow_.press(now, key, party_, round_, fit())) return;
  switch (key) {
    case T::KeyBack:
      if (party_.state() == PartyState::Joining) party_.cancelJoin(now);
      else goHome(now, kNoText);
      break;
    case T::KeyRetry:
      radio_.stop();  // its start has failed
      askForRadio(now);
      break;
    case T::KeySetLeaf: party_.setLeaf(now); break;
    case T::KeyJoin: party_.join(now, page_.leaf); break;
    case T::KeyNext: guard_.chose(lobby_.next(party_.leaves())); break;
    case T::KeyHome: goHome(now, T::Bye); break;
    case T::KeyStay: leaveBox_.close(); break;
    case T::KeyWave: wave(); break;
    case T::KeyGlow: glow(); break;
    default: break;
  }
}

bool FriendVisit::pressSupper(uint32_t now, T key) {
  switch (key) {
    case T::KeySupper: supper_.start(now); return true;
    case T::KeyCracker: supper_.bring(now, Dish::Cracker); return true;
    case T::KeyDrop: supper_.bring(now, Dish::Raindrop); return true;
    case T::KeyBerry: supper_.bring(now, Dish::Berry); return true;
    case T::KeyLeft: supperShow_.pick(party_, supper_, -1); return true;
    case T::KeyRight: supperShow_.pick(party_, supper_, 1); return true;
    case T::KeyServe: supper_.serve(now, supperShow_.picked()); return true;
    case T::KeySplash: supper_.thank(now, ThankYou::Splash); return true;
    case T::KeyHop: supper_.thank(now, ThankYou::Hop); return true;
    case T::KeyOk: supperShow_.closeCard(); return true;
    case T::KeyGlow:
      return supperShow_.on() && supperShow_.course() == Course::Thanks && supper_.thank(now, ThankYou::Glow);
    default: return false;
  }
}

void FriendVisit::wave() {
  PartyLive& live = party_.live();
  live.setWave(uint8_t(live.wave() + 1));
  party_.touch();
}

void FriendVisit::glow() {
  PartyLive& live = party_.live();
  live.setGlow(uint8_t(live.glow() + 1));
  party_.touch();
}

}  // namespace pet
