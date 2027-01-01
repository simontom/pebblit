# Friends: who may sit down (ideas, not a spec)

Written 2027-01-01. Nothing is built or decided. This is the starting point for a new session: check the ideas
against the code, choose one with the user, then write tests before code.

Read first: `AGENTS.md`, `docs/clean_code.md`, and in `FEATURE7_FRIEND_VISITS_SPEC.md` the sections "Wire
protocol", "Session state machine" and "Threats and residual risks".

## The problem

The user is a little worried that Friends is not encrypted, and asked how far the boards can be from each other.

- Anyone in range with a Pebblit can sit down at a leaf. The host is not asked. The spec chose this on purpose
  ("open invitation": a prompt would interrupt a host who is mid-game).
- Anyone in range with an ESP32 can read the frames and forge them. The spec lists what that can and cannot do.
- ESP-NOW cannot encrypt broadcasts (its encryption is for known unicast peers), and parties use broadcasts only.
- Range was never measured. "A few rooms" in the spec is an assumption.

## Ideas

| | Idea | Stops | Does not stop | Size |
|---|---|---|---|---|
| A | Host says **Let in** or **No** | uninvited Pebblits | forged frames, a copied MAC | medium |
| B | Host **closes the leaf** once the friends sit | late newcomers | whoever sits first, forged frames | small |
| C | Only seat a knock above a signal strength (`rssi`) | far-away Pebblits | near ones, strong antennas | small, needs measurements |
| D | Both sides enter a short **leaf code** that signs frames | forged frames from people without the code | reading; guessing a short code offline | large, new wire version |
| E | Change nothing, **measure range** and write it into the spec | nothing | everything above | smallest |

Suggestion: E in any case, then B if the worry is only about strangers joining. B needs no question on the
screen in the middle of a game. A gives more control at the cost of more states and screen work.

## Sketch of A

Host's screen:

```
+--------------------------+
|   PIP wants to sit down  |
|                          |
|          (leaf)          |
|                          |
| [ No ]  [    ]  [Let in] |
+--------------------------+
```

The guest keeps knocking as today. The host does not seat an unknown board, it asks. After **Let in** the next
knock gets a seat. After **No** the board is ignored until a new leaf is set. The question goes away when the
knocking stops.

In `Party::onGuest` (`firmware/lib/pet_core/src/party_host.cpp:155`), where an unknown nonce calls
`seatNewGuest()`:

```cpp
if (i == table_.seatCount) {                 // not seated yet
  if (denied_.has(rx.mac)) return;
  if (!approved_.has(rx.mac)) {
    asking_.note(rx.mac, s.card.name, rx.at); // the UI reads this and asks
    return;
  }
  i = seatNewGuest(rx, s);                    // as today
  if (i == kNoSeat) return;
  guestHeard_[i] = rx.at;
}
```

Also needed:
- `kJoinMs` (`party.h:18`) from 5 s to about 15 s. A board with old firmware still gives up after 5 s.
- Approved boards are remembered, so a friend who drops out and comes back is not asked about again.
- After a takeover the new host counts everyone already seated as approved.
- A key guard, so a press meant for Wave does not let someone in.
- Ask only while the table is gathering. A knock during a supper or game then ends in "no answer".
- Tests and virtual friends expect to be seated at once.
- The frames do not change.

## Check before building

These come from reading, not from running anything.

- The line numbers and the snippet against the current code. The snippet is not compiled.
- The rule that breaks rings of knocking hosts (spec: "Joining from an own leaf, 1 s without a seat"). A host
  that waits for an answer may change how it behaves.
- A goodbye, a Leave and a forged nonce while a question is open.
- What the host's screen does today when a guest knocks, and which keys are free in each phase.
- For C: which signal strength means "same room". Measure with two boards and `party stat`.

## Not decided (ask the user)

1. Is the worry strangers joining (A, B, C), or someone reading or forging (D)?
2. May a question appear in the middle of a supper or game?
3. Is it acceptable that a board with older firmware gets "no answer" more often?
