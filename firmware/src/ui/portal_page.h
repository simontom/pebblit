// Phone portal pages (Features 4-5b): the public shell (pairing-key card + page script) and the
// Field Journal / WiFi networks / backup fragment, which only ever travels sealed.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

namespace app {

struct AppContext;

enum class PortalNotice : uint8_t { None, Staged, Cancelled, Failed, NoConfirm, BadBackup, Named, BadName, HasName };
enum class WifiNotice : uint8_t { None, Added, Forgotten, Full, Invalid };

// Where page bytes go (the sealed response writer).
class PageSink {
 public:
  virtual void write(const char* s, size_t n) = 0;

 protected:
  ~PageSink() = default;
};

struct PortalPage {
  char* chunk = nullptr;                 // scratch line buffer (heap session)
  size_t chunkCap = 0;
  const char* past = "";                 // Journal lines, '\n'-separated
  const char* hex = "";                  // current backup as hex ("" if unavailable)
  const pet::PetState* staged = nullptr;  // backup waiting for the on-device confirm
  PortalNotice notice = PortalNotice::None;
  WifiNotice wifiNotice = WifiNotice::None;
  bool home = false;                     // served over a home network (else direct mode)
  bool naming = false;                   // the pet has no name yet: ask for one
};

// The page body (no <head>): sent sealed through `sink`.
void sendPortalPage(PageSink& sink, const AppContext& c, const PortalPage& pg);
// Public shell for GET /: style, pairing-key card, page script. No pet data.
void sendShell(PageSink& out);
// Content-Security-Policy for the shell (script and style pinned by SHA-256).
bool portalCsp(char* out, size_t cap);

}  // namespace app
