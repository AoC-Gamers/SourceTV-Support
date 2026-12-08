// SPDX-License-Identifier: GPL-3.0-only
.intel_syntax noprefix
.global _start, continue_muzzleflash, finish_fire_event
.global should_draw_viewmodel, get_weapon_owner, hltv_flag

.macro check expected, model, gun
    push OFFSET FLAT:\model
    push OFFSET FLAT:\gun
    call fire_event
    add esp, 8
    cmp eax, \expected
    jne failed
.endm

.text
_start:
    check 1, 0, 0
    mov BYTE PTR [hltv_flag], 1
    check 1, observed_model, watched_gun
    check 0, observed_model, other_gun
    check 0, 0, watched_gun
    check 0, observed_model, unowned_gun
    mov BYTE PTR [draw_result], 0
    check 0, observed_model, watched_gun
    xor ebx, ebx
    jmp exit

failed:
    mov ebx, 1
exit:
    mov eax, 1
    int 0x80

fire_event:
    push ebp
    mov ebp, esp
    and esp, -16
    sub esp, 16
    jmp muzzleflash_guard

continue_muzzleflash:
    xor eax, eax
    cmp DWORD PTR [esp], -1
    sete al
    leave
    ret

finish_fire_event:
    xor eax, eax
    leave
    ret

should_draw_viewmodel:
    movzx eax, BYTE PTR [draw_result]
    ret

get_weapon_owner:
    mov eax, DWORD PTR [esp + 4]
    mov eax, DWORD PTR [eax]
    ret

get_viewmodel_owner:
    mov eax, DWORD PTR [esp + 4]
    mov eax, DWORD PTR [eax + 4]
    ret

.data
.align 4
viewmodel_vtable:
    .zero 0x46c
    .long get_viewmodel_owner
observed_model:
    .long viewmodel_vtable, observer_target
watched_gun:
    .long observer_target
other_gun:
    .long other_player
unowned_gun:
    .long 0
observer_target:
    .byte 1
other_player:
    .byte 1
hltv_flag:
    .byte 0
draw_result:
    .byte 1

.section .note.GNU-stack,"",@progbits
