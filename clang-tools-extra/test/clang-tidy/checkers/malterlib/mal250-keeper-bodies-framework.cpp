// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The framework's shapes of what a class keeps: into the entry a global key finds, given on beside a thread-local, and into
// static storage. W: reported, C: clean.
// p125: the 8 new rows of sweep 61 (3f22811b89a6): the keeper body rule reports stores that are not into static storage (R126: only those are reported on the first line). No header needed. C = no report expected.
#define KEEPS [[clang::annotate("malterlib-keeps-argument")]]
struct CVal { CVal(); CVal(CVal const &); CVal(CVal &&); CVal &operator = (CVal &&); CVal &operator = (CVal const &); ~CVal(); int *m_p; };
struct CProp { int m_i; };
struct CSys { CVal f_Defined() const; CProp const &f_Ext() const; CProp m_P; };
struct CEntry { CVal m_Value; CProp const *m_pProp; int m_n; };
struct CKey { int m_k; };
extern CKey const gc_Key;
struct CMap { CEntry &operator [] (CKey const &_k); template <typename tf_K> CEntry &f_At(tf_K &&_k); };
struct CEntity { CEntry m_E; CEntry &f_Entry(); CMap m_Map; };
struct CPtr { CEntity *f_Get() const; CEntity *m_p; };
struct CTls { CSys const *m_pS; int m_n; };
CTls &fg_Tls();
extern CSys const *g_pS;
struct CGen
{
	CGen(KEEPS CSys const &_S) : m_S(_S) {}
	void a1(CPtr const &_p) const { auto *p = _p.f_Get(); CVal V = m_S.f_Defined(); p->m_E.m_Value = static_cast<CVal &&>(V); } // C a VALUE that a method of the kept object returned, into the parameter's object (Ninja :207)
	void a2(CPtr const &_p) const { auto *p = _p.f_Get(); p->m_E.m_pProp = &m_S.f_Ext(); } // C (first line) a view of the kept object into the parameter's object (Ninja :209)
	void a3(CPtr const &_p) const { auto *p = _p.f_Get(); auto &E = p->f_Entry(); E.m_Value = m_S.f_Defined(); } // C as a1, through a named reference
	void a4(CEntity &_e) const { _e.m_E.m_pProp = &m_S.f_Ext(); } // C (first line) a parameter by changeable reference
	void a5() const { g_pS = &m_S; } // C? limit of the first push (R126): the address of a type of values only, silent as at the pushed head
	void a6() const { fg_Tls().m_pS = &m_S; } // C? limit of the first push (R126): the address of a type of values only, silent as at the pushed head
	void a7(CPtr const &_p) const { _p.f_Get()->m_E.m_n = 1; } // C nothing kept
	void a8(CPtr const &_p) const { auto *p = _p.f_Get(); CVal V = m_S.f_Defined(); { auto &E = p->m_Map[gc_Key]; E.m_Value = static_cast<CVal &&>(V); E.m_pProp = &m_S.f_Ext(); } } // C the entry found by a GLOBAL key (as Ninja :207, :209)
	void a9(CPtr const &_p) const { auto *p = _p.f_Get(); { auto &E = p->m_Map.f_At(gc_Key); E.m_pProp = &m_S.f_Ext(); } } // C the same with a template
	void a10(CPtr const &_p) const { auto *p = _p.f_Get(); CKey K{1}; { auto &E = p->m_Map[K]; E.m_pProp = &m_S.f_Ext(); } } // C the same with a local key
	CSys const &m_S;
};
extern CVal g_V;
struct CGen2 { CGen2(KEEPS CVal &_V) : m_r(_V) {} ~CGen2() { g_V = m_r; } void d1() { g_V = m_r; } CVal &m_r; }; // W twice: the content into a global (R126's own example)
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_r' can refer to what 'CGen2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: 'm_r' can refer to what 'CGen2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
extern CVal *g_pV;
struct CGen3 { CGen3(KEEPS CVal &_V) : m_r(_V) {} void d2() { g_pV = &m_r; } CVal &m_r; }; // W the address into a global
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_r' can refer to what 'CGen3' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
struct CGen4 { CGen4(KEEPS CVal const &_V) : m_r(_V) {} void d3() { g_pC = &m_r; } static CVal const *g_pC; CVal const &m_r; }; // W the address into a static member
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_r' can refer to what 'CGen4' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
struct CCtx { void f_Handle(CTls &_t, CVal &&_v); };
struct CFn { CFn(CFn &&); ~CFn(); CVal operator () (); void *m_p; };
struct CAwait
{
	CAwait(KEEPS CFn &&_f) : m_f(static_cast<CFn &&>(_f)) {}
	void b1() { CVal V = m_f(); m_pThis->f_Handle(fg_Tls(), static_cast<CVal &&>(V)); } // C (first line) given on beside a thread-local (Promise.hpp:1038)
	void b2() { m_pThis->f_Handle(fg_Tls(), CVal()); } // C an unrelated member that no constructor sets (the widening)
	CFn m_f; CCtx *m_pThis = nullptr;
};
// Why CGen::a5 and a6 are silent (they are W): the kept type, or the const method?
struct CSysP { CVal f_Defined() const; CProp const &f_Ext() const; CProp m_P; int *m_pI; };
extern CSysP const *g_pSP;
struct CGen5 { CGen5(KEEPS CSysP const &_S) : m_S(_S) {} void e1() { g_pSP = &m_S; } void e2() const { g_pSP = &m_S; } CSysP const &m_S; }; // W twice: the kept type has a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_S' can refer to what 'CGen5' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: 'm_S' can refer to what 'CGen5' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
struct CGen6 { CGen6(KEEPS CSys const &_S) : m_S(_S) {} void e3() { g_pS = &m_S; } CSys const &m_S; }; // C? limit of the first push (R126): the address of a type of values only, silent as at the pushed head
struct CGen7 { CGen7(KEEPS CSysP const &_S) : m_S(_S) {} void e4(CPtr const &_p) const { auto *p = _p.f_Get(); CVal V = m_S.f_Defined(); { auto &E = p->m_Map[gc_Key]; E.m_Value = static_cast<CVal &&>(V); E.m_pProp = &m_S.f_Ext(); } } CSysP const &m_S; }; // C a8 with that type
