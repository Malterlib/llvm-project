// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// Each way to name an object that is declared to keep its entries, inside, by `this` in a function that declares it, and outside, by a parameter (R363 (a)): a call by it of a function that declares nothing, and inside also of one that is declared to keep the entries. Both are followed by the same code. Where the object only goes out of sight (a constructor, a function, a static variable) it is reported from outside alone. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KEEPS DMibKeepsEntries
struct CE { int m_V; }; using CM = TCMap<int, CE>; bool fg_B(); struct CW;
namespace std { template <typename T> T *addressof(T &_v) noexcept; template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); } template <typename T> constexpr T &&forward(typename remove_reference<T>::type &_v) noexcept { return static_cast<T &&>(_v); } }
namespace NMib { template <typename T> T &&fg_MoveX(T &_v); }
struct CTemp { CW *p; CTemp(CW *_p) : p(_p) { } }; struct CTmp { CW *p; }; struct CRef { CW &r; }; struct CHold { CW &r; CHold(CW &_r) : r(_r) { } CW *operator -> () { return &r; } };
inline CW &fg_Id(CW &_r) { return _r; } CW &fg_IdD(CW &_r); CW &fg_IdP(DMibReturnsPart() CW &_r); inline CW *fg_PtS(CW *_p) { return _p; } CW *fg_PtD(CW *_p); CW *fg_Two(int, CW *_p, int); CW const &fg_IdC(CW &_r); template <typename T> T &fg_IdT(T &_r) { return _r; } template <typename F> void fg_RunIn(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } CW fg_Copy(CW &_r); void fg_X(CW &_r); struct CS1 { static CW &fs_Id(CW &_r); CW &f_Id(CW &_r); }; extern CS1 g_S; CM &fg_Base(CW &_r); int fg_N(CW &_r); extern CW g_W;
struct CW : CM { int m_n; void f_T(); KEEPS void f_K(); int f_C() const; CW &f_Me(); CW *f_MeP(); CW *f_CpD() const; DMibReturnsPart() KEEPS CW &f_MeR(); CW f_Val(); CW const &f_MeC() const; DMibGivesEntry CW *f_En(); KEEPS CW *f_Of(CW *_p); ~CW(); CW(); CW(CW const &); CW &operator = (CW const &);
	KEEPS void i_plain_u() { this->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_plain_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_plain_k() { this->f_K(); } // C
	KEEPS void i_deref_u() { (*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_deref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_deref_k() { (*this).f_K(); } // C
	KEEPS void i_paren_u() { (((this)))->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_paren_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_paren_k() { (((this)))->f_K(); } // C
	KEEPS void i_cond_u() { (fg_B() ? this : this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_cond_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_cond_k() { (fg_B() ? this : this)->f_K(); } // C
	KEEPS void i_condref_u() { (fg_B() ? *this : *this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_condref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_condref_k() { (fg_B() ? *this : *this).f_K(); } // C
	KEEPS void i_condother_u() { CW w; (fg_B() ? &w : this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'i_condother_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_condother_k() { CW w; (fg_B() ? &w : this)->f_K(); } // C
	KEEPS void i_comma_u() { (0, this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_comma_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_comma_k() { (0, this)->f_K(); } // C
	KEEPS void i_commaref_u() { (0, *this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'i_commaref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_commaref_k() { (0, *this).f_K(); } // C
	KEEPS void i_addr_u() { (&*this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_addr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_addr_k() { (&*this)->f_K(); } // C
	KEEPS void i_derefaddr_u() { (*&*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'i_derefaddr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_derefaddr_k() { (*&*this).f_K(); } // C
	KEEPS void i_cast_u() { static_cast<CW *>(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_cast_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_cast_k() { static_cast<CW *>(this)->f_K(); } // C
	KEEPS void i_castref_u() { static_cast<CW &>(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_castref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_castref_k() { static_cast<CW &>(*this).f_K(); } // C
	KEEPS void i_castx_u() { static_cast<CW &&>(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_castx_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_castx_k() { static_cast<CW &&>(*this).f_K(); } // C
	KEEPS void i_ccast_u() { ((CW *)this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_ccast_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_ccast_k() { ((CW *)this)->f_K(); } // C
	KEEPS void i_basecast_u() { static_cast<CM *>(this)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'i_basecast_u' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of th{{.*}}
	KEEPS void i_basecast_k() { static_cast<CM *>(this)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'i_basecast_k' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of th{{.*}}
	KEEPS void i_reint_u() { reinterpret_cast<CW *>(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_reint_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_reint_k() { reinterpret_cast<CW *>(this)->f_K(); } // C
	KEEPS void i_constc_u() { const_cast<CW *>(static_cast<CW const *>(this))->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_constc_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_constc_k() { const_cast<CW *>(static_cast<CW const *>(this))->f_K(); } // C
	KEEPS void i_move_u() { std::move(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_move_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_move_k() { std::move(*this).f_K(); } // C
	KEEPS void i_forward_u() { std::forward<CW &>(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_forward_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_forward_k() { std::forward<CW &>(*this).f_K(); } // C
	KEEPS void i_launder_u() { __builtin_launder(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_launder_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_launder_k() { __builtin_launder(this)->f_K(); } // C
	KEEPS void i_addrof_u() { std::addressof(*this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_addrof_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_addrof_k() { std::addressof(*this)->f_K(); } // C
	KEEPS void i_baddrof_u() { __builtin_addressof(*this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_baddrof_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_baddrof_k() { __builtin_addressof(*this)->f_K(); } // C
	KEEPS void i_local_u() { CW *p = this; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'i_local_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_local_k() { CW *p = this; p->f_K(); } // C
	KEEPS void i_localparen_u() { CW *p(this); p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'i_localparen_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it her{{.*}}
	KEEPS void i_localparen_k() { CW *p(this); p->f_K(); } // C
	KEEPS void i_localbrace_u() { CW *p{this}; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'i_localbrace_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it her{{.*}}
	KEEPS void i_localbrace_k() { CW *p{this}; p->f_K(); } // C
	KEEPS void i_auto_u() { auto p = this; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'i_auto_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_auto_k() { auto p = this; p->f_K(); } // C
	KEEPS void i_autobrace_u() { auto p{this}; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'i_autobrace_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_autobrace_k() { auto p{this}; p->f_K(); } // C
	KEEPS void i_ref_u() { CW &r = *this; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'i_ref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_ref_k() { CW &r = *this; r.f_K(); } // C
	KEEPS void i_refbrace_u() { CW &r{*this}; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_refbrace_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_refbrace_k() { CW &r{*this}; r.f_K(); } // C
	KEEPS void i_autoref_u() { auto &r = *this; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'i_autoref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_autoref_k() { auto &r = *this; r.f_K(); } // C
	KEEPS void i_autorr_u() { auto &&r = *this; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'i_autorr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_autorr_k() { auto &&r = *this; r.f_K(); } // C
	KEEPS void i_constref_u() { CW const &c = *this; const_cast<CW &>(c).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'i_constref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_constref_k() { CW const &c = *this; const_cast<CW &>(c).f_K(); } // C
	KEEPS void i_baseref_u() { CM &r = *this; r.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_baseref_u' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the{{.*}}
	KEEPS void i_baseref_k() { CM &r = *this; r.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_baseref_k' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the{{.*}}
	KEEPS void i_later_u() { CW *p; p = this; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_later_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_later_k() { CW *p; p = this; p->f_K(); } // C
	KEEPS void i_assignval_u() { CW *p; (p = this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'i_assignval_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_assignval_k() { CW *p; (p = this)->f_K(); } // C
	KEEPS void i_second_u() { CW *p; CW *q = (p = this); q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'i_second_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_second_k() { CW *p; CW *q = (p = this); q->f_K(); } // C
	KEEPS void i_chain_u() { auto a = this; auto b = a; auto c = b; c->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'i_chain_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_chain_k() { auto a = this; auto b = a; auto c = b; c->f_K(); } // C
	KEEPS void i_refptr_u() { CW *p = this; auto &q = p; q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'i_refptr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_refptr_k() { CW *p = this; auto &q = p; q->f_K(); } // C
	KEEPS void i_ptrptr_u() { CW *p = this; CW **pp = &p; (*pp)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'i_ptrptr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_ptrptr_k() { CW *p = this; CW **pp = &p; (*pp)->f_K(); } // C
	KEEPS void i_repoint_u() { CW w; CW *p = this; p = &w; p->f_T(); } // C
	KEEPS void i_repoint_k() { CW w; CW *p = this; p = &w; p->f_K(); } // C
	KEEPS void i_repointto_u() { CW w; CW *p = &w; p = this; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'i_repointto_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_repointto_k() { CW w; CW *p = &w; p = this; p->f_K(); } // C
	KEEPS void i_maybe_u() { CW w; CW *p = &w; if (fg_B()) p = this; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'i_maybe_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_maybe_k() { CW w; CW *p = &w; if (fg_B()) p = this; p->f_K(); } // C
	KEEPS void i_refcond_u() { CW w; auto &r = fg_B() ? w : *this; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'i_refcond_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_refcond_k() { CW w; auto &r = fg_B() ? w : *this; r.f_K(); } // C
	KEEPS void i_loop_u() { for (CW *p = this; fg_B(); ) p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'i_loop_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_loop_k() { for (CW *p = this; fg_B(); ) p->f_K(); } // C
	KEEPS void i_static_u() { static CW *p = this; p->f_T(); } // C row: kept
	KEEPS void i_static_k() { static CW *p = this; p->f_K(); } // C
	KEEPS void i_agg_u() { struct { CW *p; } s{this}; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'i_agg_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_agg_k() { struct { CW *p; } s{this}; s.p->f_K(); } // C
	KEEPS void i_aggref_u() { struct { CW &r; } s{*this}; s.r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'i_aggref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_aggref_k() { struct { CW &r; } s{*this}; s.r.f_K(); } // C
	KEEPS void i_aggcopy_u() { CTmp s = CTmp{this}; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'i_aggcopy_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_aggcopy_k() { CTmp s = CTmp{this}; s.p->f_K(); } // C
	KEEPS void i_aggtemp_u() { CTmp{this}.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_aggtemp_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_aggtemp_k() { CTmp{this}.p->f_K(); } // C
	KEEPS void i_aggreftemp_u() { CRef{*this}.r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'i_aggreftemp_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it her{{.*}}
	KEEPS void i_aggreftemp_k() { CRef{*this}.r.f_K(); } // C
	KEEPS void i_ctor_u() { CTemp(this).p->f_T(); } // C row: given to a constructor
	KEEPS void i_ctor_k() { CTemp(this).p->f_K(); } // C
	KEEPS void i_hold_u() { CHold(*this)->f_T(); } // C row: given to a constructor
	KEEPS void i_hold_k() { CHold(*this)->f_K(); } // C
	KEEPS void i_bind_u() { CTmp s{this}; auto [q] = s; q->f_T(); } // C row: a copy of what holds it
	KEEPS void i_bind_k() { CTmp s{this}; auto [q] = s; q->f_K(); } // C
	KEEPS void i_arr_u() { CW *a[1] = {this}; a[0]->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_arr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_arr_k() { CW *a[1] = {this}; a[0]->f_K(); } // C
	KEEPS void i_arrvar_u() { CW *a[2]; a[1] = this; a[1]->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'i_arrvar_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_arrvar_k() { CW *a[2]; a[1] = this; a[1]->f_K(); } // C
	KEEPS void i_member_u() { CTmp s; s.p = this; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'i_member_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_member_k() { CTmp s; s.p = this; s.p->f_K(); } // C
	KEEPS void i_id_u() { fg_Id(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'i_id_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn't{{.*}}
	KEEPS void i_id_k() { fg_Id(*this).f_K(); } // C
	KEEPS void i_idd_u() { fg_IdD(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_idd_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_idd_k() { fg_IdD(*this).f_K(); } // C
	KEEPS void i_idp_u() { fg_IdP(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_idp_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_idp_k() { fg_IdP(*this).f_K(); } // C
	KEEPS void i_idt_u() { fg_IdT(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_idt_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_idt_k() { fg_IdT(*this).f_K(); } // C
	KEEPS void i_pts_u() { fg_PtS(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_pts_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_pts_k() { fg_PtS(this)->f_K(); } // C
	KEEPS void i_ptd_u() { fg_PtD(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_ptd_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_ptd_k() { fg_PtD(this)->f_K(); } // C
	KEEPS void i_two_u() { fg_Two(1, this, 2)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'i_two_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_two_k() { fg_Two(1, this, 2)->f_K(); } // C
	KEEPS void i_idc_u() { fg_IdC(*this).f_C(); } // C row: given to a function
	KEEPS void i_idc_k() { fg_IdC(*this).f_C(); } // C
	KEEPS void i_base_u() { fg_Base(*this).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_base_u' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the tw{{.*}}
	KEEPS void i_base_k() { fg_Base(*this).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_base_k' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the tw{{.*}}
	KEEPS void i_statm_u() { CS1::fs_Id(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_statm_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_statm_k() { CS1::fs_Id(*this).f_K(); } // C
	KEEPS void i_memid_u() { g_S.f_Id(*this).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_memid_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_memid_k() { g_S.f_Id(*this).f_K(); } // C
	KEEPS void i_nest_u() { fg_IdD(fg_IdD(*this)).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_nest_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_nest_k() { fg_IdD(fg_IdD(*this)).f_K(); } // C
	KEEPS void i_idloc_u() { auto &r = fg_IdD(*this); r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'i_idloc_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_idloc_k() { auto &r = fg_IdD(*this); r.f_K(); } // C
	KEEPS void i_copy_u() { fg_Copy(*this).f_T(); } // C row: given to a function
	KEEPS void i_copy_k() { fg_Copy(*this).f_K(); } // C
	KEEPS void i_copyval_u() { CW w = *this; w.f_T(); } // C
	KEEPS void i_copyval_k() { CW w = *this; w.f_K(); } // C
	KEEPS void i_other_u() { (void)this; g_W.f_T(); } // C
	KEEPS void i_other_k() { (void)this; g_W.f_K(); } // C
	KEEPS void i_mref_u() { this->f_Me().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mref_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, is{{.*}}
	KEEPS void i_mref_k() { this->f_Me().f_K(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mref_k' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, is{{.*}}
	KEEPS void i_mptr_u() { this->f_MeP()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mptr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_MeP', which it calls on it here, i{{.*}}
	KEEPS void i_mptr_k() { this->f_MeP()->f_K(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mptr_k' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_MeP', which it calls on it here, i{{.*}}
	KEEPS void i_mconst_u() { this->f_CpD()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_mconst_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_mconst_k() { this->f_CpD()->f_K(); } // C
	KEEPS void i_mchain_u() { this->f_Me().f_Me().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_mchain_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, {{.*}}
	KEEPS void i_mchain_k() { this->f_Me().f_Me().f_K(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_mchain_k' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, {{.*}}
	KEEPS void i_mpart_u() { this->f_MeR().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_mpart_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_mpart_k() { this->f_MeR().f_K(); } // C
	KEEPS void i_mval_u() { this->f_Val().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mval_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Val', which it calls on it here, i{{.*}}
	KEEPS void i_mval_k() { this->f_Val().f_K(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_mval_k' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Val', which it calls on it here, i{{.*}}
	KEEPS void i_mconstres_u() { this->f_MeC().f_C(); } // C
	KEEPS void i_mconstres_k() { this->f_MeC().f_C(); } // C
	KEEPS void i_mentry_u() { this->f_En()->f_T(); } // C
	KEEPS void i_mentry_k() { this->f_En()->f_K(); } // C
	KEEPS void i_msecond_u() { CW w; w.f_Of(this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'i_msecond_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_msecond_k() { CW w; w.f_Of(this)->f_K(); } // C
	KEEPS void i_clos_u() { [&] { this->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'i_clos_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_clos_k() { [&] { this->f_K(); }(); } // C
	KEEPS void i_closp_u() { [p = this] { p->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'i_closp_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_closp_k() { [p = this] { p->f_K(); }(); } // C
	KEEPS void i_closr_u() { [&r = *this] { r.f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'i_closr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_closr_k() { [&r = *this] { r.f_K(); }(); } // C
	KEEPS void i_closgive_u() { [&] { return this; }()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'i_closgive_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_closgive_k() { [&] { return this; }()->f_K(); } // C
	KEEPS void i_closgiver_u() { [&]() -> CW & { return *this; }().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'i_closgiver_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_closgiver_k() { [&]() -> CW & { return *this; }().f_K(); } // C
	KEEPS void i_closarg_u() { [](CW *p) { p->f_T(); }(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'i_closarg_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_closarg_k() { [](CW *p) { p->f_K(); }(this); } // C
	KEEPS void i_closargr_u() { [](CW &r) { r.f_T(); }(*this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'i_closargr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_closargr_k() { [](CW &r) { r.f_K(); }(*this); } // C
	KEEPS void i_closnamed_u() { auto f = [&] { this->f_T(); }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'i_closnamed_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_closnamed_k() { auto f = [&] { this->f_K(); }; f(); } // C
	KEEPS void i_closnamedarg_u() { auto f = [](CW *p) { p->f_T(); }; f(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'i_closnamedarg_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it h{{.*}}
	KEEPS void i_closnamedarg_k() { auto f = [](CW *p) { p->f_K(); }; f(this); } // C
	KEEPS void i_closrun_u() { fg_RunIn([&] { this->f_T(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_closrun_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_closrun_k() { fg_RunIn([&] { this->f_K(); }); } // C
	KEEPS void i_closlocal_u() { CW *q = this; [&] { q->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'i_closlocal_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here{{.*}}
	KEEPS void i_closlocal_k() { CW *q = this; [&] { q->f_K(); }(); } // C
	KEEPS void i_closlocalv_u() { CW *q = this; [q] { q->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'i_closlocalv_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it her{{.*}}
	KEEPS void i_closlocalv_k() { CW *q = this; [q] { q->f_K(); }(); } // C
	KEEPS void i_closnest_u() { [&] { [&] { this->f_T(); }(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'i_closnest_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here,{{.*}}
	KEEPS void i_closnest_k() { [&] { [&] { this->f_K(); }(); }(); } // C
	KEEPS void i_closcopy_u() { [w = *this]() mutable { w.f_T(); }(); } // C
	KEEPS void i_closcopy_k() { [w = *this]() mutable { w.f_K(); }(); } // C
	KEEPS void i_closset_u() { CW *q = nullptr; [&] { q = this; }(); q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'i_closset_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, {{.*}}
	KEEPS void i_closset_k() { CW *q = nullptr; [&] { q = this; }(); q->f_K(); } // C
	KEEPS void i_toint_u() { ((CW *)(unsigned long)this)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'i_toint_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, is{{.*}}
	KEEPS void i_toint_k() { ((CW *)(unsigned long)this)->f_K(); } // C
	KEEPS void i_intvar_u() { unsigned long n = (unsigned long)this; ((CW *)n)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'i_intvar_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_intvar_k() { unsigned long n = (unsigned long)this; ((CW *)n)->f_K(); } // C
	KEEPS void i_give_u() { fg_X(*this); } // C row: given to a function
	KEEPS void i_give_k() { fg_X(*this); } // C
	KEEPS void i_memptr_u() { (this->*(&CW::f_T))(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_memptr_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_memptr_k() { (this->*(&CW::f_T))(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_memptr_k' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_delete_u() { delete this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_delete_u' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_delete_k() { delete this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_delete_k' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_dtor_u() { this->~CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_dtor_u' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_dtor_k() { this->~CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'i_dtor_k' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_assign_u() { *this = CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_assign_u' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_assign_k() { *this = CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'i_assign_k' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_assignq_u() { this->CM::operator = (CM()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_assignq_u' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_assignq_k() { this->CM::operator = (CM()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'i_assignq_k' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_swap_u() { (void)this; } // C
	KEEPS void i_swap_k() { (void)this; } // C
	KEEPS void i_rfor_u() { for (auto &e : *this) e.m_V = 1; } // C
	KEEPS void i_rfor_k() { for (auto &e : *this) e.m_V = 1; } // C
	KEEPS void i_noex_u() { (void)noexcept(this->f_T()); } // C
	KEEPS void i_noex_k() { (void)noexcept(this->f_K()); } // C
	KEEPS void i_ifinit_u() { if (auto p = this; p) p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'i_ifinit_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, i{{.*}}
	KEEPS void i_ifinit_k() { if (auto p = this; p) p->f_K(); } // C
	KEEPS void i_sw_u() { switch (0) { default: this->f_T(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'i_sw_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn't{{.*}}
	KEEPS void i_sw_k() { switch (0) { default: this->f_K(); }; } // C
	KEEPS void i_tern_u() { fg_B() ? (void)this->f_T() : (void)0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'i_tern_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn{{.*}}
	KEEPS void i_tern_k() { fg_B() ? (void)this->f_K() : (void)0; } // C
	KEEPS void i_ret_u() { return this->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'i_ret_u' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_T', which it calls on it here, isn'{{.*}}
	KEEPS void i_ret_k() { return this->f_K(); } // C
};
void o_plain_u(KEEPS CW *_p) { _p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_deref_u(KEEPS CW *_p) { (*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_paren_u(KEEPS CW *_p) { (((_p)))->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_cond_u(KEEPS CW *_p) { (fg_B() ? _p : _p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is used here, through the variable that holds a pointer to it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is used here, through the variable that holds a pointer to it{{.*}}
void o_condref_u(KEEPS CW *_p) { (fg_B() ? *_p : *_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_condother_u(KEEPS CW *_p) { CW w; (fg_B() ? &w : _p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_comma_u(KEEPS CW *_p) { (0, _p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_commaref_u(KEEPS CW *_p) { (0, *_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_addr_u(KEEPS CW *_p) { (&*_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_derefaddr_u(KEEPS CW *_p) { (*&*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_cast_u(KEEPS CW *_p) { static_cast<CW *>(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_castref_u(KEEPS CW *_p) { static_cast<CW &>(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_castx_u(KEEPS CW *_p) { static_cast<CW &&>(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_ccast_u(KEEPS CW *_p) { ((CW *)_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_basecast_u(KEEPS CW *_p) { static_cast<CM *>(_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void o_reint_u(KEEPS CW *_p) { reinterpret_cast<CW *>(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_constc_u(KEEPS CW *_p) { const_cast<CW *>(static_cast<CW const *>(_p))->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but the const of a view of it is cast away here (names rule N1f) [ma{{.*}}
void o_move_u(KEEPS CW *_p) { std::move(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_forward_u(KEEPS CW *_p) { std::forward<CW &>(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_launder_u(KEEPS CW *_p) { __builtin_launder(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_addrof_u(KEEPS CW *_p) { std::addressof(*_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_baddrof_u(KEEPS CW *_p) { __builtin_addressof(*_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_local_u(KEEPS CW *_p) { CW *p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_localparen_u(KEEPS CW *_p) { CW *p(_p); p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_localbrace_u(KEEPS CW *_p) { CW *p{_p}; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_auto_u(KEEPS CW *_p) { auto p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_autobrace_u(KEEPS CW *_p) { auto p{_p}; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_ref_u(KEEPS CW *_p) { CW &r = *_p; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_refbrace_u(KEEPS CW *_p) { CW &r{*_p}; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_autoref_u(KEEPS CW *_p) { auto &r = *_p; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_autorr_u(KEEPS CW *_p) { auto &&r = *_p; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_constref_u(KEEPS CW *_p) { CW const &c = *_p; const_cast<CW &>(c).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but the const of a view of it is cast away here (names rule N1f) [ma{{.*}}
void o_baseref_u(KEEPS CW *_p) { CM &r = *_p; r.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void o_later_u(KEEPS CW *_p) { CW *p; p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_assignval_u(KEEPS CW *_p) { CW *p; (p = _p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_second_u(KEEPS CW *_p) { CW *p; CW *q = (p = _p); q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_chain_u(KEEPS CW *_p) { auto a = _p; auto b = a; auto c = b; c->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_refptr_u(KEEPS CW *_p) { CW *p = _p; auto &q = p; q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_ptrptr_u(KEEPS CW *_p) { CW *p = _p; CW **pp = &p; (*pp)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is used here, through the variable that holds a pointer to it{{.*}}
void o_repoint_u(KEEPS CW *_p) { CW w; CW *p = _p; p = &w; p->f_T(); } // C
void o_repointto_u(KEEPS CW *_p) { CW w; CW *p = &w; p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_maybe_u(KEEPS CW *_p) { CW w; CW *p = &w; if (fg_B()) p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_refcond_u(KEEPS CW *_p) { CW w; auto &r = fg_B() ? w : *_p; r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_loop_u(KEEPS CW *_p) { for (CW *p = _p; fg_B(); ) p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_static_u(KEEPS CW *_p) { static CW *p = _p; p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_agg_u(KEEPS CW *_p) { struct { CW *p; } s{_p}; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'p', which doesn't declare tha{{.*}}
void o_aggref_u(KEEPS CW *_p) { struct { CW &r; } s{*_p}; s.r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'r', which doesn't declare tha{{.*}}
void o_aggcopy_u(KEEPS CW *_p) { CTmp s = CTmp{_p}; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'p', which doesn't declare tha{{.*}}
void o_aggtemp_u(KEEPS CW *_p) { CTmp{_p}.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'p', which doesn't declare tha{{.*}}
void o_aggreftemp_u(KEEPS CW *_p) { CRef{*_p}.r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'r', which doesn't declare tha{{.*}}
void o_ctor_u(KEEPS CW *_p) { CTemp(_p).p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_hold_u(KEEPS CW *_p) { CHold(*_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'CHold', w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_bind_u(KEEPS CW *_p) { CTmp s{_p}; auto [q] = s; q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_arr_u(KEEPS CW *_p) { CW *a[1] = {_p}; a[0]->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is bound here to 'a', which doesn't declare that it keeps the{{.*}}
void o_arrvar_u(KEEPS CW *_p) { CW *a[2]; a[1] = _p; a[1]->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_member_u(KEEPS CW *_p) { CTmp s; s.p = _p; s.p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into 'p', which doesn't declare that it keeps {{.*}}
void o_id_u(KEEPS CW *_p) { fg_Id(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_Id', w{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:36: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_idd_u(KEEPS CW *_p) { fg_IdD(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdD', {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_idp_u(KEEPS CW *_p) { fg_IdP(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdP', {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_idt_u(KEEPS CW *_p) { fg_IdT(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdT', {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_pts_u(KEEPS CW *_p) { fg_PtS(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_ptd_u(KEEPS CW *_p) { fg_PtD(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_two_u(KEEPS CW *_p) { fg_Two(1, _p, 2)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_idc_u(KEEPS CW *_p) { fg_IdC(*_p).f_C(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdC', {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_base_u(KEEPS CW *_p) { fg_Base(*_p).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_Base',{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:40: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_statm_u(KEEPS CW *_p) { CS1::fs_Id(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fs_Id', w{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:44: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_memid_u(KEEPS CW *_p) { g_S.f_Id(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'f_Id', wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:42: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_nest_u(KEEPS CW *_p) { fg_IdD(fg_IdD(*_p)).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdD', {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:45: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdD', {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:46: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_idloc_u(KEEPS CW *_p) { auto &r = fg_IdD(*_p); r.f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_IdD', {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:55: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_copy_u(KEEPS CW *_p) { fg_Copy(*_p).f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_Copy',{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_copyval_u(KEEPS CW *_p) { CW w = *_p; w.f_T(); } // C
void o_other_u(KEEPS CW *_p) { (void)_p; g_W.f_T(); } // C
void o_mref_u(KEEPS CW *_p) { _p->f_Me().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Me' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void o_mptr_u(KEEPS CW *_p) { _p->f_MeP()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_MeP' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void o_mconst_u(KEEPS CW *_p) { _p->f_CpD()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_mchain_u(KEEPS CW *_p) { _p->f_Me().f_Me().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Me' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void o_mpart_u(KEEPS CW *_p) { _p->f_MeR().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_mval_u(KEEPS CW *_p) { _p->f_Val().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Val' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void o_mconstres_u(KEEPS CW *_p) { _p->f_MeC().f_C(); } // C
void o_mentry_u(KEEPS CW *_p) { _p->f_En()->f_T(); } // C
void o_msecond_u(KEEPS CW *_p) { CW w; w.f_Of(_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_clos_u(KEEPS CW *_p) { [&] { _p->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closp_u(KEEPS CW *_p) { [p = _p] { p->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closr_u(KEEPS CW *_p) { [&r = *_p] { r.f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closgive_u(KEEPS CW *_p) { [&] { return _p; }()->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closgiver_u(KEEPS CW *_p) { [&]() -> CW & { return *_p; }().f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closarg_u(KEEPS CW *_p) { [](CW *p) { p->f_T(); }(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closargr_u(KEEPS CW *_p) { [](CW &r) { r.f_T(); }(*_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closnamed_u(KEEPS CW *_p) { auto f = [&] { _p->f_T(); }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closnamedarg_u(KEEPS CW *_p) { auto f = [](CW *p) { p->f_T(); }; f(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closrun_u(KEEPS CW *_p) { fg_RunIn([&] { _p->f_T(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closlocal_u(KEEPS CW *_p) { CW *q = _p; [&] { q->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closlocalv_u(KEEPS CW *_p) { CW *q = _p; [q] { q->f_T(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closnest_u(KEEPS CW *_p) { [&] { [&] { _p->f_T(); }(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_closcopy_u(KEEPS CW *_p) { [w = *_p]() mutable { w.f_T(); }(); } // C
void o_closset_u(KEEPS CW *_p) { CW *q = nullptr; [&] { q = _p; }(); q->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_toint_u(KEEPS CW *_p) { ((CW *)(unsigned long)_p)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is converted here to an integer (names rule N1f) [malterlib-a{{.*}}
void o_intvar_u(KEEPS CW *_p) { unsigned long n = (unsigned long)_p; ((CW *)n)->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is converted here to an integer (names rule N1f) [malterlib-a{{.*}}
void o_give_u(KEEPS CW *_p) { fg_X(*_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_X', wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_memptr_u(KEEPS CW *_p) { (_p->*(&CW::f_T))(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_delete_u(KEEPS CW *_p) { delete _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is ended here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void o_dtor_u(KEEPS CW *_p) { _p->~CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is ended here (names rule N1e) [malterlib-actor-phase]
void o_assign_u(KEEPS CW *_p) { *_p = CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is assigned here (names rule N1e) [malterlib-actor-phase]
void o_assignq_u(KEEPS CW *_p) { _p->CM::operator = (CM()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_swap_u(KEEPS CW *_p) { (void)_p; } // C
void o_rfor_u(KEEPS CW *_p) { for (auto &e : *_p) e.m_V = 1; } // C
void o_noex_u(KEEPS CW *_p) { (void)noexcept(_p->f_T()); } // C
void o_ifinit_u(KEEPS CW *_p) { if (auto p = _p; p) p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_sw_u(KEEPS CW *_p) { switch (0) { default: _p->f_T(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_tern_u(KEEPS CW *_p) { fg_B() ? (void)_p->f_T() : (void)0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void o_ret_u(KEEPS CW *_p) { return _p->f_T(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_T' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
