// The head every module has (switchbrew.org, "NSO" and "MOD0"): offsets the loader reads.
    .section .text.head, "ax", %progbits
    .word 0
    .word g_ModuleHeader - . + 4          // from the start of the module, which is 4 bytes back

    .section .rodata.head, "a", %progbits
    .word 0
    .word 10
    .asciz "randomizer"

    .section .rodata.mod0, "a", %progbits
    .balign 4
    .hidden g_ModuleHeader
    .global g_ModuleHeader
g_ModuleHeader:
    .ascii "MOD0"
    .word _DYNAMIC       - g_ModuleHeader
    .word g_BssBegin     - g_ModuleHeader
    .word g_BssEnd       - g_ModuleHeader
    .word g_UnwindBegin  - g_ModuleHeader
    .word g_UnwindEnd    - g_ModuleHeader
    .word g_LoaderObject - g_ModuleHeader

// The loader keeps its notes on this module here. 1.9.0's takes 0xd0 bytes.
    .section .bss.loader, "aw", %nobits
    .balign 16
g_LoaderObject:
    .space 0x200
