#pragma once
#include "TxPolicy.h"
namespace nexus {
inline TxProfile buildTxProfile() {
  TxProfile p;
  p.provisioned = true;
  p.authorizedTest = true;
  p.minMHz = 2476.0f;
  p.maxMHz = 2476.0f;
  p.maxPowerDbm = -18;
  p.maxDutyPercent = 1;
  p.maxPayloadBytes = 32;
  return p;
}
}
