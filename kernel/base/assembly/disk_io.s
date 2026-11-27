bits 32
section .text
global asm_ata_write_words
global asm_ata_read_words

asm_ata_write_words:
    push edi
    push esi
    mov edx, [esp + 12]   ; port (0x1F0)
    mov esi, [esp + 16]   ; source buffer
    mov ecx, 256          ; 256 words = 512 bytes
    cld
    rep outsw
    pop esi
    pop edi
    ret

asm_ata_read_words:
    push edi
    push esi
    mov edx, [esp + 12]   ; port (0x1F0)
    mov edi, [esp + 16]   ; dest buffer
    mov ecx, 256
    cld
    rep insw
    pop edi
    pop esi
    ret
