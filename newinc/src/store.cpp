// newinc/src/store.cpp
// Saves/loads the writable ISM330DLC sensor config to/from the last 1 KB flash
// sector (sector 31, 0x7C00) of the LPC824 using the IAP ROM API.
// ARM-only: calls Chip_IAP_* from lpc_chip_82x and uses __disable_irq/__enable_irq.
// Functional test deferred to Phase Z (requires live hardware + A8 wiring).
#include "store.h"
#include "ism_if.h"
#include "ism330dlc_regs.h"
#include "chip.h"
#include "iap.h"

#define STORE_SECTOR   31u          // last 1 KB sector of the 32 KB LPC824 flash
#define STORE_ADDR     0x7C00u      // sector 31 base address
#define STORE_PAGE     256u         // IAP minimum write block (bytes)
#define STORE_MAGIC    0x49334353u  // 'I3CS'

// In-RAM page image; must be word-aligned so IAP can read it as the source.
static uint32_t g_page[STORE_PAGE / 4];

// storeSave -- snapshot every RW register and write to flash via IAP.
// Sequence: fill g_page, disable IRQ, Prepare, Erase, Prepare, CopyRamToFlash.
// Returns true if IAP reports IAP_CMD_SUCCESS for every step.
bool storeSave(void)
{
    // Fill the entire page with 0xFF (erased value) before writing fields.
    uint8_t *p = reinterpret_cast<uint8_t *>(g_page);
    for (uint32_t i = 0; i < STORE_PAGE; i++) {
        p[i] = 0xFF;
    }

    // Header: word 0 = magic, word 1 = RW register count (filled after scan).
    g_page[0] = STORE_MAGIC;

    // Bytes 8..8+n*2-1: pairs of (addr, value) for each RW register.
    int n = 0;
    for (int i = 0; i < ISM_REG_COUNT; i++) {
        const IsmRegInfo *r = &ISM_REGS[i];
        if (r->access != 1) {
            continue; // only RW (access==1) registers are saved
        }
        p[8 + n * 2 + 0] = r->addr;
        p[8 + n * 2 + 1] = ismRead(r->addr);
        n++;
    }
    g_page[1] = static_cast<uint32_t>(n);

    // IAP requires interrupts disabled during flash operations.
    __disable_irq();
    uint8_t rc = Chip_IAP_PreSectorForReadWrite(STORE_SECTOR, STORE_SECTOR);
    if (rc == IAP_CMD_SUCCESS) {
        rc = Chip_IAP_EraseSector(STORE_SECTOR, STORE_SECTOR);
    }
    if (rc == IAP_CMD_SUCCESS) {
        rc = Chip_IAP_PreSectorForReadWrite(STORE_SECTOR, STORE_SECTOR);
    }
    if (rc == IAP_CMD_SUCCESS) {
        rc = Chip_IAP_CopyRamToFlash(STORE_ADDR, g_page, STORE_PAGE);
    }
    __enable_irq();

    return (rc == IAP_CMD_SUCCESS);
}

// storeLoad -- read the saved page from flash and re-apply each register.
// Returns false if the magic is missing (blank or corrupt sector).
// Sanity-limits n to 64 to guard against corrupted count field.
bool storeLoad(void)
{
    const uint32_t *f = reinterpret_cast<const uint32_t *>(STORE_ADDR);
    if (f[0] != STORE_MAGIC) {
        return false;
    }

    const uint8_t *p = reinterpret_cast<const uint8_t *>(STORE_ADDR);
    uint32_t n = f[1];
    if (n > 64u) {
        return false; // sanity check: 64 pairs = 128 bytes, fits in page after header
    }

    for (uint32_t i = 0; i < n; i++) {
        uint8_t addr = p[8 + i * 2 + 0];
        uint8_t val  = p[8 + i * 2 + 1];
        ismWrite(addr, val);
    }
    return true;
}
