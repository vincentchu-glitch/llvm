// RUN: %clang -fsanitize=uninitialized-read %s -O0 -o %t
// RUN: %run %t 2>&1 | FileCheck %s
// RUN: %clang -fsanitize=undefined %s -O0 -o %t
// RUN: %run %t 2>&1 | FileCheck %s

// Positive: scalar local — should trigger
// CHECK: uninitialized-read.c:[[@LINE+1]]:{{.*}}: runtime error: read of uninitialized local variable x
int scalar_uninit() {
  int x;
  return x;
}

// Positive: pointer local — pointer is a scalar type in C, should trigger
// CHECK: uninitialized-read.c:[[@LINE+1]]:{{.*}}: runtime error: read of uninitialized local variable p
int *pointer_uninit() {
  int *p;
  return p;
}

// Negative: address taken — C 6.3.2.1p2 does not apply, must NOT trigger
int scalar_addr_taken() {
  int x;
  (void)&x;
  return x;
}

// Known limitation — struct member access goes through MemberExpr/AggExprEmitter,
// not ScalarExprEmitter::VisitDeclRefExpr. Not detected. Future work.
struct S {
  int x;
};
int struct_member() {
  struct S s;
  return s.x;
}

// Known limitation — array element access goes through ArraySubscriptExpr.
// Not detected. Future work.
int array_elem() {
  int arr[5];
  return arr[0];
}

// Known limitation — path sensitivity: x is assigned on some paths but not
// others. Whole-function existence check sees an assignment and does not fire.
// Future work.
int path_sensitive(int cond) {
  int x;
  if (cond)
    x = 5;
  return x;
}

int main() {
  scalar_uninit();
  pointer_uninit();
  scalar_addr_taken();
  struct_member();
  array_elem();
  path_sensitive(0);
  return 0;
}
// CHECK-NOT: runtime error: read of uninitialized local variable s
// CHECK-NOT: runtime error: read of uninitialized local variable arr
