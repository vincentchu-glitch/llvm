# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-objdump -d --no-show-raw-insn %t.so | FileCheck %s
# RUN: llvm-readelf -r %t.so | FileCheck --check-prefix=REL %s

# CHECK-LABEL: <extern_ref>:
# CHECK:       ldx [%l7+%l1], %l2

# REL: R_SPARC_GLOB_DAT {{.*}} extern

.text
.globl extern_ref
.type extern_ref,@function
extern_ref:
  sethi %gdop_hix22(extern), %l1
  or %l1, %gdop_lox10(extern), %l1
  ldx [%l7 + %l1], %l2, %gdop(extern)
  retl
   nop
