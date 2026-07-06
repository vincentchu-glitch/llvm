// RUN: %clang_cc1 -triple x86_64-pc-windows-msvc -std=c++17 -fms-compatibility -fms-extensions -emit-llvm -o - %s | FileCheck %s

// Deeply nested template types containing local lambdas used to emit their
// full, recursively expanded name into the RTTI TypeDescriptor's name string,
// which grows exponentially with nesting depth. Like MSVC, over-long name
// strings are replaced by their md5 form, which keeps the emitted data
// bounded. Names under the limit keep the lambda's enclosing context, which
// is what distinguishes lambdas from different scopes.

namespace std {
class type_info {
public:
  const char *name() const;
};
}

using size_t = decltype(sizeof(0));

template <typename... Ts> struct pack {};

template <typename A, typename B> struct pair_like {
  using first = A;
  using second = B;
};

template <typename A, typename B, typename C, typename D> struct quad_like {
  using a = A;
  using b = B;
  using c = C;
  using d = D;
};

template <typename T> struct holder {
  T *value;
};

template <typename T> auto make_layer() {
  auto local_lambda = [](const T *, size_t) noexcept { return sizeof(T); };
  using L = decltype(local_lambda);
  using PairTL = pair_like<T, L>;
  using PairLT = pair_like<L, T>;
  using Quad = quad_like<PairTL, PairLT, holder<T>, holder<L>>;
  return pack<T, L, PairTL, PairLT, Quad, holder<Quad>>{};
}

struct seed {
  int value;
};

using t01 = decltype(make_layer<seed>());
using t02 = decltype(make_layer<t01>());
using t03 = decltype(make_layer<t02>());

extern "C" const std::type_info *repro_type_infos[] = {
    &typeid(t01),
    &typeid(t02),
    &typeid(t03),
};

extern "C" const char *repro_last_name() {
  return typeid(t03).name();
}

// t01's name string is under the limit and keeps the lambda's enclosing
// context in full.
// CHECK-DAG: global %rtti.TypeDescriptor{{[0-9]+}} { ptr @"??_7type_info@@6B@", ptr null, [{{[0-9]+}} x i8] c".?AU?$pack@Useed@@V<lambda_1>@?0???$make_layer@Useed@@@@YA?A?<auto>@@XZ@
// t02's and t03's name strings are over the limit and are emitted in their
// md5 form. The distinct hashes keep the two types distinguishable.
// CHECK-DAG: global %rtti.TypeDescriptor37 { ptr @"??_7type_info@@6B@", ptr null, [38 x i8] c".??@1824fd2653392aa825a0ee52ea402a6e@\00" }, comdat
// CHECK-DAG: global %rtti.TypeDescriptor37 { ptr @"??_7type_info@@6B@", ptr null, [38 x i8] c".??@aa208075c0310e8859a51d3c4e878501@\00" }, comdat

// Lambdas from different scopes share the unqualified name <lambda_1>; the
// enclosing context in the name string is what keeps their TypeDescriptors
// distinct.
inline auto f1() { auto l = [](int *) { return 1; }; return l; }
inline auto f2() { auto l = [](long *) { return 2.5; }; return l; }

extern "C" const std::type_info *lambda_type_infos[] = {
    &typeid(decltype(f1())),
    &typeid(decltype(f2())),
};

// CHECK-DAG: @"??_R0?AV<lambda_1>@?0??f1@@YA?A?<auto>@@XZ@@8" = linkonce_odr global
// CHECK-DAG: @"??_R0?AV<lambda_1>@?0??f2@@YA?A?<auto>@@XZ@@8" = linkonce_odr global
