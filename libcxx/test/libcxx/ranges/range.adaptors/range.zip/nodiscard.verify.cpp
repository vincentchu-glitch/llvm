//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++23

// <ranges>

// Check that functions are marked [[nodiscard]]

#include <ranges>
#include <vector>
#include <utility>

#include "test_macros.h"
#include "test_iterators.h"

void test() {
  int arr[]{94, 82, 49};
  std::vector<int> range;

  std::ranges::zip_view view{range, arr};

  // [range.zip.view]
  {
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    view.begin();
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::as_const(view).begin();

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    view.end();
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::as_const(view).end();

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    view.size();
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::as_const(view).size();
  }

  // [range.zip.iterator]

  {
    auto it = view.begin();

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    *std::as_const(it);

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::as_const(it)[0];

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    it + 1;
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    1 + it;

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    it - 1;
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    it - it;

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    iter_move(it);
  }

  // [range.zip.sentinel]

  {
    auto it = view.begin();
    auto st = view.end();

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::as_const(it) - st;
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    st - std::as_const(it);
  }

  // [range.zip.overview]

  {
    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::views::zip();

    // expected-warning@+1 {{ignoring return value of function declared with 'nodiscard' attribute}}
    std::views::zip(arr, arr);
  }
}
