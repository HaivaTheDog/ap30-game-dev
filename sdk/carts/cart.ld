/* A cart runs at CART_CODE, with its variables from CART_DATA (carts/cart.h).
 * tools/cart.py checks the sizes. */
ENTRY(cart)
SECTIONS
{
    .text 0x03081a94 : {
        KEEP(*(.cart))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    }
    __code_end = .;
    .data 0x03025ba4 : { *(.data .data.*) . = ALIGN(4); }
    __data_end = .;
    .bss : { *(.bss .bss.* COMMON) . = ALIGN(4); }
    __bss_end = .;
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) *(.note*) }
}
