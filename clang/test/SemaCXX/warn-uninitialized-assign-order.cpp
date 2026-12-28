// RUN: %clang_cc1 -fsyntax-only -std=c++17 -Wuninitialized -Wno-unused-value -verify %s

// The right operand of an assignment, simple or compound, is sequenced before
// the left one.

void simple_right_initializes(int *p) {
  int i;
  p[i] = (i = 1);
}

void simple_left_initializes(int *p) {
  int i;            // expected-note {{initialize the variable 'i' to silence this warning}}
  p[(i = 1)] = i;   // expected-warning {{variable 'i' is uninitialized when used here}}
}

void compound_right_initializes(int *p) {
  int i;
  p[i] += (i = 1);
}

void compound_left_initializes(int *p) {
  int i;            // expected-note {{initialize the variable 'i' to silence this warning}}
  p[(i = 1)] += i;  // expected-warning {{variable 'i' is uninitialized when used here}}
}

void compound_right_initializes_on_each_branch(int *p, bool b) {
  int i;
  p[i] |= b ? (i = 1) : (i = 2);
}

// The left operand ends in a block of its own and the right one adds nothing:
// the assignment must stay reachable from the condition.

void simple_left_has_loop(bool c, bool b, int *p) {
  int i;            // expected-note {{initialize the variable 'i' to silence this warning}}
  c ? (*({ while (b) { p[i] = 0; } p; }) = 1) : 2; // expected-warning {{variable 'i' is uninitialized when used here}}
}

void compound_left_has_loop(bool c, bool b, int *p) {
  int i;            // expected-note {{initialize the variable 'i' to silence this warning}}
  c ? (*({ while (b) { p[i] = 0; } p; }) += 1) : 2; // expected-warning {{variable 'i' is uninitialized when used here}}
}
