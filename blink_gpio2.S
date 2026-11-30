/* Blink GPIO2 para ESP-WROOM-32, ensamblado con xtensa-esp32-elf-gcc.
 * Escribe 0x3FF44004 (GPIO_OUT_REG) con retardo de ~1 s por nivel a 1 MHz.
 * El literal va en 0x400D0000 y el codigo arranca en 0x400D0004.
 */
    .section .text
    .align 4
.Lgpio:
    .word 0x3FF44004

    .align 4
    .global start
start:
    l32r    a2, .Lgpio
    j       high_phase

    .global high_phase
high_phase:
    movi    a3, 4
    s32i    a3, a2, 0          /* GPIO2 = HIGH */
    movi    a6, 100
h_outer:
    movi    a5, 5000
h_inner:
    addi.n  a5, a5, -1
    bnez    a5, h_inner
    addi.n  a6, a6, -1
    bnez    a6, h_outer

    movi    a3, 0
    s32i    a3, a2, 0          /* GPIO2 = LOW */
    movi    a6, 100
l_outer:
    movi    a5, 5000
l_inner:
    addi.n  a5, a5, -1
    bnez    a5, l_inner
    addi.n  a6, a6, -1
    bnez    a6, l_outer
    j       high_phase
