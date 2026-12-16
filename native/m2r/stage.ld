/* Flat blob: stage_entry at 0, then whatever else the compiler put in .text (nothing today: it is one function).
 * No data (the game's code pages are execute-only); build-stage.sh checks the entry, relocations and RIP-relative
 * access. */
SECTIONS
{
    . = 0;
    .text : {
        KEEP(*(.text.entry))
        *(.text .text.*)
    }
    /DISCARD/ : { *(.data*) *(.bss*) *(.comment) *(.note*) *(.eh_frame*) *(.debug*) *(.llvm*) }
}
