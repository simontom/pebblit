// Phone portal page: offline, mobile-first HTML (no CDNs), streamed with chunked encoding so the
// whole page never sits in RAM. Every pet-derived string is HTML-escaped at output.
// Wording follows docs/originality.md: Warmth embers (never hearts), "unanswered calls", Journal.
#include "portal_page.h"

#include <Arduino.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "hal/net.h"
#include "portal_script.h"
#include "sha256.h"
#include "ui_internal.h"
#include "web_text.h"

namespace app {
namespace {

// Exactly the text between <style> and </style>: its SHA-256 is the CSP style hash.
const char kStyle[] PROGMEM = R"CSS(
*{box-sizing:border-box}body{font-family:sans-serif;background:#2c2650;color:#f4f0fa;max-width:460px;margin:auto;padding:12px}
h1{font-size:22px;margin:4px 0}h2{font-size:15px;margin:0 0 8px;color:#ffd678}p{margin:4px 0}
.c{background:#3b3466;border-radius:12px;padding:12px;margin:10px 0}.d{color:#b9b0d6;font-size:13px}
.r{display:flex;align-items:center;gap:8px;margin:5px 0;font-size:13px}.r span{width:64px}
progress{flex:1;height:8px;border:0;border-radius:4px;overflow:hidden;background:#2c2650;accent-color:#9fe0c0}
progress::-webkit-progress-bar{background:#2c2650}progress::-webkit-progress-value{background:#9fe0c0}
progress::-moz-progress-bar{background:#9fe0c0}
.e{display:inline-block;width:14px;height:14px;border-radius:50%;margin-right:5px;background:radial-gradient(#ffe2a0,#ff9a3c);box-shadow:0 0 6px #ff8c1a}
.g{display:grid;grid-template-columns:1fr 1fr;gap:4px 12px;font-size:14px}
.n{background:#ffd678;color:#2c2650;border-radius:12px;padding:12px;font-weight:bold}
textarea,input,button{width:100%;margin:6px 0;border-radius:8px;border:0;padding:8px;font-size:14px}
textarea{height:72px;font-family:monospace;font-size:11px}
button{background:#ffd678;color:#2c2650;font-weight:bold;display:block;text-align:center;padding:10px;border-radius:8px}
.k{display:flex;align-items:center;gap:8px;font-size:14px}.k input,.k button{width:auto;margin:0}.k span{flex:1}
label.k{min-height:44px}.k [type=checkbox]{width:20px;height:20px}
h3{font-size:13px;margin:12px 0 4px;color:#b9b0d6;text-transform:uppercase;letter-spacing:1px}
label{display:block;font-size:13px;color:#b9b0d6;margin-top:6px}
.w{display:flex;justify-content:space-between;gap:8px;background:#2c2650;color:#f4f0fa;font-weight:normal;text-align:left;margin:4px 0}
.w b{overflow-wrap:anywhere}.w span{color:#b9b0d6;white-space:nowrap}.s{background:#9fe0c0}
.v{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;text-align:center;font-size:11px;color:#b9b0d6}
.v div{background:#2c2650;border-radius:8px;padding:4px 2px}.v svg{width:100%;max-width:56px;shape-rendering:crispEdges}.v path{fill:none}
.v.f{grid-template-columns:repeat(3,1fr)}.v.f svg{max-width:80px}
)CSS";

const char kShellTop[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Pebblit Field Journal</title><style>)HTML";

// Fields have no name and are disabled until the script runs: nothing can be sent in clear.
const char kKeyCard[] PROGMEM = R"HTML(<div class=c><h2>Pair with your Pebblit</h2>
<p class=d id=msg>Scan the QR code on the Pebblit's screen, or type the key shown next to it.</p>
<form id=kf><input id=kt autocomplete=off autocapitalize=characters spellcheck=false maxlength=24
placeholder="XXXX-XXXX-XXXX-XXXX" disabled><button id=kb disabled>Open the Journal</button></form></div>)HTML";

// ws/wp: the page script fills them when a network in the list is tapped. ps shows wp as it is typed; it has
// no name, so it is never sent. wp needs the keyboard attributes for when it is plain text: no capitals, no
// autocorrect. data-keep: a tap there leaves the focus (and the phone keyboard) where it is.
const char kWifiAdd[] PROGMEM = R"HTML(<form data-x=/wifi/add>
<label>Network name<input name=ssid id=ws maxlength=32 required autocomplete=off autocapitalize=off
autocorrect=off spellcheck=false placeholder="Tap one above, or type it"></label>
<label>Password<input name=pass id=wp type=password minlength=8 maxlength=64 autocomplete=off
autocapitalize=off autocorrect=off spellcheck=false placeholder="Leave empty for an open network"></label>
<label class=k data-keep><input type=checkbox id=ps> Show password</label>
<button>Save network</button></form><p class=d>For a hidden network, type its name. Up to 5 networks;
Pebblit joins the strongest one it can see. Saved passwords stay on the Pebblit and are never shown again.</p>)HTML";

const char kDirectHint[] PROGMEM = R"HTML(<p class=d>Open 192.168.4.1 in your normal browser (not the WiFi
sign-in sheet) to download.</p>)HTML";

const char kBackupTop[] PROGMEM = R"HTML(<button data-get=/backup>Download backup (.pblt)</button>
<p class=d>Or copy this text and keep it somewhere safe:</p><textarea readonly>)HTML";

const char kRestore[] PROGMEM = R"HTML(</textarea></div><div class=c><h2>Restore</h2>
<p class=d>Replaces the pet on this Pebblit with the backup. This Pebblit keeps its own settings and
Journal. You confirm on the device before anything changes.</p>
<input type=file id=f accept=".pblt,.txt"><form data-x=/restore>
<textarea name=hex id=h placeholder="Backup text"></textarea>
<label class=k><input type=checkbox name=confirm value=yes> Replace the pet on this Pebblit</label>
<button>Send to Pebblit</button></form></div>)HTML";

using pet::escapeHtml;

class Out {
 public:
  Out(PageSink& sink, const PortalPage& pg) : sink_(sink), pg_(pg) {}
  void raw_P(PGM_P s) { write(s, strlen_P(s)); }  // ESP32 flash is memory-mapped
  void raw(const char* s) { write(s, std::strlen(s)); }
  void put(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(pg_.chunk, pg_.chunkCap, fmt, ap);
    va_end(ap);
    if (n > 0) write(pg_.chunk, std::strlen(pg_.chunk));
  }
  void bar(const char* label, uint8_t v) {
    put("<div class=r><span>%s</span><progress max=100 value=%u></progress></div>", label,
        unsigned(v > 100 ? 100 : v));
  }

 private:
  void write(const char* s, size_t n) { sink_.write(s, n); }
  PageSink& sink_;
  const PortalPage& pg_;
};

void sendNotice(Out& o, const PortalPage& pg) {
  char name[56];
  if (pg.staged) {
    escapeHtml(pg.staged->name[0] ? pg.staged->name : "a Pebblit", name, sizeof(name));
    o.put("<div class=n>Backup of %s (%s) is waiting. Hold OK (the middle button) on your Pebblit to restore it,"
          " or press any other button to cancel.<button data-get=/page>Check again</button></div>",
          name, pet::stageName(pg.staged->stage));
  } else if (pg.notice == PortalNotice::NoConfirm) {
    o.raw("<div class=n>Tick the confirm box to restore.</div>");
  } else if (pg.notice == PortalNotice::BadBackup) {
    o.raw("<div class=n>That is not a Pebblit backup, or it is damaged.</div>");
  } else if (pg.notice == PortalNotice::Cancelled) {
    o.raw("<div class=n>Nothing was restored.</div>");
  } else if (pg.notice == PortalNotice::Failed) {
    o.raw("<div class=n>The restore did not finish; your pet was not changed.</div>");
  } else if (pg.notice == PortalNotice::Named) {
    o.raw("<div class=n>Name saved.</div>");
  } else if (pg.notice == PortalNotice::BadName) {
    o.raw("<div class=n>A name is 1 to 8 letters (A-Z); spaces are fine inside it.</div>");
  } else if (pg.notice == PortalNotice::HasName) {
    o.raw("<div class=n>That name was not used: your pet already has one.</div>");
  }
}

void sendIdentity(Out& o, const AppContext& c) {
  const pet::PetState& s = c.pet->s;
  char name[56], when[24];
  escapeHtml(s.name[0] ? s.name : "Your Pebblit", name, sizeof(name));
  o.put("<h1>%s</h1>", name);
  if (s.stage == pet::Stage::Elder) o.put("<p>Elder (was %s)</p>", pet::stageName(s.adultForm));
  else o.put("<p>%s</p>", pet::stageName(s.stage));
  o.put("<p class=d>Age %lud %luh", (unsigned long)(s.totalLivedMin / 1440), (unsigned long)(s.totalLivedMin / 60 % 24));
  if (s.hatchEpoch) {  // same word as the device's Life page
    formatDate(c, s.hatchEpoch, when, sizeof(when));
    o.put(" &middot; Hatched %s", when);
  }
  o.raw("</p>");
}

// Only while the pet has no name (Pet::needsName). `nm`: the page script keeps what is typed when the page is redrawn.
const char kNameForm[] PROGMEM = R"HTML(<div class=c><h2>Name your pebble</h2><form data-x=/name>
<input name=name id=nm maxlength=8 required pattern="[A-Za-z ]+" autocomplete=off spellcheck=false
placeholder="Up to 8 letters"><button>Save name</button></form><p class=d>The name is given once.</p></div>)HTML";

void sendNeeds(Out& o, const pet::PetState& s) {
  o.raw("<div class=c><h2>Needs</h2>");
  o.bar("Food", s.full);
  o.bar("Joy", s.joy);
  o.bar("Clean", s.clean);
  o.bar("Energy", s.energy);
  o.bar("Health", s.health);
  if (s.sick) o.raw("<p class=d>Has the sniffles.</p>");
  o.raw("</div>");
}

void sendBond(Out& o, const pet::PetState& s) {
  o.raw("<div class=c><h2>Warmth</h2><p>");
  int w = s.bond / 52 + 1;  // 1..5 embers, never a meter (same as the device)
  for (int i = 0; i < w; ++i) o.raw("<i class=e></i>");
  unsigned a = s.ledger.answered, u = s.ledger.unanswered;
  o.put("</p><p class=d>%u answered call%s &middot; %u unanswered call%s</p></div>", a, a == 1 ? "" : "s", u,
        u == 1 ? "" : "s");
}

void sendPersonality(Out& o, const pet::Pet& p) {
  static const char* kLabels[5] = {"Curious", "Playful", "Shy", "Foodie", "Calm"};
  static const char* kNames[5] = {"curious", "playful", "shy", "a foodie", "calm"};
  o.raw("<div class=c><h2>Personality</h2>");
  for (int i = 0; i < 5; ++i) o.bar(kLabels[i], p.s.traits[i]);
  int dom = int(p.dominant());
  o.put("<p class=d>%s%s &middot; %s &middot; Loves %s &middot; Likes %s best</p></div>",
        dom < 5 ? "Mostly " : "A bit of everything", dom < 5 ? kNames[dom] : "", p.earlyBird() ? "Early bird" : "Night owl",
        p.favouriteFood() == pet::Food::Cracker ? "crackers" : "rain", pet::gameName(p.favouriteGame()));
}

int popcount(uint32_t m) {
  int n = 0;
  for (; m; m &= m - 1) ++n;
  return n;
}

void sendRiverbank(Out& o, const pet::Pet& p) {
  const pet::PetState& s = p.s;
  o.raw("<div class=c><h2>Riverbank</h2><div class=g>");
  pet::Moment mo = p.moment();  // a calendar moment's name stands in for the season's
  o.put("<span>%s</span><span>%s</span>", mo != pet::Moment::None ? pet::momentName(mo) : pet::seasonName(p.season()),
        pet::weatherName(p.weather()));
  o.put("<span>Dew %u</span><span>River Berry %u/%u</span>", s.dew, s.riverBerry, pet::rules::kBerryMax);
  o.put("<span>Themes %d/%d</span><span>%s</span>", popcount(s.ownedThemes), pet::rules::kThemeCount,
        pet::themeName(s.roomTheme));
  o.put("<span>Beds %d/%d</span><span>%s</span>", popcount(s.ownedBeds), pet::rules::kBedCount,
        pet::bedName(s.bedStyle));
  o.raw("</div></div>");
}

void sendMemories(Out& o, const pet::Pet& p) {
  const pet::PetState& s = p.s;
  o.raw("<div class=c><h2>Memories</h2><div class=g>");
  o.put("<span>Pebble Lift %u</span><span>River Dance %u</span>", s.liftBest, s.danceBest);
  o.put("<span>Drip Catch %u</span><span>Stone Skip %u</span>", s.dripBest, s.skipBest);
  o.put("<span>Lamb Crossing %u</span><span></span>", s.lambBest);
  o.put("<span>Seasons %u/4</span><span>Weather %u/5</span>", p.seasonSeenCount(), p.weatherSeenCount());
  o.raw("</div></div>");
}

// One sprite (souvenir or form) as inline SVG (no request, nothing for the CSP to load): a path per colour, each run of
// pixels a 1-unit-thick stroke along the row's middle ("M x y.5 h n"). Missing ones: one dim silhouette.
void sendSpriteSvg(Out& o, const art::Sprite& sp, bool have) {
  const int rowBytes = (sp.w + 1) / 2;
  auto px = [&](int x, int y) {
    uint8_t b = sp.px[y * rowBytes + x / 2];
    return (x & 1) ? (b & 0x0f) : (b >> 4);
  };
  o.put("<svg viewBox=\"0 0 %u %u\">", sp.w, sp.h);
  for (int col = 1; col < 16; ++col) {
    bool open = false;
    for (int y = 0; y < sp.h; ++y) {
      for (int x = 0; x < sp.w;) {
        int v = px(x, y);
        if (!v || (have && v != col)) { ++x; continue; }
        int run = 0;
        while (x + run < sp.w && (have ? px(x + run, y) == col : px(x + run, y) != 0)) ++run;
        if (!open) {
          const uint8_t* rgb = art::kPalette[sp.bank * 16 + col];
          if (have) o.put("<path stroke=\"#%02x%02x%02x\" d=\"", rgb[0], rgb[1], rgb[2]);
          else o.raw("<path stroke=\"#4a4278\" d=\"");
          open = true;
        }
        o.put("M%d %d.5h%d", x, y, run);
        x += run;
      }
    }
    if (open) o.raw("\"/>");
    if (!have) break;  // the silhouette is one path
  }
  o.raw("</svg>");
}

void sendSouvenirs(Out& o, const pet::Pet& p) {
  o.put("<div class=c><h2>Souvenirs %d/%d</h2><div class=v>", p.souvenirCount(), pet::rules::kSouvenirCount);
  for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {
    bool have = (p.s.souvenirs >> i) & 1;
    o.raw("<div>");
    sendSpriteSvg(o, souvenirArt(i), have);
    o.put("<br>%s</div>", have ? pet::souvenirName(i) : "?");
  }
  o.raw("</div><p class=d>Pebblit brings them back from exploring; the Mystery Pebble in the Dew Shop finds one too."
        "</p></div>");
}

void sendForms(Out& o, const pet::Pet& p) {
  o.put("<div class=c><h2>Forms %u/%d</h2><div class=\"v f\">", p.formsRaisedCount(), pet::rules::kAdultFormCount);
  for (int i = 0; i < pet::rules::kAdultFormCount; ++i) {
    bool have = (p.s.formsRaised >> i) & 1u;
    o.raw("<div>");
    sendSpriteSvg(o, *formFor(pet::kAdultForms[i]).rest, have);
    char hint[40];
    escapeHtml(pet::formHint(i), hint, sizeof(hint));
    o.put("<br>%s<br>%s</div>", have ? pet::stageName(pet::kAdultForms[i]) : "?", hint);
  }
  o.raw("</div><p class=d>Every adult you raise stays here, across generations.</p></div>");
}

void sendJournal(Out& o, const char* past) {
  o.raw("<div class=c><h2>Journal</h2>");
  if (!past || !past[0]) o.raw("<p class=d>No stones have gone downriver yet.</p>");
  char line[120], esc[200];
  while (past && *past) {
    const char* nl = std::strchr(past, '\n');
    size_t len = nl ? size_t(nl - past) : std::strlen(past);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    std::memcpy(line, past, len);
    line[len] = '\0';
    escapeHtml(line, esc, sizeof(esc));
    if (esc[0]) o.put("<p>%s</p>", esc);
    past = nl ? nl + 1 : past + std::strlen(past);
  }
  o.raw("<p class=d>The Journal stays on this Pebblit; it is not part of a backup.</p></div>");
}

void sendWifiNotice(Out& o, WifiNotice n) {
  switch (n) {
    case WifiNotice::Added: o.raw("<p class=n>Saved. Pebblit will use it when it is nearby.</p>"); break;
    case WifiNotice::Forgotten: o.raw("<p class=n>Forgotten. The portal stays open until you close it.</p>"); break;
    case WifiNotice::Full: o.raw("<p class=n>5 networks are already saved. Forget one first.</p>"); break;
    case WifiNotice::Invalid:
      o.raw("<p class=n>Check the name (1-32 characters) and the password (8-63 characters, or empty for an open"
            " network).</p>");
      break;
    default: break;
  }
}

bool isSaved(const char* ssid) {
  for (uint8_t i = 0; i < net::credCount(); ++i) {
    if (!std::strcmp(net::credSsid(i), ssid)) return true;
  }
  return false;
}

// Tapping a row fills the name field (portal_script.cpp, data-pick); names are escaped like all pet text.
// `closing`: the portal is about to close, so the page must not ask again (no #scan).
void sendNearby(Out& o, bool home, bool closing) {
  char esc[200];
  const pet::ScanList& l = net::nearby();
  o.raw("<h3>Add a network</h3>");
  if (net::scanning()) {  // the page asks again by itself; the button is the way out if it stops
    o.raw(closing ? "<p class=d>" : "<p class=d id=scan>");
    o.raw("Looking for networks&hellip;</p><button type=button class=s data-get=/page>"
          "Show the list</button>");
  }
  else if (!l.count) o.raw("<p class=d>No networks found nearby.</p>");
  else o.raw("<p class=d>Tap your network, then type its password.</p>");
  for (uint8_t i = 0; i < l.count; ++i) {
    const pet::ScanNet& n = l.items[i];
    escapeHtml(n.ssid, esc, sizeof(esc));
    o.raw("<button type=button class=w data-pick=\"");  // an escaped name is up to 192 bytes: raw, not put
    o.raw(esc);
    o.raw(n.open ? "\" data-open><b>" : "\"><b>");
    o.raw(esc);
    o.put("</b><span>%s%s%s</span></button>", isSaved(n.ssid) ? "saved &middot; " : "",
          n.open ? "open &middot; " : "&#128274; ", pet::signalWord(n.rssi));
  }
  if (home && !net::scanning()) o.raw("<button type=button class=s data-get=/wifi/scan>Search again</button>");
}

void sendWifiCard(Out& o, const PortalPage& pg) {
  char esc[200];
  o.raw("<div class=c id=wifi><h2>WiFi networks</h2>");
  sendWifiNotice(o, pg.wifiNotice);
  o.raw("<h3>Saved</h3>");
  if (!net::credCount()) o.raw("<p class=d>No networks saved yet.</p>");
  for (uint8_t i = 0; i < net::credCount(); ++i) {
    escapeHtml(net::credSsid(i), esc, sizeof(esc));
    o.raw("<form data-x=/wifi/forget class=k><span>");
    o.raw(esc);
    o.raw("</span><input type=hidden name=ssid value=\"");
    o.raw(esc);
    o.raw("\"><button>Forget</button></form>");
  }
  sendNearby(o, pg.home, pg.notice == PortalNotice::Named);
  o.raw_P(kWifiAdd);
  o.raw("</div>");
}

}  // namespace

bool portalCsp(char* out, size_t cap) {
  uint8_t d[pet::Sha256::kDigest];
  char script[48], style[48];
  pet::Sha256 h;
  h.update(kPortalScript, strlen_P(kPortalScript));
  h.finish(d);
  bool ok = pet::base64Encode(d, sizeof(d), script, sizeof(script));
  h.reset();
  h.update(kStyle, strlen_P(kStyle));
  h.finish(d);
  ok = ok && pet::base64Encode(d, sizeof(d), style, sizeof(style));
  int n = std::snprintf(out, cap,
                        "default-src 'none'; script-src 'sha256-%s'; style-src 'sha256-%s'; connect-src 'self';"
                        " base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
                        script, style);
  return ok && n > 0 && size_t(n) < cap;
}

void sendShell(PageSink& out) {
  auto put = [&out](PGM_P s) { out.write(s, strlen_P(s)); };
  put(kShellTop);
  put(kStyle);
  put("</style></head><body><main id=m>");
  put(kKeyCard);
  put("</main><template id=kt0>");
  put(kKeyCard);
  put("</template><script>");
  put(kPortalScript);
  put("</script></body></html>");
}

void sendPortalPage(PageSink& sink, const AppContext& c, const PortalPage& pg) {
  Out o(sink, pg);
  sendNotice(o, pg);
  sendIdentity(o, c);
  if (pg.naming) o.raw_P(kNameForm);
  sendNeeds(o, c.pet->s);
  sendBond(o, c.pet->s);
  sendPersonality(o, *c.pet);
  sendRiverbank(o, *c.pet);
  sendMemories(o, *c.pet);
  sendSouvenirs(o, *c.pet);
  sendForms(o, *c.pet);
  sendJournal(o, pg.past);
  sendWifiCard(o, pg);
  o.raw("<div class=c><h2>Backup</h2>");
  if (!pg.home) o.raw_P(kDirectHint);
  o.raw_P(kBackupTop);
  if (pg.hex && pg.hex[0]) o.raw(pg.hex);
  o.raw_P(kRestore);
}

}  // namespace app
