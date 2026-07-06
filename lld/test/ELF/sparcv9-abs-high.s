# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld %t.o --defsym=sym64=0x123456789abcdef \
# RUN:   --defsym=sym44=0x123456789ab -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK-LABEL: <_start>:
# CHECK-NEXT:  sethi 0x48d1, %g1
# CHECK-NEXT:  or %g1, 0x167, %g1
# CHECK-NEXT:  sethi 0x226af3, %g2
# CHECK-NEXT:  sethi 0x48d15, %g3
# CHECK-NEXT:  or %g3, 0x278, %g3
# CHECK-NEXT:  or %g3, 0x9ab, %g3

.text
.globl _start
_start:
  sethi %hh(sym64), %g1
  or %g1, %hm(sym64), %g1
  sethi %lm(sym64), %g2
  sethi %h44(sym44), %g3
  or %g3, %m44(sym44), %g3
  or %g3, %l44(sym44), %g3
