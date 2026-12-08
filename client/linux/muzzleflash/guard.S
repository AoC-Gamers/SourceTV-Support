// SPDX-License-Identifier: GPL-3.0-only
.intel_syntax noprefix
.text
.global muzzleflash_guard, muzzleflash_pc

muzzleflash_guard:
    call muzzleflash_pc
muzzleflash_pc:
    pop eax
    cmp BYTE PTR [eax + hltv_flag_from_pc], 0
    je .Lallow

    // The incoming frame is CTerrorGun::OnFireEvent(this, viewmodel, ...).
    mov eax, DWORD PTR [ebp + 12]
    test eax, eax
    jz .Ldeny

    // The stock draw check in HLTV requires in-eye mode and the same owner
    // as the camera's primary target.
    sub esp, 16
    mov DWORD PTR [esp], eax
    call should_draw_viewmodel
    test al, al
    jz .Ldeny_after_call

    mov eax, DWORD PTR [ebp + 8]
    mov DWORD PTR [esp], eax
    call get_weapon_owner
    test eax, eax
    jz .Ldeny_after_call
    mov DWORD PTR [esp + 12], eax

    mov eax, DWORD PTR [ebp + 12]
    mov ecx, DWORD PTR [eax]
    mov DWORD PTR [esp], eax
    call DWORD PTR [ecx + 0x46c]
    cmp eax, DWORD PTR [esp + 12]
    jne .Ldeny_after_call
    add esp, 16

.Lallow:
    // Replay the instruction displaced by the jump into this guard.
    mov DWORD PTR [esp], -1
    jmp continue_muzzleflash

.Ldeny_after_call:
    add esp, 16
.Ldeny:
    jmp finish_fire_event

.section .note.GNU-stack,"",@progbits
