// Phone portal page (Feature 4): the offline Field Journal + backup/restore card, streamed in chunks.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

class WebServer;

namespace app {

struct AppContext;

enum class PortalNotice : uint8_t { None, Staged, Cancelled, Failed };

struct PortalPage {
  char* chunk = nullptr;                 // scratch line buffer (heap session)
  size_t chunkCap = 0;
  const char* past = "";                 // Journal lines, '\n'-separated
  const char* hex = "";                  // current backup as hex ("" if unavailable)
  const pet::PetState* staged = nullptr;  // backup waiting for the on-device confirm
  PortalNotice notice = PortalNotice::None;
};

void sendPortalPage(WebServer& srv, const AppContext& c, const PortalPage& pg);

}  // namespace app
