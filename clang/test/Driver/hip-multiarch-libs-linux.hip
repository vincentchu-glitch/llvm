// UNSUPPORTED: system-windows

// Test that Debian-style multiarch layouts, in which libamdhip64.so is
// installed under <rocm>/lib/<triple>/ rather than <rocm>/lib/, are
// detected by the driver and reflected in the linker command line.

// RUN: touch %t.o

// Build a fake ROCm tree that mimics a Debian multiarch layout:
// <rocm>/bin/.hipVersion signals a valid HIP install,
// <rocm>/lib/x86_64-linux-gnu/libamdhip64.so is the runtime the driver
// must find.
// RUN: rm -rf %t.rocm.multiarch
// RUN: mkdir -p %t.rocm.multiarch/bin
// RUN: mkdir -p %t.rocm.multiarch/lib/x86_64-linux-gnu
// RUN: cp %S/Inputs/rocm/bin/.hipVersion %t.rocm.multiarch/bin/.hipVersion
// RUN: touch %t.rocm.multiarch/lib/x86_64-linux-gnu/libamdhip64.so

// RUN: %clang -### --hip-link --target=x86_64-linux-gnu \
// RUN:   --rocm-path=%t.rocm.multiarch %t.o 2>&1 \
// RUN:   | FileCheck -check-prefixes=MULTIARCH %s

// MULTIARCH: "{{.*/lib/x86_64-linux-gnu/libamdhip64.so}}"
// MULTIARCH: "-L{{.*/lib/x86_64-linux-gnu}}"

// Sanity check: when libamdhip64.so is *not* under lib/<triple>/, the
// driver falls back to <rocm>/lib/ so non-Debian layouts are unchanged.
// RUN: %clang -### --hip-link --target=x86_64-linux-gnu \
// RUN:   --rocm-path=%S/Inputs/rocm %t.o 2>&1 \
// RUN:   | FileCheck -check-prefixes=FLAT %s

// FLAT: "{{.*/Inputs/rocm/lib/libamdhip64.so}}"
// FLAT-NOT: "{{.*/Inputs/rocm/lib/x86_64-linux-gnu/libamdhip64.so}}"
