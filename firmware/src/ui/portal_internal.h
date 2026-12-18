// Shared by portal.cpp (session, lifecycle), portal_http.cpp (the HTTP server: GET / and POST /x),
// portal_seal.cpp (sealed responses) and portal_routes.cpp (sealed route handlers).
#pragma once
#include <cstddef>
#include <cstdint>

#include "http_head.h"
#include "pet.h"
#include "pet_save.h"
#include "portal_page.h"
#include "seal.h"

class NetworkClient;

namespace app {
namespace portal {

// Inner request: "path\n" + urlencoded form. Restore is the largest: "hex=" + 2 * kSaveMaxBytes + confirm.
constexpr size_t kMaxInner = 1400;
static_assert(kMaxInner > pet::kSaveMaxBytes * 2 + 64, "restore must fit a full backup");
constexpr size_t kMaxSealed =
    pet::kSealHeader + (kMaxInner + 2 + pet::kSealReqPad - 1) / pet::kSealReqPad * pet::kSealReqPad + pet::kSealTag;
constexpr size_t kMinSealed = pet::kSealHeader + pet::kSealReqPad + pet::kSealTag;

// Sealed response status (first plaintext byte).
enum class Reply : uint8_t { Page = 0, File = 1, NotFound = 2 };

// Heap-only while the portal is open (zero idle RAM; tiny stack frames in handlers on the loopTask).
struct Session {
  NetworkClient* client = nullptr;  // the connection being served (only during serveClient)
  uint32_t sendUntil = 0;           // the whole connection's deadline (a client that stops reading)
  bool aborted = false;             // a send failed or timed out: nothing more is written, reset on close
  bool home = false;            // served over a home network (else direct mode)
  uint8_t key[pet::kPairKeyBytes] = {};
  char keyText[pet::kPairKeyBytes * 8 / 5 + 1] = {};
  pet::SealKeys keys;
  uint32_t lastCtr = 0;         // highest accepted request counter (replay guard)
  uint16_t rejected = 0;        // requests with a wrong key since opening
  bool rejectAlert = false;     // shown as a device toast once
  uint32_t lastAlertMs = 0;     // toasts at most every kAlertGapMs
  char head[pet::kHttpMaxHead] = {};
  uint8_t body[kMaxSealed + 1] = {};
  size_t bodyLen = 0;
  pet::OpenedRequest req;
  uint8_t sealBuf[pet::ResponseSealer::kFinishMax] = {};
  char csp[300] = {};
  uint8_t bin[pet::kSaveMaxBytes] = {};
  char hex[pet::kSaveMaxBytes * 2 + 1] = {};
  char past[400] = {};
  char chunk[256] = {};
  pet::PetState candidate;
  pet::Pet oldPet;            // whole Pet (incl. ephemeral daily state) for an exact rollback
  uint32_t idleDeadlineMs = 0, hardDeadlineMs = 0;
  bool staged = false;
  PortalNotice notice = PortalNotice::None;
  WifiNotice wifiNotice = WifiNotice::None;
};

extern Session* g;
extern bool g_wifiChanged;

uint32_t deadlineIn(uint32_t now, uint32_t ms);  // never 0 (0 means "unset")
NetworkClient& conn();
void touch();                 // an authentic request: reset the idle deadline
void wipeBody();              // zero the request head and body (may hold a WiFi password)

// portal_http.cpp
void beginSession(bool home);           // link is up: new key, CSP
void serveClient(NetworkClient& c);     // one request per connection, hard limits, then closed
void sendBytes(const void* p, size_t n);  // non-blocking, bounded by g->sendUntil
// Status line + security headers + "Connection: close" (body ends when the connection closes).
void sendHead(int code, const char* type, const char* extraName = nullptr, const char* extraValue = nullptr);

// Buffered writes to the client (the shell, and SealWriter's ciphertext).
class ClientOut final : public PageSink {
 public:
  void write(const char* s, size_t n) override;
  void flush();

 private:
  char buf_[256] = {};
  size_t used_ = 0;
};

// portal_seal.cpp: one sealed response to g->req. Bytes go out in chunks as they are written.
class SealWriter final : public PageSink {
 public:
  explicit SealWriter(Reply status);
  void write(const char* s, size_t n) override;
  void end();

 private:
  void flush();
  pet::ResponseSealer sealer_;
  ClientOut out_;
  uint8_t buf_[256] = {};
  size_t used_ = 0;
};

// portal_routes.cpp
void handleSealed(char* inner);  // authentic, decrypted "path\nform" (NUL-terminated, in g->body)

}  // namespace portal
}  // namespace app
