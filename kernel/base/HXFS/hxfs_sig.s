section .rodata
global hxfs_magic_signature
hxfs_magic_signature:
    db "HXFS2.0", 0

section .text
global hxfs_verify_sig
hxfs_verify_sig:
    mov eax, [hxfs_magic_signature]
    cmp eax, 0x53465848      ; "HXFS" in little-endian
    jne .fail
    mov eax, 1
    ret
.fail:
    xor eax, eax
    ret
