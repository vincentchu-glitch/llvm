# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o --defsym=small=0x123 -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK-LABEL: <_start>:
# CHECK-NEXT:  mov 0x123, %g1

.text
.globl _start
_start:
  or %g0, small, %g1
