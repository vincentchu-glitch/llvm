# REQUIRES: sparc
# RUN: llvm-mc --position-independent -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -SW %t.so | FileCheck %s

# CHECK: .plt PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} {{[0-9a-f]+}} 00 WAX 0 0 256

.text
.globl _start
_start:
  call foo
   nop
