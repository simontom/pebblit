#include "supper_pay.h"

namespace pet {

bool fedToday(const Pet& pet, const Pals& pals) { return pals.supperKey == pet.dayKey(); }

SupperPay paySupper(Pet& pet, Pals& pals, bool (*storePals)(const Pals&)) {
  SupperPay pay;
  pay.fedBefore = fedToday(pet, pals);
  // A pet that would get nothing keeps its supper of the day.
  if (pay.fedBefore || pet.s.dormant || pet.s.stage == Stage::Dewstone) return pay;
  Pals stamped = pals;
  stamped.supperKey = pet.dayKey();
  if (!storePals(stamped)) return pay;
  pals = stamped;
  pay.gain = pet.supper();
  pay.paid = true;
  return pay;
}

}  // namespace pet
