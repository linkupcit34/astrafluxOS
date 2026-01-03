#include "idt.h"
#include "mm/vmm.h"
#include "lib/io.h"
#include "log.h"
#include "task.h"
#include "signal.h"

struct idt_entry idt[256];
static struct idt_ptr idtp;

extern void asm_exc_divide_by_zero();
extern void asm_exc_debug();
extern void asm_exc_non_maskable_interrupt();
extern void asm_exc_breakpoint();
extern void asm_exc_overflow();
extern void asm_exc_bound_range_exceeded();
extern void asm_exc_invalid_opcode();
extern void asm_exc_device_not_available();
extern void asm_exc_double_fault();
extern void asm_exc_invalid_tss();
extern void asm_exc_segment_not_present();
extern void asm_exc_stack_segment_fault();
extern void asm_exc_general_protection_fault();
extern void asm_exc_page_fault();
extern void asm_exc_floating_point_error();
extern void asm_exc_alignment_check();
extern void asm_exc_machine_check();
extern void asm_exc_simd_floating_point_exception();
extern void asm_exc_virtualization_exception();
extern void asm_exc_security_exception();

extern void asm_irq0(void);
extern void asm_irq1(void);
extern void asm_irq2(void);
extern void asm_irq3(void);
extern void asm_irq4(void);
extern void asm_irq5(void);
extern void asm_irq6(void);
extern void asm_irq7(void);
extern void asm_irq8(void);
extern void asm_irq9(void);
extern void asm_irq10(void);
extern void asm_irq11(void);
extern void asm_irq12(void);
extern void asm_irq13(void);
extern void asm_irq14(void);
extern void asm_irq15(void);

/* interrupt_frame_t is defined in idt.h */

void exception_handler(interrupt_frame_t* frame) {
    if (frame->int_no == 14) {
        uint64_t cr2;
        __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
        if (vmm_handle_page_fault(cr2, frame->err_code) == 0) {
            return; // COW handled successfully
        }

        cli();
        log_error("Page Fault at 0x%lx", cr2);
        log_error("Error code: 0x%lx (P:%d, W:%d, U:%d, R:%d, I:%d)", 
            frame->err_code,
            (frame->err_code & 0x1) ? 1 : 0,
            (frame->err_code & 0x2) ? 1 : 0,
            (frame->err_code & 0x4) ? 1 : 0,
            (frame->err_code & 0x8) ? 1 : 0,
            (frame->err_code & 0x10) ? 1 : 0);
    } else {
        cli();
        log_error("Exception: %d, Error Code: %d", (int)frame->int_no, (int)frame->err_code);
    }

    log_error("RIP: 0x%lx, CS: 0x%lx, RFLAGS: 0x%lx", frame->rip, frame->cs, frame->rflags);
    log_error("RSP: 0x%lx, SS: 0x%lx", frame->rsp, frame->ss);
    
    // Dump some registers
    log_error("RAX: 0x%lx, RCX: 0x%lx, RDX: 0x%lx", frame->rax, frame->rcx, frame->rdx);
    log_error("RDI: 0x%lx, RSI: 0x%lx", frame->rdi, frame->rsi);

    while (1) __asm__("hlt");
}

void (*irq_handlers[16])(interrupt_frame_t*) = {0};

void idt_register_interrupt_handler(uint8_t vector, void (*handler)(interrupt_frame_t*)) {
    if (vector >= 32 && vector <= 47) {
        irq_handlers[vector - 32] = handler;
    }
}

uint64_t irq_handler(interrupt_frame_t* frame) {
    uint64_t rsp = (uint64_t)frame;

    if (frame->int_no >= 32 && frame->int_no <= 47) {
        if (irq_handlers[frame->int_no - 32]) {
            irq_handlers[frame->int_no - 32](frame);
        }

        // Send EOI (End of Interrupt) to PIC
        if (frame->int_no >= 40) {
            outb(0xA0, 0x20);
        }
        outb(0x20, 0x20);

        // Preemptive scheduling on timer interrupt (IRQ0 -> Vector 32)
        if (frame->int_no == 32) {
            rsp = schedule(rsp);
        }
    }

    // Handle signals before returning to user space
    if ((frame->cs & 0x3) == 3) {
        signal_handle_pending();
    }

    return rsp;
}

