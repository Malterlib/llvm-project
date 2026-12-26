// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-self-move %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-self-move.ValueHolderTypes: 'TCHolder;TCLinkedList;TCAsyncResult', malterlib-self-move.SourceFirstTypes: 'NFirst::TCUniquePointer'}}" -- -I %S/Inputs

// malterlib-self-move: an object moved into itself, and a move assignment whose source is in what the target's old
// value owns. W is a defect, C is right, "not told" is what the check leaves.

namespace std {
template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> struct remove_reference<T &&> { using type = T; };
template <typename T> typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); }
template <typename T> struct unique_ptr { unique_ptr(); unique_ptr(unique_ptr &&); unique_ptr &operator = (unique_ptr &&); ~unique_ptr(); T *operator -> () const; T &operator * () const; T *get() const; explicit operator bool () const; };
template <typename T> struct vector { vector(); vector(vector &&); vector &operator = (vector &&); ~vector(); T &operator [] (unsigned long _i); };
}
#define DMibReturnsPart(...) [[clang::annotate("malterlib-returns-part", #__VA_ARGS__)]]
using umint = unsigned long;
namespace NMib {
template <typename T> typename std::remove_reference<T>::type &&fg_Move(T &&_v) noexcept { return static_cast<typename std::remove_reference<T>::type &&>(_v); }
template <typename T> T &&fg_Forward(typename std::remove_reference<T>::type &_v) noexcept { return static_cast<T &&>(_v); }
namespace NStorage {
template <typename T> struct TCUniquePointer { TCUniquePointer(); explicit TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T *operator -> () const; T &operator * () const; T *f_Get() const; explicit operator bool () const; T *m_p; };
template <typename T> struct TCSharedPointer { TCSharedPointer(); TCSharedPointer(TCSharedPointer const &); TCSharedPointer(TCSharedPointer &&); TCSharedPointer &operator = (TCSharedPointer const &); TCSharedPointer &operator = (TCSharedPointer &&); ~TCSharedPointer(); T *operator -> () const; T &operator * () const; T *f_Get() const; explicit operator bool () const; T *m_p; };
template <typename T> struct TCWeakPointer { TCWeakPointer(); TCWeakPointer(TCWeakPointer &&); TCWeakPointer &operator = (TCWeakPointer &&); ~TCWeakPointer(); T *m_p; };
template <typename T> struct TCHolder { TCHolder(); TCHolder(TCHolder &&); TCHolder &operator = (TCHolder const &); TCHolder &operator = (TCHolder &&); TCHolder &operator = (T const &); TCHolder &operator = (T &&); ~TCHolder(); DMibReturnsPart() T &f_Get(); DMibReturnsPart() T &operator * (); DMibReturnsPart() T *operator -> (); T &f_Other(); alignas(8) char m_b[64]; };
}
namespace NContainer {
template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); TCVector &operator = (TCVector const &); TCVector &operator = (TCVector &&); ~TCVector(); T &operator [] (umint _i); DMibReturnsPart() T &f_GetFirst(); T *begin(); T *end(); T *m_p; };
}
}
using namespace NMib; using namespace NMib::NStorage; using namespace NMib::NContainer;
struct CS { CS(); CS(CS const &); CS(CS &&); CS &operator = (CS const &); CS &operator = (CS &&); ~CS(); int *m_p; };
struct CPlain { int m_a; int *m_p; }; struct CWith { CS m_s; int m_n; }; struct CCopied { CCopied(CCopied const &); CCopied &operator = (CCopied const &); ~CCopied(); };
struct CD : CS { CS m_Other; CD &operator = (CD &&); };
extern bool g_b; void fg_Use(CS &); void fg_Look(CS const &); void fg_Any();

// The object itself.
void s01(CS _a) { _a = fg_Move(_a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_a' is moved into itself, which a move assignment doesn't expect: what it holds can be lost, or read after it has ended [malterlib-self-move]
void s02(CS &_a) { _a = std::move(_a); } // W a reference parameter names one object
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_a' is moved into itself
void s03(CS _a) { _a = static_cast<CS &&>(_a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_a' is moved into itself
void s04() { CS a; CS &r = a; a = fg_Move(r); } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'a' is moved into itself
void s05() { CS a; CS *p = &a; *p = fg_Move(a); a = fg_Move(*p); } // W a local pointer, both ways
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '*p' is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'a' is moved into itself
void s06(CS *_p) { *_p = fg_Move(*_p); _p[1] = fg_Move(_p[1]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '*_p' is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: the target is moved into itself
struct CM
{
	void f_a() { m_x = fg_Move(this->m_x); } // W a member
	// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_x' is moved into itself
	void f_b() { *this = fg_Move(*this); } // W the object
	// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '*this' is moved into itself
	void f_c() { operator = (fg_Move(*this)); } // W by its name
	// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '*this' is moved into itself
	void f_d() { auto f = [this] { m_x = fg_Move(m_x); }; f(); } // W in a closure
	// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_x' is moved into itself
	void f_e(CM &_o) { m_x = fg_Move(_o.m_x); m_x = fg_Move(m_y); *this = fg_Move(_o); } // C another object, not told whether the same
	CM &operator = (CM &&_o) { m_x = fg_Move(_o.m_x); m_y = fg_Move(_o.m_y); return *this; } // C
	CS m_x; CS m_y;
};
void s07(CWith _a, CWith _b) { _a = fg_Move(_a); _a.m_s = fg_Move(_a.m_s); _a.m_s = fg_Move(_b.m_s); } // W W C an implicit operator, a member
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_a' is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'm_s' is moved into itself
void s08() { CS a[4]; int i = 1, j = 2; a[i] = fg_Move(a[i]); a[2] = fg_Move(a[1 + 1]); a[i] = fg_Move(a[j]); a[0] = fg_Move(a[1]); } // W W C C elements of an array
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: the target is moved into itself
void s09(CS *_p) { *_p = fg_Move(_p[-1]); *_p = fg_Move(*(_p + 1)); } // C a shift
void s10(CPlain _a, CCopied _b, int _n) { _a = fg_Move(_a); _b = fg_Move(_b); _n = fg_Move(_n); } // C nothing is moved
void s11(CS _a) { _a = _a; CS b = fg_Move(_a); _a = fg_Move(b); _a = CS(fg_Move(_a)); } // C a copy; a new object; a temporary
void s12() { CS a; CS b; CS &r = g_b ? a : b; a = fg_Move(r); r = fg_Move(r); } // C W the reference can be of the other
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'r' is moved into itself
void s13() { CS a; CS b; CS *p = &a; p = &b; a = fg_Move(*p); } // C the pointer is set again
void s14() { CS a; CS &r = a; auto f = [&, a]() mutable { a = fg_Move(r); }; f(); } // C a copy in the closure
void s15() { CS a; auto f = [a = fg_Move(a)]() mutable { }; f(); } // C the capture is a new object of the same name
void s16(CD &_d) { static_cast<CS &>(_d) = fg_Move(static_cast<CS &>(_d)); static_cast<CS &>(_d) = fg_Move(_d.m_Other); } // W C a base
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: the target is moved into itself
void s17() { using T = decltype(*(CS *)0 = fg_Move(*(CS *)0)); CS a; (void)sizeof(a = fg_Move(a)); } // C not evaluated
template <typename T> void s18(T _a, T _b) { _a = fg_Move(_a); _a = fg_Move(_b); } // W C as it is instantiated
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_a' is moved into itself
template void s18(CS, CS); template void s18(int, int);
void s19(CS &_a, CS &_b) { if (&_a != &_b) _a = fg_Move(_b); auto &[x, n] = *(CWith *)0; x = fg_Move(x); } // C W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'x' is moved into itself
void s20(TCUniquePointer<CS> _p, TCVector<CS> _v, umint _i) { *_p = fg_Move(*_p); _v[_i] = fg_Move(_v[_i]); } // W, and not told: an entry of a container
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '*_p' is moved into itself

// What the old value owns.
struct CN { TCUniquePointer<CN> m_pNext; TCSharedPointer<CN> m_pShared; TCVector<CN> m_Children; TCHolder<CS> m_h; CN *m_pRaw; TCWeakPointer<CN> m_pWeak; CS m_s; int m_n; DMibReturnsPart() TCUniquePointer<CN> &f_Next(); TCUniquePointer<CN> &f_Any(); struct CIn { TCUniquePointer<CN> m_p; } m_In; };
using CUp = TCUniquePointer<CN>; using CSp = TCSharedPointer<CN>;
void o01(CUp _p) { _p = fg_Move(_p->m_pNext); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns, which the assignment ends before it reads the source; move the source to a local first, and assign that [malterlib-self-move]
void o02(CUp _p) { _p = fg_Move((*_p).m_pNext); _p = std::move(_p.f_Get()->m_In.m_p); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: the source of this move is in what '_p' owns
void o03(CUp _p) { auto &Next = _p->m_pNext; _p = fg_Move(Next); } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: the source of this move is in what '_p' owns
void o04(CUp _p) { auto *pNode = _p.f_Get(); fg_Any(); _p = fg_Move(pNode->m_pNext); } // W a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: the source of this move is in what '_p' owns
void o05(CUp _p) { while (_p) _p = fg_Move(_p->m_pNext); } // W a list, popped
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: the source of this move is in what '_p' owns
void o06(CUp _p) { _p = fg_Move(_p->m_pNext->m_pNext); _p = fg_Move(_p->f_Next()); } // W W deeper; a declared part
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: the source of this move is in what '_p' owns
struct CL
{
	void f_Pop() { m_pHead = fg_Move(m_pHead->m_pNext); } // W a member
	// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: the source of this move is in what 'm_pHead' owns
	void f_PopRight() { auto pNext = fg_Move(m_pHead->m_pNext); m_pHead = fg_Move(pNext); } // C the source first
	void f_PopNew() { m_pHead = CUp(fg_Move(m_pHead->m_pNext)); } // C a new object, made first
	void f_PopLate() { auto &Next = m_pHead->m_pNext; f_Pop(); m_pHead = fg_Move(Next); } // C not told: the call can change the head
	void f_PopShared() { m_pShared = fg_Move(m_pShared->m_pShared); } // W
	// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: the source of this move is in what 'm_pShared' owns, which the assignment can end before it reads the source: this is right only while another owner keeps the old object alive; move the source to a local first, and assign that [malterlib-self-move]
	void f_PopKept() { auto pKeep = m_pShared; m_pShared = fg_Move(m_pShared->m_pShared); } // C another owner
	void f_PopCopy() { m_pShared = m_pShared->m_pShared; } // C a copy takes the source first
	CUp m_pHead; CSp m_pShared;
};
void o07(CSp _p) { _p = fg_Move(_p->m_pShared); CSp q; q = CSp(); q = fg_Move(q->m_pShared); } // W W a shared owner
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: the source of this move is in what 'q' owns
void o08(CSp const &_o) { CSp p = _o; p = fg_Move(p->m_pShared); CSp q; q = _o; q = fg_Move(q->m_pShared); } // C the other owner keeps it
void o09(TCVector<CN> _v) { _v = fg_Move(_v[0].m_Children); _v = fg_Move(_v.f_GetFirst().m_Children); } // W W any entry is in it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: the source of this move is in what '_v' owns
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: the source of this move is in what '_v' owns
void o10(TCVector<CN> _v) { auto New = fg_Move(_v[0].m_Children); _v = fg_Move(New); _v = _v[0].m_Children; } // C C
void o11(CUp _p) { _p = fg_Move(_p->m_pRaw->m_pNext); _p = fg_Move(_p->f_Any()); } // C not told: another object, a function that declares nothing
void o12(CUp _p, CUp _q) { _p = fg_Move(_q->m_pNext); auto &Next = _p->m_pNext; _p = fg_Move(_q); _q = fg_Move(Next); } // C another owner's
void o13(CUp _p, CUp _q) { auto &Next = _p->m_pNext; _q = fg_Move(_p); _p = fg_Move(Next); } // C the old value is somewhere else
void o14(CN *_p) { CN *p = _p; while (p) p = p->m_pRaw; p = fg_Move(_p->m_pRaw); } // C a plain pointer ends nothing
void o15(TCHolder<CS> _h) { _h = fg_Move(*_h); _h = fg_Move(_h.f_Get()); _h = *_h; _h = fg_Move(_h.f_Other()); } // W W, a copy into a new object, not told
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: the source of this move is in what '_h' holds
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: the source of this move is in what '_h' holds
void o16(TCHolder<CS> _h) { auto Value = fg_Move(*_h); _h = fg_Move(Value); } // C
struct CStd { std::unique_ptr<CStd> m_pNext; std::vector<CStd> m_v; }; void o17(std::unique_ptr<CStd> _p, std::vector<CStd> _v) { _p = std::move(_p->m_pNext); _v = std::move(_v[0].m_v); } // C W std::unique_ptr takes the source first, a vector needn't
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: the source of this move is in what '_v' owns
template <typename T> struct TCFirst : TCUniquePointer<T> { }; namespace NFirst { template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); T *operator -> () const; }; struct CF { TCUniquePointer<CF> m_pNext; }; void o18(TCUniquePointer<CF> _p) { _p = fg_Move(_p->m_pNext); _p = fg_Move(_p); } } // C W listed as taking the source first
// CHECK-MESSAGES: :[[@LINE-1]]:375: warning: '_p' is moved into itself
void o19(CUp _p) { CUp &r = _p; r = fg_Move(_p->m_pNext); auto &N = *_p; r = fg_Move(N.m_pNext); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: the source of this move is in what 'r' owns
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: the source of this move is in what 'r' owns
void o20(TCVector<CUp> &_v) { _v[0] = fg_Move(_v[0]->m_pNext); for (auto &p : _v) p = fg_Move(p->m_pNext); } // not told: an entry of a container; W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: the source of this move is in what 'p' owns
void o21(CUp _p, bool _b) { for (auto &Next = _p->m_pNext;;) { if (_b) _p = fg_Move(Next); _p = CUp(); } } // C not told: a loop comes back to it
void o22() { CS a; CS b; CS *p = &a; for (int i = 0; i < 2; ++i) { if (i) *p = fg_Move(a); p = &b; } } // C the pointer is set in the loop
void o23(CUp _p) { while (_p) { auto &Next = _p->m_pNext; _p = fg_Move(Next); _p->m_n = 1; } } // W each round makes the reference anew
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: the source of this move is in what '_p' owns
void o24(CUp _p) { _p = fg_Move(_p->m_pShared->m_pNext); } // C not told: another owner can keep it
void o25(CUp _p, CUp _q) { auto f = [&] { _p = fg_Move(_q); }; auto &Next = _p->m_pNext; f(); _p = fg_Move(Next); } // C the closure can change it
void o26(CUp _p) { auto &Next = _p->m_pNext; { _p = fg_Move(Next); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the source of this move is in what '_p' owns
void o27(CSp _p) { CSp Keep; Keep = _p; _p = fg_Move(_p->m_pShared); } // C another owner
void o28(CSp &_p) { TCVector<CSp> v; v[0] = _p; _p = fg_Move(_p->m_pShared); } // C another owner

// Types that end their old value first and own nothing by OwnerTypes: a linked list, whose first entry is a declared
// part, and a result, whose `*` and `->` aren't declared; a JSON value takes the source first and isn't listed.
namespace NMib { template <typename T> struct TCLinkedList { TCLinkedList(); TCLinkedList(TCLinkedList &&); TCLinkedList &operator = (TCLinkedList &&); ~TCLinkedList(); DMibReturnsPart() T &f_GetFirst(); T &f_Any(); T *m_p; };
template <typename T> struct TCAsyncResult { TCAsyncResult(); TCAsyncResult(TCAsyncResult &&); TCAsyncResult &operator = (TCAsyncResult &&); ~TCAsyncResult(); T &operator * (); typename std::remove_reference<T>::type *operator -> (); T &f_Get(); alignas(8) char m_b[64]; };
struct CJsonValue { CJsonValue(); CJsonValue(CJsonValue &&); CJsonValue &operator = (CJsonValue &&); ~CJsonValue(); DMibReturnsPart() CJsonValue &operator [] (char const *_p); void *m_p; }; }
struct CE { TCLinkedList<CE> m_l; TCUniquePointer<TCAsyncResult<CE>> m_pr; };
void t01(TCLinkedList<CE> _l) { _l = fg_Move(_l.f_GetFirst().m_l); auto l = fg_Move(_l.f_GetFirst().m_l); _l = fg_Move(l); _l = fg_Move(_l.f_Any().m_l); } // W C, not told
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the source of this move is in what '_l' holds, which the assignment ends before it reads the source
void t02(TCAsyncResult<CE> _r) { _r = fg_Move(*_r->m_pr); _r = fg_Move(*(*_r).m_pr); auto r = fg_Move(*_r->m_pr); _r = fg_Move(r); _r = fg_Move(*_r.f_Get().m_pr); } // W W C, not told
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: the source of this move is in what '_r' holds
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: the source of this move is in what '_r' holds
void t03(CJsonValue _j) { _j = fg_Move(_j["a"]); } // C it takes the source first

// A part by the declaration of a parameter, of any function.
CUp &fg_Next(DMibReturnsPart() CN &_n); CUp &fg_NextOf(DMibReturnsPart() CN *_pN, int _n); CUp &fg_Some(CN &_n); CUp &fg_Either(DMibReturnsPart() CN &_a, DMibReturnsPart() CN &_b);
void t04(CUp _p, CUp _q) { _p = fg_Move(fg_Next(*_p)); _p = fg_Move(fg_NextOf(_p.f_Get(), 1)); _p = fg_Move(fg_Next(*_q)); _p = fg_Move(fg_Some(*_p)); _p = fg_Move(fg_Either(*_p, *_q)); } // W W C, not told, not told
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: the source of this move is in what '_p' owns
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: the source of this move is in what '_p' owns

// Many assignments through one local, and many owners: each asks what one walk noted.
void t06() { CS a; CS b; CS *q = &a; if (g_b) { *q = fg_Move(a); } if (g_b) { *q = fg_Move(a); } q = &b; } // C the pointer is set later
void t07() { CS a; CS *q = &a; if (g_b) { *q = fg_Move(a); } if (g_b) { *q = fg_Move(a); } } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '*q' is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: '*q' is moved into itself
void t08(CSp _a, CSp _b, CSp _c) { CSp k = _a; _a = fg_Move(_a->m_pShared); _b = fg_Move(_b->m_pShared); CSp m = _b; _b = fg_Move(_b->m_pShared); _c = fg_Move(_c->m_pShared); } // C W C W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: the source of this move is in what '_b' owns
// CHECK-MESSAGES: :[[@LINE-2]]:152: warning: the source of this move is in what '_c' owns
void t09(CUp _p) { auto &Next = _p->m_pNext; auto &r = _p; _p = fg_Move(Next); } // not told: another name just before

// What is assigned runs before the assignment: what it does counts.
struct CNk { TCSharedPointer<CNk> m_pS; DMibReturnsPart() TCSharedPointer<CNk> &f_Next(TCSharedPointer<CNk> const &_Keep); }; using CKp = TCSharedPointer<CNk>;
extern CSp g_sp; extern CSp g_kd; CSp &fg_NextD(DMibReturnsPart() CN &_n, CSp const &_Keep = CSp(g_kd)); void fg_Any();
void u01(CSp _p) { _p = fg_Move((g_sp = _p, _p->m_pShared)); } // C g_sp keeps the old object
void u02(CKp _p) { _p = fg_Move(_p->f_Next(CKp(_p))); } // C a copy that lives until the end of the statement
void u03() { g_kd = fg_Move(fg_NextD(*g_kd)); } // C the default argument is one
void u04(CSp _p) { _p = fg_Move(fg_NextD(*_p)); } // W a copy of another one
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns
void u05(CSp _p) { _p = fg_Move((fg_Any(), _p->m_pShared)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns
void u06(CSp _p) { _p.operator = (fg_Move(_p->m_pShared)); } // W its target is no use that gives it away
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: the source of this move is in what '_p' owns
void u07() { CS a; CS b; CS *q = &a; *q = fg_Move((q = &b, a)); } // C the pointer is set first
void u08() { CS a; CS *q = &a; *q = fg_Move((fg_Any(), a)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '*q' is moved into itself

// A local right after a label: its scope is the block.
void u09(int i) { CS a; CS b; switch (i) { case 1: CS *q = &a; for (int k = 0; k < 2; ++k) { if (k) { *q = fg_Move(a); } q = &b; } } } // C the pointer is set in the first round
void u10(int i) { CS a; switch (i) { case 1: case 2: CS *q = &a; *q = fg_Move(a); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '*q' is moved into itself
void u11(CUp _p, int i) { switch (i) { default: auto &Next = _p->m_pNext; _p = fg_Move(Next); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: the source of this move is in what '_p' owns

// Lists are gone through once, in order.
struct CTab { int m_a; int m_b; int m_c; }; struct CTab2 { CTab m_x; CTab m_y; };
void u12(CUp _p) { auto &Next = _p->m_pNext; CTab x{ (_p = fg_Move(Next), 1), 2, 3 }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: the source of this move is in what '_p' owns
void u13(CSp _p) { int x[] = { (_p = fg_Move(_p->m_pShared), 1), (g_sp = _p, 2) }; } // W kept after
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the source of this move is in what '_p' owns
void u14(CSp _p) { int x[] = { (g_sp = _p, 2), (_p = fg_Move(_p->m_pShared), 1) }; } // C kept before
void u15(CUp _p) { auto &Next = _p->m_pNext; CTab2 x{ { (_p = fg_Move(Next), 1), 2, 3 }, { 1, 2, 3 } }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the source of this move is in what '_p' owns

// A part of what a parameter that is a pointer or an owner itself leads to; a listed class that holds a reference.
CN *fg_GetP(DMibReturnsPart() CN *const &_p); CN &fg_GetU(DMibReturnsPart() CUp const &_p); CN &fg_GetS(DMibReturnsPart() CSp const &_p); struct CO { TCAsyncResult<CO &> m_r; };
void u16(CUp _p) { _p = fg_Move(fg_GetP(_p->m_pRaw)->m_pNext); _p = fg_Move(fg_GetU(_p->m_pNext).m_pNext); _p = fg_Move(fg_GetS(_p->m_pShared).m_pNext); } // C W C another owner can keep the last
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: the source of this move is in what '_p' owns
void u17(CSp _p) { _p = fg_Move(fg_GetS(_p).m_pShared); } // not told: it is given to a function, which can keep it
void u18(TCAsyncResult<CO &> &_r) { _r = fg_Move((*_r).m_r); } // C the object is outside

// The check's KNOWN MISS: the pointer to the target is set in what is assigned. Both are wrong, and silent.
void v01() { CS a; CS *q = &a; *q = fg_Move((q = &a, a)); } // W, known miss: it is set to the same object
void v02() { CS a; CS b; CS *q = &a; (*q).operator = (fg_Move((q = &b, a))); } // W, known miss: an explicit call names the target first

// A target with a comma is reported like any other one: what stands before the comma is not followed (R429). Three
// attempts to tell what of it changes the answer each lost wrong code. RIGHT code is reported here on purpose: write what
// stands before the comma as its own statement. All of these are pins of that.
void fg_OC(CS const &);
void v03(CSp _p) { (g_sp = _p, _p) = fg_Move(_p->m_pShared); } // right, reported on purpose: g_sp keeps the old object
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the source of this move is in what the target owns
void v04(CUp _p, CUp _q) { auto &Next = _p->m_pNext; (_q = fg_Move(_p), _p) = fg_Move(Next); } // right, reported on purpose: the node is _q's
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the source of this move is in what the target owns
void v05(CSp _p) { g_sp = _p; _p = fg_Move(_p->m_pShared); } void v06(CUp _p, CUp _q) { auto &Next = _p->m_pNext; _q = fg_Move(_p); _p = fg_Move(Next); } // C C the same two, as statements
void v07(CS _a, CSp _p) { (fg_Any(), _a) = fg_Move(_a); (fg_Any(), _p) = fg_Move(_p->m_pShared); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: the source of this move is in what the target owns
void v08(CS _a) { (fg_OC(_a), _a) = fg_Move(_a); _a = (fg_Any(), fg_Move(_a)); _a = fg_Move((fg_Any(), _a)); } // W W W the last two have it in the source
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_a' is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:85: warning: '_a' is moved into itself
void v09() { CS a; CS b; CS *q = &b; (q = &a, *q) = fg_Move(*q); int i = 0; CS x[2]; (++i, x[i]) = fg_Move(x[i]); } // right, reported on purpose: another object by then
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:100: warning: the target is moved into itself
void v10() { CS a; CS &r = (fg_Any(), a); r = fg_Move(a); } // W no comma in the target
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'r' is moved into itself

// A number, a look, a check, another owner, another index first.
bool fg_Check(bool); void fg_OUp(CUp const &); void fg_OSp(CSp const &); void fg_SetP(CS *&); void fg_Take(CUp &);
#define DCheckedAt(d_p) (fg_Check((d_p) != nullptr), *(d_p))
void w01(CS *_p, int _n) { (++_n, *_p) = fg_Move(*_p); DCheckedAt(_p) = fg_Move(*_p); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: the target is moved into itself
void w02(CUp _p, int _n) { (++_n, _p) = fg_Move(_p->m_pNext); (fg_Check(bool(_p)), _p) = fg_Move(_p->m_pNext); (fg_OUp(_p), _p) = fg_Move(_p->m_pNext); } // W W W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-3]]:131: warning: the source of this move is in what the target owns
void w03(CSp _p, int _n) { ((void)_n, _p) = fg_Move(_p->m_pShared); } void w15(CSp _p, CSp _q) { (g_sp = _q, _p) = fg_Move(_p->m_pShared); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:116: warning: the source of this move is in what the target owns
void w04(CSp _p) { (fg_OSp(_p), _p) = fg_Move(_p->m_pShared); } // W where the function keeps no copy
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: the source of this move is in what the target owns
void w05(int _i, int _k) { CS x[4]; (++_k, x[_i]) = fg_Move(x[_i]); (fg_Check(_i < 4), x[_i]) = fg_Move(x[_i]); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: the target is moved into itself
struct CW { CS *m_p; CUp m_pUp; int m_n; void f_Next(); void w06() { (++m_n, *m_p) = fg_Move(*m_p); (++m_n, m_pUp) = fg_Move(m_pUp->m_pNext); (f_Next(), *m_p) = fg_Move(*m_p); } }; // W W, W where it doesn't set it
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:118: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-3]]:162: warning: the target is moved into itself

// Pointers and indexes that are set and stepped.
void w07(CS a) { CS *p = &a; (p = &a, *p) = fg_Move(a); } void w16(CS a, CS b) { CS *p = &a; (p = &b, *p) = fg_Move(a); } // W, and right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:109: warning: the target is moved into itself
void w08(CS *_p, CS *_q) { (_p = _p, *_p) = fg_Move(*_p); (_p = _q, *_p) = fg_Move(*_p); } // W, W where the two are equal
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: the target is moved into itself
void w09(CS *_p) { (++_p, *_p) = fg_Move(*_p); (_p = _p + 1, *_p) = fg_Move(*_p); (fg_SetP(_p), *_p) = fg_Move(*_p); } // right twice, reported on purpose, W where it doesn't set it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:104: warning: the target is moved into itself
void w10(CS *_p) { auto fNext = [&] { ++_p; }; auto fOwn = [=]() mutable { ++_p; }; (fNext(), *_p) = fg_Move(*_p); (fOwn(), *_p) = fg_Move(*_p); } // right, reported on purpose, W the second has a copy
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:132: warning: the target is moved into itself
void w11(int _i) { CS x[4]; (++_i, x[_i]) = fg_Move(x[_i]); (++_i, x[_i]).operator = (fg_Move(x[_i])); } // right, reported on purpose, W a call by name names both after it
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: the target is moved into itself
void w12(CS a, CS b) { CS *p = &a; (p = &b, *p).operator = (fg_Move(a)); } void w41(CS a, CS b) { CS *p = &a; (p = &b, *p).operator = (fg_Move(*p)); } // right, reported on purpose, and W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:136: warning: the target is moved into itself
void w13(CSp _p) { (g_sp = _p, _p).operator = (fg_Move(_p->m_pShared)); } // right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: the source of this move is in what the target owns
void w14(TCVector<CN> _v, TCVector<CN> _w) { (_w = _v, _v) = fg_Move(_v[0].m_Children); (_w = fg_Move(_v), _v) = fg_Move(_v[0].m_Children); } // W the copy has entries of its own; right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:114: warning: the source of this move is in what the target owns
void w17(CS a, CS b) { CS *p = &a; (p = &b, p = &a, *p) = fg_Move(a); } void w18(CS a, CS b) { CS *p = &a; (p = &a, p = &b, *p) = fg_Move(a); } // W, and right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:131: warning: the target is moved into itself
void w19(int _i, int _j) { CS x[4]; (_i = 5, _i = _j, x[_i]) = fg_Move(x[_i]); (++_i, _i = _j, x[_i]) = fg_Move(x[_i]); } // W W where the two are equal
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:105: warning: the target is moved into itself
void w20(int _i) { CS x[4]; (++_i, --_i, x[_i]) = fg_Move(x[_i]); (++_i, ++_i, x[_i]) = fg_Move(x[_i]); } // W, and right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: the target is moved into itself
void w21(CS a, CS b) { CS *p = &a; (fg_SetP(p), p = &a, *p) = fg_Move(a); } void w22(CS a[2]) { CS *p = a; (p = &p[1], --p, *p) = fg_Move(*p); } // W W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:131: warning: the target is moved into itself
void w23(CS *_p, int _i) { (g_b && ++_p, *_p) = fg_Move(*_p); (g_b ? (void)++_p : (void)0, *_p) = fg_Move(*_p); (++_p, --_i, _p[_i]) = fg_Move(_p[_i]); } // W W W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:136: warning: the target is moved into itself
struct CR { CR *m_pNext; CS m_s; CS *m_pS; }; void w24(CR *_p) { (_p = _p->m_pNext, _p->m_s) = fg_Move(_p->m_s); (++_p, *_p->m_pS) = fg_Move(*_p->m_pS); } // W W a ring of one; two that point to one
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:134: warning: the target is moved into itself
void w25(CS *_p) { auto fNext = [&] { ++_p; }; auto fBack = [&] { --_p; }; (fNext(), fBack(), *_p) = fg_Move(*_p); ([&] { ++_p; }, *_p) = fg_Move(*_p); } // W W the last isn't called
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:139: warning: the target is moved into itself

// Owners that are kept, or not.
void w26(CSp _p) { (g_sp = _p, g_sp = CSp(), _p) = fg_Move(_p->m_pShared); } void w27(CSp _p, CSp _q) { (_p = _q, g_sp = _p, _p) = fg_Move(_p->m_pShared); } // W W it isn't kept; another is
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:132: warning: the source of this move is in what the target owns
void w28(CUp _p, CUp _q) { auto &Next = _p->m_pNext; (_q = fg_Move(_p), _p = fg_Move(_q), _p) = fg_Move(Next); } // W it is back
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: the source of this move is in what the target owns
void w29(CSp _p) { (g_b && (g_sp = _p, true), _p) = fg_Move(_p->m_pShared); } void w30(CSp _p) { ([&] { CSp k = _p; }(), _p) = fg_Move(_p->m_pShared); } // W W it needn't run; it ends with the closure
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:128: warning: the source of this move is in what the target owns
void w31(CSp _p) { (CSp(_p), _p) = fg_Move(_p->m_pShared); } void w32(CSp _p) { ([&] { g_sp = _p; }(), _p) = fg_Move(_p->m_pShared); } // right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:110: warning: the source of this move is in what the target owns

// Changes by another name, and in functions.
extern CS **g_pp; extern int *g_pi; extern CSp *g_pSp; void fg_SetI(int *);
void w33(CS *_p, CS **_pp, CS *&_r) { (++_p, --*g_pp, *_p) = fg_Move(*_p); (++_p, --*_pp, *_p) = fg_Move(*_p); (++_p, --_r, *_p) = fg_Move(*_p); } // W W W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:132: warning: the target is moved into itself
void w34(int _i, int &_r) { CS x[4]; (++_i, --*g_pi, x[_i]) = fg_Move(x[_i]); (++_i, --_r, x[_i]) = fg_Move(x[_i]); (++_i, fg_SetI(&_i), x[_i]) = fg_Move(x[_i]); } // W W W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:147: warning: the target is moved into itself
void w35(CR &_a, CR &_b) { (++_a.m_pS, --_b.m_pS, *_a.m_pS) = fg_Move(*_a.m_pS); (++_a.m_pS, --_b.m_pNext, *_a.m_pS) = fg_Move(*_a.m_pS); } // W, and right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:120: warning: the target is moved into itself
void w36(CSp _p) { (g_sp = _p, *g_pSp = CSp(), _p) = fg_Move(_p->m_pShared); } void w37(CSp _p) { (g_sp = _p, fg_Any(), _p) = fg_Move(_p->m_pShared); } // W W what keeps it can be dropped
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:127: warning: the source of this move is in what the target owns
void w38(CSp &_r) { (g_sp = _r, _r) = fg_Move(_r->m_pShared); } void w39(CUp _p) { (fg_Take(_p), _p) = fg_Move(_p->m_pNext); } // W W it can be g_sp itself; it needn't be taken
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: the source of this move is in what the target owns
// CHECK-MESSAGES: :[[@LINE-2]]:104: warning: the source of this move is in what the target owns
void w40(int _i, int _n) { CS x[4]; (++_i, --_n, fg_Any(), x[_i]) = fg_Move(x[_i]); } // right, reported on purpose
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: the target is moved into itself

// The seven forms that the last attempt lost.
union CPu { CS *m_p; CS *m_q; }; struct CBack { void f_Back() const; }; struct CTick { CTick(); }; struct CSink { CSink &operator = (CUp &&); }; extern CS *g_pS; extern CBack g_Back; extern CSink g_Sink;
void x01(unsigned char _i) { CS x[256]; (_i += 256, x[_i]) = fg_Move(x[_i]); } // W the index wraps
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: the target is moved into itself
void x02(CPu _u) { (++_u.m_p, --_u.m_q, *_u.m_p) = fg_Move(*_u.m_p); } // W two members of a union
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: the target is moved into itself
void x03() { (++g_pS, g_Back.f_Back(), *g_pS) = fg_Move(*g_pS); (++g_pS, CTick(), *g_pS) = fg_Move(*g_pS); (++g_pS, new CTick, *g_pS) = fg_Move(*g_pS); } // W W W a const member function, a constructor, `new`
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: the target is moved into itself
// CHECK-MESSAGES: :[[@LINE-3]]:137: warning: the target is moved into itself
void x04(CS *_p) { (++_p, __atomic_fetch_sub(&_p, sizeof(CS), 5), *_p) = fg_Move(*_p); } // W an atomic builtin
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: the target is moved into itself
void x05(int _i, unsigned *_pu) { CS x[4]; (++_i, --*_pu, x[_i]) = fg_Move(x[_i]); } // W by a pointer to another type
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: the target is moved into itself
void x06(CS *_p) { auto fBack = [&] { --_p; }; auto f = [&] { (++_p, fBack(), *_p) = fg_Move(*_p); }; f(); } // W a closure in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: the target is moved into itself
void x07(CUp _p) { (g_Sink = fg_Move(_p), _p) = fg_Move(_p->m_pNext); } // W where what takes it is no owner
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: the source of this move is in what the target owns
