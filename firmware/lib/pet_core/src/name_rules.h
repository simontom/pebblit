// What a pet's name may hold: one rule for restored saves, names that friends send, and names the player gives.
#pragma once
#include <cstddef>

namespace pet {

constexpr bool nameCharOk(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ';  // device entry is A-Z
}

// A typed name, without the spaces around it. False (and `out` unchanged) when nothing is left, it does
// not fit, or it holds another character: nothing is silently cut or replaced.
template <size_t N>
bool cleanName(const char* in, char (&out)[N]) {
  while (*in == ' ') ++in;
  size_t len = 0;
  for (size_t i = 0; in[i]; ++i) {
    if (!nameCharOk(in[i])) return false;
    if (in[i] != ' ') len = i + 1;
  }
  if (!len || len >= N) return false;
  for (size_t i = 0; i < N; ++i) out[i] = i < len ? in[i] : '\0';
  return true;
}

}  // namespace pet