static void idt_set_gate(uint8_t num, uint64_t base, uint16_t sel, uint8_t flags) {
    idt[num].offset_low  = (base & 0xFFFF);
    idt[num].offset_mid  = (base >> 16) & 0xFFFF;
    idt[num].offset_high = (base >> 32) & 0xFFFFFFFF;
    idt[num].selector    = sel;
    idt[num].ist         = 0;
    idt[num].type_attr   = flags;
    idt[num].reserved    = 0;
}

void idt_init() {
    idtp.limit = (sizeof(struct idt_entry) * 256) - 1;
    idtp.base  = (uint64_t)&idt;

    /* 0x8E = Interrupt Gate, Present, Ring 0 */
    idt_set_gate(0,  (uint64_t)asm_exc_divide_by_zero,          0x08, 0x8E);
    idt_set_gate(1,  (uint64_t)asm_exc_debug,                   0x08, 0x8E);
    idt_set_gate(2,  (uint64_t)asm_exc_non_maskable_interrupt,  0x08, 0x8E);
    idt_set_gate(3,  (uint64_t)asm_exc_breakpoint,              0x08, 0x8E);
    idt_set_gate(4,  (uint64_t)asm_exc_overflow,                0x08, 0x8E);
    idt_set_gate(5,  (uint64_t)asm_exc_bound_range_exceeded,    0x08, 0x8E);
    idt_set_gate(6,  (uint64_t)asm_exc_invalid_opcode,          0x08, 0x8E);
    idt_set_gate(7,  (uint64_t)asm_exc_device_not_available,    0x08, 0x8E);
    idt_set_gate(8,  (uint64_t)asm_exc_double_fault,            0x08, 0x8E);
    idt_set_gate(10, (uint64_t)asm_exc_invalid_tss,             0x08, 0x8E);
    idt_set_gate(11, (uint64_t)asm_exc_segment_not_present,     0x08, 0x8E);
    idt_set_gate(12, (uint64_t)asm_exc_stack_segment_fault,     0x08, 0x8E);
    idt_set_gate(13, (uint64_t)asm_exc_general_protection_fault,0x08, 0x8E);
    idt_set_gate(14, (uint64_t)asm_exc_page_fault,               0x08, 0x8E);
    idt_set_gate(16, (uint64_t)asm_exc_floating_point_error,    0x08, 0x8E);
    idt_set_gate(17, (uint64_t)asm_exc_alignment_check,         0x08, 0x8E);
    idt_set_gate(18, (uint64_t)asm_exc_machine_check,           0x08, 0x8E);
    idt_set_gate(19, (uint64_t)asm_exc_simd_floating_point_exception, 0x08, 0x8E);
    idt_set_gate(20, (uint64_t)asm_exc_virtualization_exception,0x08, 0x8E);
    idt_set_gate(21, (uint64_t)asm_exc_security_exception,      0x08, 0x8E);

    // Remap PIC
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20); // Master offset 32
    outb(0xA1, 0x28); // Slave offset 40
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0x0);
    outb(0xA1, 0x0);

    // IRQs
    idt_set_gate(32, (uint64_t)asm_irq0,  0x08, 0x8E);
    idt_set_gate(33, (uint64_t)asm_irq1,  0x08, 0x8E);
    idt_set_gate(34, (uint64_t)asm_irq2,  0x08, 0x8E);
    idt_set_gate(35, (uint64_t)asm_irq3,  0x08, 0x8E);
    idt_set_gate(36, (uint64_t)asm_irq4,  0x08, 0x8E);
    idt_set_gate(37, (uint64_t)asm_irq5,  0x08, 0x8E);
    idt_set_gate(38, (uint64_t)asm_irq6,  0x08, 0x8E);
    idt_set_gate(39, (uint64_t)asm_irq7,  0x08, 0x8E);
    idt_set_gate(40, (uint64_t)asm_irq8,  0x08, 0x8E);
    idt_set_gate(41, (uint64_t)asm_irq9,  0x08, 0x8E);
    idt_set_gate(42, (uint64_t)asm_irq10, 0x08, 0x8E);
    idt_set_gate(43, (uint64_t)asm_irq11, 0x08, 0x8E);
    idt_set_gate(44, (uint64_t)asm_irq12, 0x08, 0x8E);
    idt_set_gate(45, (uint64_t)asm_irq13, 0x08, 0x8E);
    idt_set_gate(46, (uint64_t)asm_irq14, 0x08, 0x8E);
    idt_set_gate(47, (uint64_t)asm_irq15, 0x08, 0x8E);

    idt_load(&idtp);
}
