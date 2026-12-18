// Phone portal pages (Features 4-5): login (pairing code), Field Journal, WiFi networks and
// backup/restore, streamed in chunks.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

class WebServer;

namespace app {

struct AppContext;

enum class PortalNotice : uint8_t { None, Staged, Cancelled, Failed };
enum class LoginNotice : uint8_t { None, Wrong, Locked };
enum class WifiNotice : uint8_t { None, Added, Forgotten, Full, Invalid };

struct PortalPage {
  char* chunk = nullptr;                 // scratch line buffer (heap session)
  size_t chunkCap = 0;
  const char* past = "";                 // Journal lines, '\n'-separated
  const char* hex = "";                  // current backup as hex ("" if unavailable)
  const pet::PetState* staged = nullptr;  // backup waiting for the on-device confirm
  PortalNotice notice = PortalNotice::None;
  WifiNotice wifiNotice = WifiNotice::None;
  bool home = false;                     // served over a home network (else direct mode)
};

void sendPortalPage(WebServer& srv, const AppContext& c, const PortalPage& pg);
void sendLoginPage(WebServer& srv, char* chunk, size_t cap, LoginNotice notice);

}  // namespace app
