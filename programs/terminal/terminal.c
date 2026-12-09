// Header: start
volatile unsigned char _start_header[16] __attribute__((section(".start_header"))) = {'_','_','_','I','A','M','P','R','O','G','R','A','M','_','_','_'};
// Header: info
volatile unsigned char _info_header[20] __attribute__((section(".info_header"))) = "terminal";
// Header: end
volatile unsigned char _end_header[16] __attribute__((section(".end_header"))) = {'_','_','_','E','N','D','P','R','O','G','R','A','M','_','_','_'};

#include "../../src/libs/string.h"
#include "../../src/libs/gfx.h"

// Entry point
void _start(void) __attribute__((section(".text.start")));
void _start(){
    // Переключаемся в графический режим
    asm volatile(
        "movl $0x25, %%eax\n"
        "movl $0x13, %%ebx\n"
        "int $0x22\n"
        :
        :
        : "eax", "ebx", "memory"
    );

    // Очищаем экран
    asm volatile(
        "movl $0x24, %%eax\n"
        "movl $0x01, %%ebx\n"
        "int $0x22\n"
        :
        :
        : "eax", "ebx", "memory"
    );

    // Рисуем рамку терминала
    asm volatile(
        "movl $0x23, %%eax\n"
        "movl $20, %%ebx\n"
        "movl $20, %%ecx\n"
        "movl $200, %%edx\n"
        "movl $140, %%esi\n"
        "movl $0x0F, %%edi\n"
        "int $0x22\n"
        :
        :
        : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory"
    );

    // Заголовок терминала
    asm volatile(
        "movl $0x23, %%eax\n"
        "movl $22, %%ebx\n"
        "movl $22, %%ecx\n"
        "movl $196, %%edx\n"
        "movl $10, %%esi\n"
        "movl $0x1F, %%edi\n"
        "int $0x22\n"
        :
        :
        : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory"
    );

    // Бесконечный цикл терминала
    while(1){
        asm volatile("hlt" ::: "memory");
    }
}
