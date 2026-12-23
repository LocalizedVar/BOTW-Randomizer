/* One module of three segments (code, constants, data), each on its own pages. */
OUTPUT_ARCH(aarch64)
ENTRY(ModuleStart)
PHDRS { code PT_LOAD FLAGS(5); constants PT_LOAD FLAGS(4); data PT_LOAD FLAGS(6); dynamic PT_DYNAMIC; }
SECTIONS
{
    . = 0;
    g_ImageBegin = .;
    .text : { KEEP(*(.text.head)) *(.text .text.*) } :code
    .plt : { *(.plt .plt.*) } :code
    . = ALIGN(0x1000);
    .rodata.head : { KEEP(*(.rodata.head)) } :constants
    .rodata.mod0 : { KEEP(*(.rodata.mod0)) } :constants
    .hash : { *(.hash) } :constants
    .gnu.hash : { *(.gnu.hash) } :constants
    .dynsym : { *(.dynsym) } :constants
    .dynstr : { *(.dynstr) } :constants
    .rela.dyn : { *(.rela.*) } :constants
    .rodata : { *(.rodata .rodata.*) } :constants
    g_UnwindBegin = .;
    g_UnwindEnd = .;
    . = ALIGN(0x1000);
    .data : { *(.data .data.*) } :data
    .init_array : { g_ConstructorsBegin = .; KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array)) g_ConstructorsEnd = .; } :data
    .dynamic : { *(.dynamic) } :data :dynamic
    .got : { *(.got) *(.got.plt) } :data
    . = ALIGN(16);
    g_BssBegin = .;
    .bss : { *(.bss.loader) *(.bss .bss.*) *(COMMON) } :data
    . = ALIGN(16);
    g_BssEnd = .;
    /DISCARD/ : { *(.comment) *(.note.*) *(.eh_frame*) *(.gnu.version*) *(.interp) }
}
