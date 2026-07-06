# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK-LABEL: <_start>:
# CHECK:       ba,a
# CHECK:       brnz

.text
.globl _start
_start:
  ba,a target
  brnz %g1, target
  .xword target - .
target:
  nop
