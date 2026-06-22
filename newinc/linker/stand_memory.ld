/* IncV3 register-dump stand — flat single image linked at flash 0x0000.
 * LPC824M201JDH20: 32 KB flash, 8 KB SRAM.
 * Difference vs the old incv3 app linker: memFlashStart 0x2400 -> 0x0000,
 * memFlashSize 0x5A00 -> 0x8000 (no separate bootloader). */

  memFlashStart   = 0x0000 ;
  memFlashSize    = 0x8000 ;        /* 32 KB */
  memFullRamStart = 0x10000000 ;
  memFullRamSize  = 0x2000 ;        /* 8 KB  */
  memShareSize    = 0x100 ;         /* top 256 B kept as RamShare (warm-reset handshake) */

  memRamStart  = memFullRamStart ;
  memRamSize   = memFullRamSize - memShareSize ;
  memShareStart = memRamStart + memRamSize ;

MEMORY
{
  MFlash32 (rx)  : ORIGIN = memFlashStart, LENGTH = memFlashSize
  RamLoc8  (rwx) : ORIGIN = memRamStart,   LENGTH = memRamSize
  RamShare (rwx) : ORIGIN = memShareStart, LENGTH = memShareSize
}

  __base_MFlash32 = memFlashStart ;
  __base_Flash    = memFlashStart ;
  __top_MFlash32  = memFlashStart + memFlashSize ;
  __top_Flash     = memFlashStart + memFlashSize ;
  __base_RamLoc8  = memRamStart ;
  __base_RAM      = memRamStart ;
  __top_RamLoc8   = memRamStart + memRamSize ;
  __top_RAM       = memRamStart + memRamSize ;
  __base_RamShare = memShareStart ;
  __top_RamShare  = memShareStart + memShareSize ;
