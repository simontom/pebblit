// Which characters a pet's name may hold: one rule for restored saves and for names that friends send.
#pragma once

namespace pet {

constexpr bool nameCharOk(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ';  // device entry is A-Z
}

}  // namespace pet
