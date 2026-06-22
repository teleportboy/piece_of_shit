// newinc/src/store.h
// Persists the writable ISM330DLC configuration to the last 1 KB flash sector of
// the LPC824 via IAP. storeSave() snapshots every RW register; storeLoad()
// re-applies a valid saved snapshot on boot. One 256-byte page holds a magic +
// the RW register set.
#pragma once
#include <stdint.h>

bool storeSave(void);   // true on IAP success
bool storeLoad(void);   // true if a valid snapshot was found and applied
