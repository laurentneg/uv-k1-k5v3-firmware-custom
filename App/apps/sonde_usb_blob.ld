ENTRY(usb_blob)
SECTIONS {
    .text 0 : {
        *(.text.usbentry)
        *(.text .text.*)
        *(.rodata .rodata.*)
    }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note.*) }
}
