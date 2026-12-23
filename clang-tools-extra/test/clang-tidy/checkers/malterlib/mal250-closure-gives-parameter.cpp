// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// What a closure's parameter is given comes back by the call unless its body puts it nowhere that is given back (3.3.4). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
struct CPrr { int *a; int *b; };
void e01() { int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; } // C|C the other
void e02() { int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e03() { int *p = nullptr; int *r = nullptr; auto f = [&](int *_p) -> int * { auto i = [&](int *_q) { r = _q; }; i(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W stored by an inner closure's parameter
// CHECK-MESSAGES-ON: :[[@LINE-1]]:111: warning: 'L' ends with its scope, but what refers to it is kept here in 'r', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:155: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e04() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; auto i = [&](int *_q) { r = _q; }; i(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W the same, a local of the closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:155: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e05() { int *p = nullptr; int *r = nullptr; auto s = [&](int *_q) { r = _q; }; auto f = [&](int *_p) -> int * { s(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W stored by a closure beside it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but what refers to it is kept here in 'r', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:155: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e06() { int *p = nullptr; auto i = [&](int *_q) { return _q; }; auto f = [&](int *_p) -> int * { return i(_p); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W given back by one beside it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:137: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e07() { int *p = nullptr; auto f = [&](int *_p) -> int * { auto i = [&] { return _p; }; return i(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an inner closure that captures
// CHECK-MESSAGES-ON: :[[@LINE-1]]:126: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e08() { int *p = nullptr; auto f = [&](int *_p) -> int * { auto i = [q = _p] { return q; }; return i(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an init capture
// CHECK-MESSAGES-ON: :[[@LINE-1]]:130: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e09() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r; int **pp = &r; *pp = _p; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a pointer to a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:128: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e10() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r; int *&s = r; s = _p; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a name of a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:124: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e11() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = fg_B() ? _p : nullptr; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W one of two
// CHECK-MESSAGES-ON: :[[@LINE-1]]:127: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e12() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; if (fg_B()) r = _p; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W assigned
// CHECK-MESSAGES-ON: :[[@LINE-1]]:133: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e13() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *a[2] = {}; a[1] = _p; return a[1]; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an array
// CHECK-MESSAGES-ON: :[[@LINE-1]]:125: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e14() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *a[2] = {_p}; int **q = a; return *q; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an array, a pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:127: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e15() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV1 v{}; v.m_p = _p; return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:120: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e16() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV1 v{_p}; return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an aggregate
// CHECK-MESSAGES-ON: :[[@LINE-1]]:110: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e17() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV1 v; v.f_SetK(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a declared keeper
// CHECK-MESSAGES-ON: :[[@LINE-1]]:120: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e18() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV1 v; v.f_Set(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an undeclared one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:119: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e19() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV2 v(_p); return v.f_Get(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a constructor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:83: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:114: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e20() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV2 v; v = _p; return v.f_Get(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an undeclared assignment
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:87: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e21() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV3 v; v = _p; return v.f_Get(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a declared assignment
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:87: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e22() { int *p = nullptr; auto f = [&](int *_p) -> int * { CV2 v; v = CV2(_p); return v.f_Get(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W assigned an object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:85: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:92: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:123: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e23() { int *p = nullptr; auto f = [&](int *_p) -> int * { CB1 v{}; v = CD1(_p); return v.m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W assigned a derived one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:121: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e24() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; fg_Fill(&r, _p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an undeclared out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:130: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e25() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; fg_FillK(&r, _p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a declared out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e26() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; memcpy(&r, &_p, sizeof r); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by memcpy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:140: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e27() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; fg_Sw(r, _p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an undeclared swap
// CHECK-MESSAGES-ON: :[[@LINE-1]]:127: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e28() { int *p = nullptr; auto f = [&](int *_p) -> int * { alignas(8) char b[8]; new (b) (int *)(_p); return *reinterpret_cast<int **>(b); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by placement new
// CHECK-MESSAGES-ON: :[[@LINE-1]]:165: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e29() { int *p = nullptr; auto f = [&](int *_p) -> int * { auto *v = new CV1{_p}; return v->m_p; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by the heap
// CHECK-MESSAGES-ON: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e30() { int *p = nullptr; auto f = [&](int *_p) -> int * { try { throw _p; } catch (int *q) { return q; } return nullptr; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by an exception
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e31() { int *p = nullptr; auto f = [&](int *_p) -> int * { g_pK = _p; return g_pK; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e32() { int *p = nullptr; auto f = [&](int *_p) -> int * { g_pK = _p; return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W stored, an untold result
// CHECK-MESSAGES-ON: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e33() { int *p = nullptr; auto f = [&](int *_p) -> int * { static int *s; s = _p; return s; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e34() { int *p = nullptr; auto f = [&](int *_p) -> int * { return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|C not named
void e35() { int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Id2(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W given beside (known: right C)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:113: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e36() { int *p = nullptr; auto f = [&](int *_p) -> int * { auto [a, b] = CPrr{_p, nullptr}; return a; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a binding
// CHECK-MESSAGES-ON: :[[@LINE-1]]:128: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e37() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *aa[] = {_p}; for (int *q : aa) return q; return nullptr; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a range
// CHECK-MESSAGES-ON: :[[@LINE-1]]:147: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e38() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r; for (r = _p; fg_B(); ++r) ; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W by a loop
// CHECK-MESSAGES-ON: :[[@LINE-1]]:131: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e39() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; r += 0; r = r ? r : _p; return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W through itself
// CHECK-MESSAGES-ON: :[[@LINE-1]]:137: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e40() { int *p = nullptr; auto f = [&](int *_p) -> int * { if (int *r = _p) return r; return nullptr; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a condition's
// CHECK-MESSAGES-ON: :[[@LINE-1]]:128: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e41() { int *p = nullptr; auto f = [&](auto... _ps) -> int * { return (_ps, ...); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a pack
// CHECK-MESSAGES-ON: :[[@LINE-1]]:108: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e42() { int *p = nullptr; auto f = [&](auto... _ps) -> int * { int *a[] = {_ps...}; return a[1]; }; { int L = 0; p = f((int *)nullptr, &L); } fg_May(); (void)p; } // C|W a pack, the second
// CHECK-MESSAGES-ON: :[[@LINE-1]]:123: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e43() { int *p = nullptr; auto f = [](this auto _s, int *_p, int *_q) -> int * { return _p; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; } // C|W an explicit object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e44() { int *p = nullptr; auto f = [](this auto _s, int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; } // C|W an explicit object, the other (known: right C)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e45() { int *p = nullptr; auto f = [](this auto _s, int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(nullptr, &L); } fg_May(); (void)p; } // C|W an explicit object, the second
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e46() { int *p = nullptr; auto f = [](int *_p, int *_q) -> int * { return _p; }; int *(*pf)(int *, int *) = f; { int L = 0; p = pf(&L, nullptr); } fg_May(); (void)p; } // C|C by a function pointer (known: right W)
void e47() { int *p = nullptr; auto f = [](int *_p, int *_q) -> int * { return _q; }; int *(*pf)(int *, int *) = f; { int L = 0; p = pf(&L, nullptr); } fg_May(); (void)p; } // C|C by a function pointer, not known (known: right W)
void e48() { int *p = nullptr; auto f = [&](int *_p) { return CV1{_p}; }; CV1 v; { int L = 0; v = f(&L); } fg_May(); (void)v; fg_May(); (void)p; } // C|W a class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:99: warning: 'L' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scope enclosing 'L'{{.*}}
void e49() { int *p = nullptr; auto f = [&](int *_p) { CV1 r; r.m_p = _p; return r; }; CV1 v; { int L = 0; v = f(&L); } fg_May(); (void)v; fg_May(); (void)p; } // C|W a class by its member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:112: warning: 'L' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scope enclosing 'L'{{.*}}
void e50() { int *p = nullptr; auto f = [&](CV1 &_v, int *_p) -> CV1 & { _v.m_p = _p; return _v; }; CV1 v; { int L = 0; p = f(v, &L).m_p; } fg_May(); (void)p; } // C|W into the other, given back
// CHECK-MESSAGES-ON: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:125: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e51() { int *p = nullptr; auto f = [&](CV1 _v) -> int * { return _v.m_p; }; { int L = 0; p = f(CV1{&L}); } fg_May(); (void)p; } // C|W a class given
// CHECK-MESSAGES-ON: :[[@LINE-1]]:99: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e52() { int *p = nullptr; auto f = [&](CV1 const &_v) -> int * { auto c = _v; return c.m_p; }; { int L = 0; p = f(CV1{&L}); } fg_May(); (void)p; } // C|W a class copied
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e53() { int *p = nullptr; auto f = [&](int *_p) -> int * { struct S { int *m_q; int *f() { return m_q; } } s{_p}; return s.f(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a local class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:120: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:127: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:154: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e54() { int *p = nullptr; auto f = [&](int *_p) -> int * { return ({ int *t = _p; t; }); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a statement expression
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e55() { int *p = nullptr; auto f = [&](int *_p) -> int * { decltype(auto) r = (_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W a name
// CHECK-MESSAGES-ON: :[[@LINE-1]]:120: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e56() { int *p = nullptr; auto f = [&](unsigned long _n) -> int * { return reinterpret_cast<int *>(_n); }; { int L = 0; p = f(reinterpret_cast<unsigned long>(&L)); } fg_May(); (void)p; } // C|W a number
// CHECK-MESSAGES-ON: :[[@LINE-1]]:130: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e57() { int *p = nullptr; auto f = [&](int *_p) -> int * { auto n = reinterpret_cast<unsigned long>(_p); return reinterpret_cast<int *>(n); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W through a number
// CHECK-MESSAGES-ON: :[[@LINE-1]]:166: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e58() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; auto i = [&] { r = _p; }; i(); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W stored by an inner closure that captures
// CHECK-MESSAGES-ON: :[[@LINE-1]]:144: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e59() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; auto i = [&r](int *_q) { r = _q; return 0; }; (void)i(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W stored by an inner parameter, by a capture
// CHECK-MESSAGES-ON: :[[@LINE-1]]:172: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e60() { int *p = nullptr; auto f = [&](int *_p) -> int * { int *r = nullptr; [&](auto _q) { r = _q; }(_p); return r; }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C|W inner, generic, at once
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> void fg_Call(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L, nullptr); } fg_May(); (void)p; } // C|W a closure of another function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e90() { fg_Call([](int *_p, int *_q) { return _q; }); } // C|C
template <typename F> void fg_Call2(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L, nullptr); } fg_May(); (void)p; } // C|W a closure of another function that gives it back
// CHECK-MESSAGES-ON: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e91() { fg_Call2([](int *_p, int *_q) { return _p; }); } // C|C
inline auto g_fO = [](int *_p, int *_q) { return _q; };
void e92() { int *p = nullptr; { int L = 0; p = g_fO(&L, nullptr); } fg_May(); (void)p; } // C|W a closure of the unit
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e93(int *(*_f)(int *, int *)) { int *p = nullptr; { int L = 0; p = _f(&L, nullptr); } fg_May(); (void)p; } // C|C a function pointer given (known: right W)
struct CF9 { int *operator () (int *_p, int *_q) const; }; void e94(CF9 const &_f) { int *p = nullptr; { int L = 0; p = _f(&L, nullptr); } fg_May(); (void)p; } // C|W a functor given
// CHECK-MESSAGES-ON: :[[@LINE-1]]:121: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> struct CH9 { F m_f; void f() { int *p = nullptr; { int L = 0; p = m_f(&L, nullptr); } fg_May(); (void)p; } }; // C|W held by a class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void e95() { CH9 h{[](int *_p, int *_q) { return _q; }}; h.f(); } // C|C
