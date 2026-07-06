# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o --defsym=neg1=0xffffffffffffffff -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK-LABEL: <_start>:
# CHECK-NEXT:  sethi 0x0, %g2
# CHECK-NEXT:  xor %g2, -0x1, %g2

.text
.globl _start
_start:
  sethi %hix(neg1), %g2
  xor %g2, %lox(neg1), %g2
