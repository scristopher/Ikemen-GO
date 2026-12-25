OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)
PHDRS {
    text PT_LOAD FLAGS (0x5);
    ro PT_LOAD FLAGS (0x4);
    relro PT_LOAD FLAGS (0x6);
    data PT_LOAD FLAGS (0x6);
    tls PT_TLS FLAGS (0x4);
    dynamic PT_DYNAMIC FLAGS (0x6);
}
SECTIONS {
    .text 0 : ALIGN(CONSTANT(MAXPAGESIZE)) {
        PROVIDE_HIDDEN(__executable_text = .);
        QUAD(0xcccccccccccccccc)
        QUAD(0xcccccccccccccccc)
        KEEP(*go.o(.text .text.*))
        *(.text .text.*)
        *(.plt .plt.*) *(__lcxx_override)
    } : text
    .eh_frame_hdr : ALIGN(CONSTANT(MAXPAGESIZE)) { KEEP(*(.eh_frame_hdr)) } : ro
    .eh_frame : { KEEP(*(.eh_frame)) } : ro
    .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } : ro
    .rodata : { *(.rodata .rodata.*) } : ro
    . = ALIGN(CONSTANT(MAXPAGESIZE));
    .tdata : { *(.tdata .tdata.*) } : relro : tls
    .tbss : { *(.tbss .tbss.*) } : relro : tls
    .data.rel.ro : { *(.data.rel.ro .data.rel.ro.*) KEEP(*(.typelink .itablink .gosymtab .gopclntab)) } : relro
    .got : { *(.got) } : relro
    .got.plt : { *(.got.plt) } : relro
    .init_array : {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array .ctors))
        PROVIDE_HIDDEN(__init_array_end = .);
    } : relro
    .dynsym : { *(.dynsym) } : relro
    .gnu.hash : { *(.gnu.hash) } : relro
    .dynstr : { *(.dynstr) } : relro
    .rela.dyn : { *(.rela.dyn) } : relro
    .rela.plt : { *(.rela.plt) } : relro
    . = ALIGN(CONSTANT(MAXPAGESIZE));
    .dynamic : { *(.dynamic) } : data : dynamic
    .data : { KEEP(*(.go.module)) *(.go.buildinfo) *(.go.fipsinfo) *(.noptrdata) *(.data .data.*) } : data
    .bss : { *(.bss .bss.*) *(.noptrbss) *(COMMON) } : data
}
PROVIDE(__eh_frame_start = ADDR(.eh_frame));
PROVIDE(__eh_frame_end = ADDR(.eh_frame) + SIZEOF(.eh_frame));
PROVIDE(__eh_frame_hdr_start = ADDR(.eh_frame_hdr));
PROVIDE(__eh_frame_hdr_end = ADDR(.eh_frame_hdr) + SIZEOF(.eh_frame_hdr));
