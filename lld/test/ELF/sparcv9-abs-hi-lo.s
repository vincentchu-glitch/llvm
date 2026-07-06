# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o --defsym=sym=0x12345678 -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK-LABEL: <_start>:
# CHECK-NEXT:  sethi 0x48d15, %g1
# CHECK-NEXT:  or %g1, 0x278, %g1

.text
.globl _start
_start:
  sethi %hi(sym), %g1
  or %g1, %lo(sym), %g1
