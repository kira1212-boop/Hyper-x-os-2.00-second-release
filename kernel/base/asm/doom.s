.code32
.section .rodata
.align 16
.globl doom_wad_data
doom_wad_data:
    .incbin "wads/freedoom1.wad"
.globl doom_wad_end
doom_wad_end:

.section .text
.globl doom_asm_wad_ptr
doom_asm_wad_ptr:
    movl $doom_wad_data, %eax
    ret

.globl doom_asm_wad_size
doom_asm_wad_size:
    movl $doom_wad_end, %eax
    subl $doom_wad_data, %eax
    ret

# int32_t doom_asm_find_lump(const char* name8)
# Scans IWAD directory in assembly and returns lump index or -1
.globl doom_asm_find_lump
doom_asm_find_lump:
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 16(%esp), %edi         # target 8-char name pointer
    movl $doom_wad_data, %ebx
    movl 4(%ebx), %ecx          # numlumps
    movl 8(%ebx), %esi          # infotableofs
    addl %ebx, %esi             # esi = &directory[0]
    xorl %edx, %edx             # index = 0
1:
    cmpl %ecx, %edx
    jge 3f
    movl 8(%esi), %eax          # first 4 chars of lump name
    cmpl (%edi), %eax
    jne 2f
    movl 12(%esi), %eax         # next 4 chars of lump name
    cmpl 4(%edi), %eax
    jne 2f
    movl %edx, %eax             # matched lump index!
    jmp 4f
2:
    addl $16, %esi
    incl %edx
    jmp 1b
3:
    movl $-1, %eax
4:
    popl %edi
    popl %esi
    popl %ebx
    ret

.globl doom_asm_fast_dist
doom_asm_fast_dist:
    movl 4(%esp), %eax
    movl 8(%esp), %ecx
    testl %eax, %eax
    jns 1f
    negl %eax
1:
    testl %ecx, %ecx
    jns 2f
    negl %ecx
2:
    cmpl %ecx, %eax
    jge 3f
    xchgl %eax, %ecx
3:
    shrl $1, %ecx
    addl %ecx, %eax
    ret

.globl doom_asm_sin
doom_asm_sin:
    movl 4(%esp), %eax
    andl $1023, %eax
    movl %eax, %ecx
    shrl $8, %ecx
    andl $255, %eax
    cmpl $1, %ecx
    je 1f
    cmpl $2, %ecx
    je 2f
    cmpl $3, %ecx
    je 3f
    ret
1:
    movl $255, %edx
    subl %eax, %edx
    movl %edx, %eax
    ret
2:
    negl %eax
    ret
3:
    subl $255, %eax
    ret

.globl doom_asm_cos
doom_asm_cos:
    movl 4(%esp), %eax
    addl $256, %eax
    pushl %eax
    call doom_asm_sin
    addl $4, %esp
    ret

.section .rodata
.align 16
.globl grub_disk_data
grub_disk_data:
#ifdef REAL_GRUB_IMG
    .incbin "build/hxos2_grub.img"
#else
    .space 512
#endif
.globl grub_disk_end
grub_disk_end:
