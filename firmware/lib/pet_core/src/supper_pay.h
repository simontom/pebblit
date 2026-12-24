// What a settled supper gives the pet (Feature 7), once per day of its life. Pure C++17.
#pragma once
#include "pals.h"
#include "pet.h"

namespace pet {

// Has it had its supper of the day?
bool fedToday(const Pet& pet, const Pals& pals);

struct SupperPay {
  bool paid = false;       // then save the pet at once
  bool fedBefore = false;  // it had one today already
  SupperGain gain;
};

// Call it once for each Supper::takeSettlement(). The order is the point: first the stamp is stored, then the pet is
// paid, then the caller saves the pet. When the power fails in between, a reward is lost, but none is paid twice. If
// the stamp cannot be stored nothing is paid, and the next supper tries again.
SupperPay paySupper(Pet& pet, Pals& pals, bool (*storePals)(const Pals&));

}  // namespace pet
