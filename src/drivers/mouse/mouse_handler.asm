global asm_mouse_handler

extern mouse_handler

section .text

asm_mouse_handler:
    pusha
    call mouse_handler
    popa
    iretd
