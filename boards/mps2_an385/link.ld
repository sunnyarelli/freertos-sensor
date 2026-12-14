/* MPS2-AN385: 4 MiB code SRAM at 0, 4 MiB data SRAM at 0x20000000 (QEMU loads the ELF). */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 4M
}

INCLUDE cortex_m_sections.ld
