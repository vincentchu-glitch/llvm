# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o --defsym=abs8=0x7f --defsym=abs16=0x1234 -o %t
# RUN: llvm-objdump -s --section=.data %t | FileCheck %s

# CHECK:      Contents of section .data:
# CHECK-NEXT: {{[0-9a-f]+}} 7f123412 34

.data
  .byte abs8
  .half abs16
  .uahalf abs16
