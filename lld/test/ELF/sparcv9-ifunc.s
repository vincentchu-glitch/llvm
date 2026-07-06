# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -r %t.so | FileCheck %s

# CHECK: R_SPARC_IRELATIVE

.text
.globl _start
_start:
  nop

.type ifunc,@gnu_indirect_function
.globl ifunc
.hidden ifunc
ifunc:
  retl
   nop

.data
.xword ifunc
