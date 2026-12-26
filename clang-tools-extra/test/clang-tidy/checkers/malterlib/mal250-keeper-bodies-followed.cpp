// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a class is given to keep, put into its members in many ways: by the type of each member, not by the body that puts it. W: reported, C: clean.
#define KA [[clang::annotate("malterlib-keeps-argument")]]
void *operator new (decltype(sizeof(0)), void *_p) noexcept;
struct CV { CV(); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Set(CV const &_v); void f_To(CV &_v) const; void f_Run(); int *m_p; };
struct CVec { CV *begin(); CV *end(); CV &f_At(int _i); CV *m_p; };
inline CV g_V;
void fg_Set(CV *_p, CV const &_v);
CV &fg_Ref(CV &_v);
template <typename T> void fg_Into(T &_t, CV const &_v);
struct P01 { CV m_v; void s(KA CV const &_v) { auto &X = m_v; X = _v; } void o() { g_V = m_v; } }; // W through a name of the member
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_v' can refer to what 'P01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P02 { CV m_v; void s(KA CV const &_v) { CV *p = &m_v; *p = _v; } void o() { g_V = m_v; } }; // W through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_v' can refer to what 'P02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P03 { CV m_v; void s(KA CV const &_v) { CV *p = &m_v; p->f_Set(_v); } void o() { g_V = m_v; } }; // W by a function called through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_v' can refer to what 'P03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P04 { CV m_v; void s(KA CV const &_v) { CV *p = nullptr; p = &m_v; fg_Set(p, _v); } void o() { g_V = m_v; } }; // W a pointer given on
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_v' can refer to what 'P04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P05 { CV m_a[3]; void s(KA CV const &_v) { for (auto &E : m_a) E = _v; } void o() { g_V = m_a[0]; } }; // W each element
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_a' can refer to what 'P05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P06 { CVec m_a; void s(KA CV const &_v) { auto i = m_a.begin(); *i = _v; } void o() { g_V = m_a.f_At(0); } }; // W through an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'm_a' can refer to what 'P06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P07 { CV m_v; CV &f_Get() { return m_v; } void s(KA CV const &_v) { f_Get() = _v; } void o() { g_V = m_v; } }; // W through its own function
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_v' can refer to what 'P07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P08 { CV m_v; void s(KA CV const &_v) { new (&m_v) CV(_v); } void o() { g_V = m_v; } }; // W made in place
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_v' can refer to what 'P08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P09 { CV m_a, m_b; bool m_c; void s(KA CV const &_v) { (m_c ? m_a : m_b) = _v; } void o() { g_V = m_b; } }; // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_b' can refer to what 'P09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P10 { CV m_v; void s(KA CV const &_v) { fg_Ref(m_v) = _v; } void o() { g_V = m_v; } }; // W through what a call gives
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_v' can refer to what 'P10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P11 { CV m_v; void s(KA CV const &_v) { [&] { m_v = _v; }(); } void o() { g_V = m_v; } }; // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_v' can refer to what 'P11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P12 { CV m_v; void t(CV const &_v) { m_v = _v; } void s(KA CV const &_v) { (*this).t(_v); } void o() { g_V = m_v; } }; // W by another function of it
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_v' can refer to what 'P12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P13 { CV m_v; void s(KA CV const &_v) { fg_Into(*this, _v); } void o() { g_V = m_v; } }; // W the object given on
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_v' can refer to what 'P13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P14 { CV m_v; CV m_w; void s(KA CV const &_v) { m_v = _v; } void t() { m_w = m_v; } void o() { g_V = m_w; } }; // W from one member to another
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_w' can refer to what 'P14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P15 { CV m_v; void s(KA CV const &_v) { _v.f_To(m_v); } void o() { g_V = m_v; } }; // W put there by what is given
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_v' can refer to what 'P15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct N01 { CV m_v, m_w; void s(KA CV const &_v) { CV L = m_w; L = _v; m_v = L; } void o() { g_V = m_w; } }; // W known false, by the type: a copy of the other member is written
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_w' can refer to what 'N01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct N02 { CV m_v, m_w; void s(KA CV const &_v) { auto &X = m_v; X = _v; auto &Y = m_w; Y.f_Run(); } void o() { g_V = m_w; } }; // W known false, by the type: the other name
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_w' can refer to what 'N02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct N03 { CV m_v; CV *m_p; void s(KA CV const &_v) { CV *p = m_p; p = &m_v; *p = _v; } void o() { g_V = m_v; } }; // W a pointer set twice
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_v' can refer to what 'N03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct N04 { CV m_v, m_w; void s(KA CV const &_v) { m_v = _v; m_w.f_Run(); } void o() { g_V = m_w; } }; // W known false, by the type: only run beside it
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_w' can refer to what 'N04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
