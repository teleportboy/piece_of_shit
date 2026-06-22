// newinc/src/params.h
// Parameter engine: maps protocol names (xl.odr, g.fs, bdu, ...) to ISM330DLC
// register bitfields, with enum<->bits mapping and range validation. Uses ism_if
// only, so it is fully host-testable.
#pragma once
#include <stdint.h>

enum ParamGroup  { PG_ACCEL, PG_GYRO, PG_COMMON, PG_FIFO, PG_TAP, PG_WAKE, PG_FF, PG_TILT, PG_OFFSET, PG_INT };
enum ParamUse    { PU_CORE, PU_USEFUL, PU_SITUATIONAL, PU_NICHE };
enum ParamType   { PT_ENUM, PT_INT, PT_BOOL };
enum ParamAccess { PA_R, PA_RW };

enum { PARAM_OK = 0, PARAM_UNKNOWN = 1, PARAM_RANGE = 2 };

// For PT_ENUM: vals[i] is the user-facing value, code[i] the raw bitfield value
// (already shifted into position 0). nVals entries. unit may be nullptr.
// For PT_INT: min..max user range, code = (user value & mask>>shift) two's-complement.
// For PT_BOOL: 0/1, code = same.
typedef struct {
    const char *name;
    uint8_t     group;     // ParamGroup
    uint8_t     use;       // ParamUse
    uint8_t     addr;      // register address
    uint8_t     mask;      // in-register bit mask (e.g. 0xF0)
    uint8_t     shift;     // right-shift to normalise the field to bit 0
    uint8_t     type;      // ParamType
    uint8_t     access;    // ParamAccess
    const char *unit;      // "Hz","g","dps","mg","ms", or nullptr
    int8_t      nVals;     // PT_ENUM: count; PT_INT: -1 sentinel
    int16_t     vals[12];  // PT_ENUM user values; PT_INT: [min,max]
    uint8_t     code[12];  // PT_ENUM raw codes (PT_INT/BOOL unused)
} IsmParam;

const IsmParam *paramFind(const char *name);
int             paramCount(void);
const IsmParam *paramAt(int i);

bool paramGet(const char *name, int32_t *out);     // false if unknown
int  paramSet(const char *name, int32_t val);      // PARAM_OK/UNKNOWN/RANGE
void paramList(void (*cb)(const IsmParam *, void *), void *ctx);
int  paramCapsLine(const IsmParam *p, char *buf, int cap);   // returns length
