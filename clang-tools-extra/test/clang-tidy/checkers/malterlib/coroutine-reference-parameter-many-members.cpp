// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

#include "malterlib-concurrency.h"

// What the destructor of a local uses after a suspension is asked of every
// member of its class, however many there are.

TCFuture<int> fg_Work();
void fg_Consume(int _Value);
extern int g_Value;

#define DTen(d_Name) int d_Name##0 = 0; int d_Name##1 = 0; int d_Name##2 = 0; int d_Name##3 = 0; int d_Name##4 = 0; int d_Name##5 = 0; int d_Name##6 = 0; int d_Name##7 = 0; int d_Name##8 = 0; int d_Name##9 = 0;
#define DHundred DTen(m_a) DTen(m_b) DTen(m_c) DTen(m_d) DTen(m_e) DTen(m_f) DTen(m_g) DTen(m_h) DTen(m_i) DTen(m_j)
#define DEndsTen(d_N) TCEnds<d_N##0> m_t##d_N##0; TCEnds<d_N##1> m_t##d_N##1; TCEnds<d_N##2> m_t##d_N##2; TCEnds<d_N##3> m_t##d_N##3; TCEnds<d_N##4> m_t##d_N##4; TCEnds<d_N##5> m_t##d_N##5; TCEnds<d_N##6> m_t##d_N##6; TCEnds<d_N##7> m_t##d_N##7; TCEnds<d_N##8> m_t##d_N##8; TCEnds<d_N##9> m_t##d_N##9;

struct CReadScope {
  int *m_pValue;
  ~CReadScope() { fg_Consume(*m_pValue); }
};
struct CNoScope {
  int *m_pValue;
  ~CNoScope() { fg_Consume(g_Value); }
};
template <int t_Number> struct TCEnds {
  int m_Own = 0;
  ~TCEnds() { fg_Consume(m_Own); }
};

template <typename t_CMember> struct TCHolds {
  TCHolds(int *_pValue) { f_Init(_pValue); }
  void f_Init(int *_pValue) { m_Member.m_Scope.m_pValue = _pValue; }
  t_CMember m_Member;
};

struct CFew { CReadScope m_Scope; DTen(m_a) };
struct CMany { CReadScope m_Scope; DHundred };
struct CManyLast { DHundred CReadScope m_Scope; };
struct CManyEnds { CReadScope m_Scope; DEndsTen(1) DEndsTen(2) DEndsTen(3) DEndsTen(4) DEndsTen(5) DEndsTen(6) DEndsTen(7) };
struct CManyNone { CNoScope m_Scope; DHundred };
struct CManyInMany { CMany m_Inner; DHundred };

// CHECK-MESSAGES: :[[@LINE+1]]:27: warning: TCFuture coroutine 'fg_Few' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_Few(int *_pValue) {
  TCHolds<CFew> Held(_pValue);
  co_await fg_Work();
  co_return 0;
}
// CHECK-MESSAGES: :[[@LINE+1]]:28: warning: TCFuture coroutine 'fg_Many' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_Many(int *_pValue) {
  TCHolds<CMany> Held(_pValue);
  co_await fg_Work();
  co_return 0;
}
// CHECK-MESSAGES: :[[@LINE+1]]:32: warning: TCFuture coroutine 'fg_ManyLast' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_ManyLast(int *_pValue) {
  TCHolds<CManyLast> Held(_pValue);
  co_await fg_Work();
  co_return 0;
}
// CHECK-MESSAGES: :[[@LINE+1]]:32: warning: TCFuture coroutine 'fg_ManyEnds' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_ManyEnds(int *_pValue) {
  TCHolds<CManyEnds> Held(_pValue);
  co_await fg_Work();
  co_return 0;
}

CMany fg_Make(int *_pValue) {
  CMany Made{{_pValue}};
  return Made;
}
// CHECK-MESSAGES: :[[@LINE+1]]:28: warning: TCFuture coroutine 'fg_Made' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_Made(int *_pValue) {
  CMany Held = fg_Make(_pValue);
  co_await fg_Work();
  co_return 0;
}
CManyInMany fg_MakeInner(int *_pValue) {
  CManyInMany Made{{{_pValue}}};
  return Made;
}
// CHECK-MESSAGES: :[[@LINE+1]]:33: warning: TCFuture coroutine 'fg_MadeInner' uses '_pValue' after a suspension, but it takes it as 'int *'
TCFuture<int> fg_MadeInner(int *_pValue) {
  CManyInMany Held = fg_MakeInner(_pValue);
  co_await fg_Work();
  co_return 0;
}

// None of the destructors reads it, or nothing is suspended.
TCFuture<int> fg_ManyNone(int *_pValue) {
  TCHolds<CManyNone> Held(_pValue);
  co_await fg_Work();
  co_return 0;
}
TCFuture<int> fg_NoSuspension(int *_pValue) {
  TCHolds<CMany> Held(_pValue);
  co_return 0;
}
