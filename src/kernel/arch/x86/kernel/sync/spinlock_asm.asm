;
; File: spinlock_asm.asm
; File Created: 18 Sep 2026
; Author: BjornBEs
; -----
; Last Modified: 18 Sep 2026
; Modified By: BjornBEs
; -----
;



[bits 64]

;
; void spinlock_arch_acquire(spinlock_t *lock);
;
global spinlock_arch_acquire
spinlock_arch_acquire:
    pushfq
    pop rax
    cli
    mov eax, 1
    ; mov ebx, 1
.retry:
    ; Compare EAX with [rdi]. If equal, ZF is set and ebx is loaded into [rdi]. Else, clear ZF and load [rdi] into EAX.
    mov edx, 1
    xchg dword [rdi], edx
    test edx, edx
    jz .done
.spin:
    pause
    cmp dword [rdi], 0
    jnz .spin
    jmp .retry
.done:
    mov [rdi + 8], rax
    ret

;
; void spinlock_arch_release(spinlock_t *lock);
;
global spinlock_arch_release
spinlock_arch_release:
    mov rax, [rdi + 8]
    mov dword [rdi], 0
    push rax
    popfq
    ret

;
; bool spinlock_arch_is_locked(spinlock_t *lock);
;
global spinlock_arch_is_locked
spinlock_arch_is_locked:
    xor rax, rax
    ; mov ebx, 1
.retry:
    ; Compare EAX with [rdi]. If equal, ZF is set and ebx is loaded into [rdi]. Else, clear ZF and load [rdi] into EAX.
    mov eax, dword [rdi]
    test eax, eax
    jnz .done
    xor rax, rax
.done:
    ret