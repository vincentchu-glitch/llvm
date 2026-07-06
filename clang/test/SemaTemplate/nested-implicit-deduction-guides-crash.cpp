// RUN: %clang_cc1 -std=c++20 -fsyntax-only -verify %s

template <typename, typename>
class C {
public:
    template <typename>
    class C2 { // expected-note {{candidate template ignored}} \
               // expected-note {{implicit deduction guide declared as}}
    public:
        C2(C &) {} // expected-note {{candidate template ignored}} \
                    // expected-note {{implicit deduction guide declared as}}
    };

    void f() {
        C2(*this); // expected-error {{no viable constructor or deduction guide}}
    }
};

int main() {
    C<int, int>().f(); // expected-note {{in instantiation of member function}}
    return 0;
}
