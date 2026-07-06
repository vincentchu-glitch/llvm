# REQUIRES: sparc
# RUN: llvm-mc --position-independent -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -r %t.so | FileCheck %s

# CHECK: R_SPARC_GLOB_DAT {{.*}} value

.text
.globl _start
_start:
  ldx [%i0 + value], %i0
