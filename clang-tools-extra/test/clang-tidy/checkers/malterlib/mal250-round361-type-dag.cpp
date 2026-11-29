// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, static-storage finding 3: holdsCallableAnywhere walks each type
// once; a class that holds another four times at each of 13 levels (10 s
// in 69332a8f6a53) finishes at once. Nothing is reported.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct S0 { int m_a; };
struct S1 { S0 m_a, m_b, m_c, m_d; };
struct S2 { S1 m_a, m_b, m_c, m_d; };
struct S3 { S2 m_a, m_b, m_c, m_d; };
struct S4 { S3 m_a, m_b, m_c, m_d; };
struct S5 { S4 m_a, m_b, m_c, m_d; };
struct S6 { S5 m_a, m_b, m_c, m_d; };
struct S7 { S6 m_a, m_b, m_c, m_d; };
struct S8 { S7 m_a, m_b, m_c, m_d; };
struct S9 { S8 m_a, m_b, m_c, m_d; };
struct S10 { S9 m_a, m_b, m_c, m_d; };
struct S11 { S10 m_a, m_b, m_c, m_d; };
struct S12 { S11 m_a, m_b, m_c, m_d; };
struct S13 { S12 m_a, m_b, m_c, m_d; };
struct IV { virtual void f_Visit(S13 const &_s) const; int m_X = 0; };
TCFuture<int> fg_Co(DMibStaticStorage IV const *_p) { co_await fg_Wait(); co_return _p->m_X; }
