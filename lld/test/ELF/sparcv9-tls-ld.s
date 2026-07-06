# REQUIRES: sparc
# RUN: llvm-mc -filetype=obj -triple=sparcv9 %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readelf -r %t.so | FileCheck %s

# CHECK: R_SPARC_TLS_DTPMOD64 0
# CHECK: R_SPARC_JMP_SLOT {{.*}} __tls_get_addr

.text
.globl _start
_start:
  sethi %tldo_hix22(a), %i1
  sethi %tldm_hi22(a), %i2
  add %i2, %tldm_lo10(a), %i2
  add %i0, %i2, %o0, %tldm_add(a)
  xor %i1, %tldo_lox10(a), %i0
  call __tls_get_addr, %tldm_call(a)
   nop
  add %o0, %i0, %o0, %tldo_add(a)

.section .tbss,"awT",@nobits
.globl a
.hidden a
a:
  .zero 8
