.section .text.start
.globl _start
_start:
.option push
.option norelax
  la gp, __global_pointer$
.option pop
  la sp, __stack_top
  li t0, 0x6000          /* mstatus.FS = dirty: habilita la FPU */
  csrs mstatus, t0
  csrwi mcountinhibit, 0
  la t0, trap
  csrw mtvec, t0
  la t0, __bss_start
  la t1, __bss_end
1: bgeu t0, t1, 2f
  sw zero, 0(t0)
  addi t0, t0, 4
  j 1b
2: call qemu_main
3: j 3b
.align 4
trap:
  csrr a0, mcause
  csrr a1, mepc
  csrr a2, mtval
  call qemu_trap
4: j 4b

/* Semihosting: las tres instrucciones deben ir sin comprimir y en la misma página */
.section .text.semi, "ax"
.option push
.option norelax
.option norvc
.balign 16
.globl semi
semi:
  slli x0, x0, 0x1f
  ebreak
  srai x0, x0, 7
  ret
.option pop
