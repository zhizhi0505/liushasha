/*============================================================================
 *  core_cm3.c  ---  placeholder file (original content removed on purpose)
 *
 *  Backup of the original file:  core_cm3.c.original_bak
 *
 *  Why this file is empty:
 *  core_cm3.h in this project is CMSIS V1.30, which already defines all
 *  functions (NVIC_xxx, __get_xxx, __set_xxx, __LDREX / __STREX ...) as
 *  "static __INLINE" inside the header. The implementations in this .c file
 *  were therefore duplicated and never used by any other module.
 *  The embedded __ASM blocks in the original file crash armcc 5.05
 *  (exit code 0xC0000417), so core_cm3.o was never produced and the linker
 *  reported: L6002U: Could not open file core_cm3.o.
 *
 *  Fix: keep this file (project structure unchanged) but leave it empty,
 *  then rebuild. No functionality is affected.
 *============================================================================*/
