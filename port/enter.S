.text
.global enter_game
.type enter_game, %function
enter_game:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    mov x9, #0x94000000
    mov sp, x9
    blr x0
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret
