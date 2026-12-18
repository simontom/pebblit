// Shared by portal.cpp (session, security gate, lifecycle) and portal_routes.cpp (route handlers).
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"
#include "pet_save.h"
#include "portal_auth.h"
#include "portal_page.h"

class WebServer;

namespace app {
namespace portal {

constexpr size_t kMaxBodyChars = 1400;  // "hex=" + 2 * kSaveMaxBytes + "&confirm=yes" + slack
static_assert(kMaxBodyChars > pet::kSaveMaxBytes * 2 + 64, "restore body cap must fit a full backup");

// Heap-only while the portal is open (zero idle RAM; tiny stack frames in handlers on the loopTask).
struct Session {
  WebServer* server = nullptr;  // set when net starts the server (owned by net)
  pet::PortalAuth auth;
  bool home = false;          // served over a home network (else direct mode)
  uint8_t bin[pet::kSaveMaxBytes] = {};
  char hex[pet::kSaveMaxBytes * 2 + 1] = {};
  char body[kMaxBodyChars + 1] = {};
  size_t bodyLen = 0;
  bool rawSeen = false, bodyBad = false;
  char past[400] = {};
  char chunk[256] = {};
  pet::PetState candidate;
  pet::Pet oldPet;            // whole Pet (incl. ephemeral daily state) for an exact rollback
  uint32_t idleDeadlineMs = 0, hardDeadlineMs = 0;
  bool staged = false;
  bool wrongCodeAlert = false;  // shown as a device toast once
  PortalNotice notice = PortalNotice::None;
  LoginNotice loginNotice = LoginNotice::None;
  WifiNotice wifiNotice = WifiNotice::None;
};

extern Session* g;
extern bool g_wifiChanged;

WebServer& srv();
void touch();                 // a real page was used: reset the idle deadline
void securityHeaders();       // no-store, no framing, no referrer
bool hostOk();                // Host header is ours (DNS-rebinding guard)
bool sessionOk();             // pbs cookie names a live session
void wipeBody();              // zero the request body (may hold a WiFi password)
pet::LoginVerdict tryLogin(const char* code, char* tokenOut);  // flags the device alert on rotation

// portal_routes.cpp
void handleRoot();
void handleBackup();
void handleNotFound();
void handlePost(const char* uri);  // after the gate: dispatch a streamed, checked body

}  // namespace portal
}  // namespace app
