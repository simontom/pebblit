// Phone portal (Features 4-5b): Field Journal, WiFi networks and backup/restore on the phone.
// - Link (home network or direct access point) is net's job; HTTP is portal_http.cpp (GET / and POST /x
//   only, our own parser with hard limits: no framework parsing before authentication). This file owns
//   the heap session and the lifecycle; sealed route handlers live in portal_routes.cpp.
// - Security (Feature 5b): an 80-bit pairing key shown only on the device (QR code with the key in the
//   URL fragment, which browsers never send, or typed). Every data request and reply is sealed with it
//   (lib/pet_core/src/seal.h): nothing secret crosses the network in clear, and replays are refused.
// - Restore stays two-step: the pet changes only when the player holds OK on the device.
#include <Arduino.h>
#include <WiFi.h>

#include <cstring>
#include <new>

#include "hal/net.h"
#include "hal/save.h"
#include "portal_internal.h"
#include "sha256.h"
#include "ui_internal.h"

namespace app {
namespace portal {

Session* g = nullptr;
bool g_wifiChanged = false;  // outlives a session (Direct switch): sync the time after closing

constexpr uint32_t kIdleMs = 5ul * 60ul * 1000ul;
constexpr uint32_t kHardCapMs = 15ul * 60ul * 1000ul;

uint32_t deadlineIn(uint32_t now, uint32_t ms) {
  uint32_t d = now + ms;
  return d ? d : 1u;
}

NetworkClient& conn() { return *g->client; }

void touch() { g->idleDeadlineMs = deadlineIn(millis(), kIdleMs); }

void wipeBody() {
  pet::secureWipe(g->head, sizeof(g->head));
  pet::secureWipe(g->body, sizeof(g->body));
  g->bodyLen = 0;
  g->req = pet::OpenedRequest();
}

}  // namespace portal

using portal::g;

bool portalStart(bool preferHome, uint32_t now) {
  if (g) return false;
  g = new (std::nothrow) portal::Session();
  if (!g) return false;
  net::PortalHooks hooks;
  hooks.begin = portal::beginSession;
  hooks.serve = portal::serveClient;
  if (!net::startPortal(preferHome, hooks, now)) {
    delete g;
    g = nullptr;
    return false;
  }
  g->idleDeadlineMs = portal::deadlineIn(now, portal::kIdleMs);
  g->hardDeadlineMs = portal::deadlineIn(now, portal::kHardCapMs);
  Serial.printf("portal: open (%s), free heap %lu\n", preferHome ? "home" : "direct", (unsigned long)ESP.getFreeHeap());
  return true;
}

bool portalActive() { return g != nullptr; }

void portalStop() {
  net::stopPortal();
  if (g) {
    portal::wipeBody();  // key, keys and bodies: nothing lingers in freed heap
    pet::secureWipe(g->key, sizeof(g->key));
    pet::secureWipe(g->keyText, sizeof(g->keyText));
    g->keys.wipe();
    delete g;
  }
  g = nullptr;
  Serial.println("portal: closed");
}

void portalLoop(uint32_t now) {
  if (g) net::pollPortal(now);
}

bool portalTimedOut(uint32_t now) {
  return !g || pet::timeReached(now, g->idleDeadlineMs) || pet::timeReached(now, g->hardDeadlineMs);
}

uint32_t portalMinutesLeft(uint32_t now) {
  if (!g) return 0;
  uint32_t idle = g->idleDeadlineMs - now, hard = g->hardDeadlineMs - now;
  uint32_t left = idle < hard ? idle : hard;
  return left > portal::kHardCapMs ? 0 : (left + 59999u) / 60000u;
}

const char* portalKeyText() { return g ? g->keyText : ""; }

uint16_t portalRejected() { return g ? g->rejected : 0; }

bool portalTakeAlert() {
  if (!g || !g->rejectAlert) return false;
  g->rejectAlert = false;
  return true;
}

bool portalTakeWifiChanged() {
  bool changed = portal::g_wifiChanged;
  portal::g_wifiChanged = false;
  return changed;
}

const pet::PetState* portalStaged() { return g && g->staged ? &g->candidate : nullptr; }

void portalDropStaged() {
  if (!g) return;
  g->staged = false;
  g->notice = PortalNotice::Cancelled;
}

bool portalApplyStaged(pet::Pet& p, uint32_t wallNow) {
  if (!g || !g->staged) return false;
  g->staged = false;
  g->oldPet = p;
  if (!p.restoreState(g->candidate, wallNow)) {
    g->notice = PortalNotice::Failed;
    return false;
  }
  save::mergeJournalForms(p.s);  // the Journal stays on this board: its past lives keep their forms
  p.giveAllFormsGift();
  if (!save::store(p.s)) {  // never leave a live pet that differs from NVS after a failed write
    p = g->oldPet;
    g->notice = PortalNotice::Failed;
    return false;
  }
  return true;
}

}  // namespace app
