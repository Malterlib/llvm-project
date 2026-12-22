// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A closure's parameter comes back by any way that isn't told to be none, and of a closure that isn't a part of the function always. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#define DMibRunsGivenFunctionInPlace [[clang::annotate("malterlib-runs-given-function-in-place")]]
#define KA [[clang::annotate("malterlib-keeps-argument")]]
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#define RP [[clang::annotate("malterlib-returns-part")]]
#define RH [[clang::annotate("malterlib-result-holds-copy-of-argument")]]
namespace std { template <typename T> struct R_ { using t = T; }; template <typename T> struct R_<T &> { using t = T; }; template <typename T> constexpr typename R_<T>::t &&move(T &&_v) noexcept { return static_cast<typename R_<T>::t &&>(_v); } }
namespace NMib::NStorage { template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(KC T *_p); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T *f_Get() const; T *operator -> () const; T &operator * () const; }; template <typename T> struct TCSharedPointer { T *m_p; TCSharedPointer(); TCSharedPointer(TCSharedPointer const &); TCSharedPointer(TCSharedPointer &&); TCSharedPointer &operator = (TCSharedPointer const &); TCSharedPointer &operator = (TCSharedPointer &&); ~TCSharedPointer(); T *f_Get() const; T *operator -> () const; T &operator * () const; }; }
template <typename T> struct TCVec { T *m_pD; int m_n; TCVec(); ~TCVec(); void f_Insert(KC T &&_v); void f_InsertC(KC T const &_v); T &operator [] (int _i); T const &operator [] (int _i) const; };
template <typename K, typename V> struct TCMp { V *m_pD; TCMp(); ~TCMp(); V &operator [] (K const &); V const &operator [] (K const &) const; V *f_FindEqual(K const &) const; };
struct CFn { void *m_p; template <typename F> CFn(KC F _f) { m_p = new F(_f); } CFn(); CFn(CFn const &); CFn(CFn &&); CFn &operator = (CFn const &); CFn &operator = (CFn &&); ~CFn(); void operator () () const; };
void fg_May(); bool fg_B(); int fg_Rd(int);
template <typename F> struct TCT { F m_f; TCT(KA F _f) : m_f(_f) { } TCT(TCT const &) = default; TCT(TCT &&) = default; ~TCT(); void f_Run() const { m_f(); } }; template <typename F> TCT<F> fg_T(RP F _f) { return TCT<F>(_f); }
struct CTh { void *m_p; CTh(); CTh(CTh &&); CTh &operator = (CTh &&); ~CTh(); static CTh fs_Start(KC CFn _f); CTh f_More(KC CFn _f); void f_Add(KC CFn _f); static CTh *fs_New(KC CFn _f); }; CTh fg_Start(KC CFn _f); CTh fg_StartH(RH CFn _f); NMib::NStorage::TCUniquePointer<CTh> fg_StartU(KC CFn _f); NMib::NStorage::TCSharedPointer<CTh> fg_StartS(KC CFn _f);
extern CTh g_T; extern CTh g_T2; extern CTh *g_pT; extern TCVec<CTh> g_Ts; extern NMib::NStorage::TCUniquePointer<CTh> g_uT; extern NMib::NStorage::TCSharedPointer<CTh> g_sT; extern CFn g_Fn; struct CKeepT { CTh m_t; void f_Put(KC CTh _t); void f_PutR(KC CTh &&_t); void f_PutC(KC CFn const &_f); void f_Ref(KA CTh &_t); CTh *m_p; }; extern CKeepT g_K; void fg_KeepT(KA CTh &_t); void fg_KeepV(KC CTh _t); struct CG2 { int m_i; ~CG2(); };
struct CPt { struct CGr *m_p = nullptr; CPt &operator = (KA CGr *_p); }; struct CGr { CPt m_pP; CGr *m_pR = nullptr; int m_i; }; struct CW { CGr m_a[4]; RP CGr &f_Get(int _i); CGr *m_pOut; int m_n; CGr m_g; }; extern CPt g_p; extern CGr *g_pR; extern CW *g_pW; extern CW **g_ppW; extern CW *const *g_ppC; extern void const *g_pv; extern char const *g_pc; extern int *g_pi; extern int const *g_pci; struct CHv { void const *m_p; char const *m_c; }; extern CHv g_H; struct CWr { CW *m_p; }; extern CWr *g_pWr; void fg_KpV(KA void const *_p); void fg_KpC(KA char const *_p); struct CStrV { char const *m_p; CStrV(KA char const *_p); }; extern CStrV g_Sv; using byte8 = unsigned char; extern byte8 const *g_pb; extern NMib::NStorage::TCUniquePointer<CW> g_uW;
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; } extern "C" void *memcpy(void *, void const *, __SIZE_TYPE__); struct CV1 { int *m_p; void f_Set(int *_p); void f_SetK(KA int *_p); }; struct CV2 { int *m_p; CV2(); CV2(int *_p); CV2 &operator = (int *_p); int *f_Get() const; }; struct CV3 { int *m_p; CV3(); CV3(KA int *_p); CV3 &operator = (KA int *_p); int *f_Get() const; }; void fg_Fill(int **_pp, int *_p); void fg_FillK(int **_pp, KA int *_p); int *fg_Id2(int *_p); extern int *g_pK; extern CV1 g_V1; int *fg_Un(); template <typename T> void fg_Sw(T &, T &); struct CB1 { int *m_p; }; struct CD1 : CB1 { CD1(int *_p) { m_p = _p; } };
struct CV4 { int const *m_p; void f_Set(int const *_p) { m_p = _p; } void f_SetN(int const *_p); }; void fg_FillC(int const **_pp, int const *_p); struct CV5 { int *m_p; void f_Set(int *_p) { m_p = _p; } }; struct CCh { CCh *m_pN; void f_Link(CCh *_p); CCh *f_Next(); }; struct CIn9 { int *m_p; }; int *fg_From(CIn9 const &); template <typename T> struct TCOp { T m_v; bool m_b; TCOp(); void f_Emplace(T const &_v); T &f_Get(); }; char *strcpy9(char *_d, char const *_s); extern "C" char *strchr(char const *, int); int *fg_Next(int *_p); void fg_Out2(int *&o_p, int *_p);
// CHECK-MESSAGES-ON: :[[@LINE-1]]:64: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void q01() { int *p = nullptr; int *r = nullptr; { int L = 0; fg_Fill(&r, &L); } p = r; fg_May(); (void)p; } // C|C direct twin of the out (known: right W)
void q02() { int *p = nullptr; CV1 v{}; { int L = 0; v.f_Set(&L); } p = v.m_p; fg_May(); (void)p; } // C|C direct twin of the function (known: right W)
void q03() { int *p = nullptr; int *r = nullptr; { int L = 0; int *q = &L; memcpy(&r, &q, sizeof r); } p = r; fg_May(); (void)p; } // C|C direct twin of memcpy (known: right W)
void q04() { int *p = nullptr; int *r = nullptr; { int L = 0; int *q = &L; fg_Sw(r, q); } p = r; fg_May(); (void)p; } // C|C direct twin of the swap (known: right W)
void q05() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV5 v; v.f_Set(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a function whose body keeps it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:119: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q06() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r; fg_Out2(r, _p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W an out by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:119: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q07() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = fg_Next(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a result by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q08() { int *p = nullptr; auto f = [&](int *_p) -> int * { TCOp<int *> o; o.f_Emplace(_p); return o.f_Get(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W an optional
// CHECK-MESSAGES-ON: :[[@LINE-1]]:135: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q09() { int *p = nullptr; auto f = [&](int *_p) -> int * { CIn9 i{_p}; return fg_From(i); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a request object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:116: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q10() { int *p = nullptr; auto f = [&](int *_p) -> int * { CIn9 i; i.m_p = _p; return fg_From(i); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a request object filled
// CHECK-MESSAGES-ON: :[[@LINE-1]]:124: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q11() { int *p = nullptr; auto f = [&](int *_p, int **_o) -> int * { *_o = _p; return *_o; }; int *o; { int L = 0; p = f(&L, &o); } fg_May(); (void)p; } // C|W by an out parameter
// CHECK-MESSAGES-ON: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but what refers to it is kept here in 'o', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:125: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q12() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r; asm("" : "=r"(r) : "0"(_p)); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W asm
// CHECK-MESSAGES-ON: :[[@LINE-1]]:132: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q13() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; __atomic_store(&r, &_p, 0); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W atomic
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q14() { int *p = nullptr; auto f = [&](int *_p) -> int * { struct S { int *q; void s(int *_x) { q = _x; } } s{}; s.s(_p); return s.q; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a local class whose body stores
// CHECK-MESSAGES-ON: :[[@LINE-1]]:160: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void q15() { int *p = nullptr; auto f = [&](int *_p) -> int * { union { int *a; unsigned long n; } u; u.a = _p; return reinterpret_cast<int *>(u.n); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a union
// CHECK-MESSAGES-ON: :[[@LINE-1]]:170: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void r01() { int const *p = nullptr; auto f = [&](int const *_p) -> int const * { CV4 v; v.f_Set(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W const, a function whose body is seen
// CHECK-MESSAGES-ON: :[[@LINE-1]]:137: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void r02() { int const *p = nullptr; auto f = [&](int const *_p) -> int const * { CV4 v; v.f_SetN(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W const, one that isn't
// CHECK-MESSAGES-ON: :[[@LINE-1]]:138: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void r03() { int const *p = nullptr; auto f = [&](int const *_p) -> int const * { int const *r; fg_FillC(&r, _p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W const, an out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:145: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void r04() { int const *p = nullptr; auto f = [&](int const *_p) -> int const * { int const *r; memcpy(&r, &_p, sizeof r); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W const, memcpy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:154: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> void fg_C1(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_May(); (void)p; } // C|W called by a template that is given it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s1() { fg_C1([](int *_p) { return _p; }); }
template <typename F> void fg_C2(F _f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_May(); (void)p; } // C|W by value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s2() { fg_C2([](int *_p) { return _p; }); }
template <typename F> void fg_C3(F const &_f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_May(); (void)p; } // C|C by const reference (known: right W)
void s3() { auto l = [](int *_p) { return _p; }; fg_C3(l); }
template <typename F> void fg_C4(DMibRunsGivenFunctionInPlace F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_May(); (void)p; } // C|W declared in place
// CHECK-MESSAGES-ON: :[[@LINE-1]]:108: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s4() { fg_C4([](int *_p) { return _p; }); }
inline auto g_f1 = [](int *_p) { return _p; };
void s5() { int *p = nullptr; { int L = 0; p = g_f1(&L); } fg_May(); (void)p; } // C|W a closure of the unit
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> struct CH1 { F m_f; void f() { int *p = nullptr; { int L = 0; p = m_f(&L); } fg_May(); (void)p; } }; // C|W a member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s6() { CH1 h{[](int *_p) { return _p; }}; h.f(); }
struct CSm { static constexpr auto ms_f = [](int *_p) { return _p; }; void f() { int *p = nullptr; { int L = 0; p = ms_f(&L); } fg_May(); (void)p; } }; // C|W a static member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s7() { int *p = nullptr; { int L = 0; p = [](int *_p) { return _p; }(&L); } fg_May(); (void)p; } // C|W at once
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void s8() { int *p = nullptr; static auto f = [](int *_p) { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a static local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:92: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> int *fg_C5(F &&_f) { int L = 0; return _f(&L); } // C|W returned
// CHECK-MESSAGES-ON: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void s9() { fg_C5([](int *_p) { return _p; }); }
