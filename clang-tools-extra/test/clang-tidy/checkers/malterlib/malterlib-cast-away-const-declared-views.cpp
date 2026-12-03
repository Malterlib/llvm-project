// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Decision 9 (CONTRACTS §2.12), premise P7: a store into a pointer or integer
// declared DMibCastsAwayConst is judged where it is written as a store, so a
// view of it without const (a reference to non-const bound to it, its
// address, a cast that takes the const of a view of it away) is reported
// where it is formed, unless consumed (2.2's closed list).
#include "malterlib-cast-away-const.h"

void fg_Slot(CEntry const *&_rp);
void fg_SlotPointer(CEntry const **_pp);
void fg_ReadSlot(CEntry const *const &_rp);
void fg_ReadSlotPointer(CEntry const *const *_pp);
void fg_ChangeSlot(DMibCastsAwayConst CEntry const *const &_rp);
inline int fg_Nothing() { return 0; }

struct CHolder
{
	void f_Views()
	{
		m_pEntry = &g_Entry; // C a direct store, judged
		m_pEntry = &gc_Entry; // W judged: a const object
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
		(m_pEntry) = &g_Entry; // C direct through parentheses
		++m_pEntry; // C a step of itself
		CEntry const *&rSlot = m_pEntry; // W a reference to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		rSlot = &gc_Entry;
		fg_Slot(m_pEntry); // W given to a reference to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		fg_SlotPointer(&m_pEntry); // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		CEntry const *pOther = &g_Entry;
		std::swap(m_pEntry, pOther); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		CEntry const **ppKept = std::addressof(m_pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		*&m_pEntry = &g_Entry; // W not a direct store
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		(fg_Nothing(), m_pEntry) = &g_Entry; // C a direct store through a comma, judged
		(fg_Nothing(), m_pEntry) = &gc_Entry; // W judged: a const object
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
		const_cast<CEntry const *&>(std::as_const(m_pEntry)) = &gc_Entry; // W a cast makes the view
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		fg_RemoveQualifiers(std::as_const(m_pEntry)) = &g_Entry; // W so does a cast helper
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		fg_ChangeSlot(m_pEntry); // W given to be changed
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
		(void)rSlot, (void)ppKept;
	}
	void f_Consumed()
	{
		CEntry const *pLoaded = m_pEntry; // C loaded
		int Value = m_pEntry->m_Value; // C
		CEntry const *const &rRead = m_pEntry; // C a reference to const
		fg_ReadSlot(m_pEntry); // C
		fg_ReadSlotPointer(&m_pEntry); // C its address made const again
		CEntry const *const *ppRead = std::addressof(m_pEntry); // C
		if (&m_pEntry == nullptr) {} // C compared
		(void)&m_pEntry; // C discarded
		CEntry const *pMoved = fg_Move(m_pEntry); // C loaded
		CEntry const *pRead = const_cast<CEntry const *&>(std::as_const(m_pEntry)); // C the cast's view only loaded
		[&] { m_pEntry = &g_Entry; }(); // C a direct store in a lambda
		[&] { m_pEntry = &gc_Entry; }(); // W judged in the lambda
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
		(void)sizeof(&m_pEntry); // C unevaluated
		(void)pLoaded, (void)Value, (void)rRead, (void)ppRead, (void)pMoved, (void)pRead;
	}
	void f_Integer()
	{
		m_Bits = (umint)&g_Entry; // C
		m_Bits |= 1; // C a step of itself
		umint *pBits = &m_Bits; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
		umint &rBits = m_Bits; // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
		umint const &rRead = m_Bits; // C
		umint Copy = m_Bits; // C
		const_cast<umint &>(std::as_const(m_Bits)) = 0; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
		(void)pBits, (void)rBits, (void)rRead, (void)Copy;
	}
	void f_Plain()
	{
		CEntry const *&rSlot = m_pPlain; // C not declared so: nothing is judged at its stores
		const_cast<CEntry const *&>(std::as_const(m_pPlain)) = &g_Entry; // C its own place
		(void)rSlot;
	}
	DMibCastsAwayConst CEntry const *m_pEntry = &g_Entry;
	DMibCastsAwayConst umint m_Bits = 0;
	CEntry const *m_pPlain = &g_Entry;
};

// A parameter, a variable, a member of another object.
DMibCastsAwayConst inline CEntry const *g_pEntry = &g_Entry;
void fg_Others(DMibCastsAwayConst CEntry const *_pEntry, CHolder *_pHolder)
{
	fg_Slot(_pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through w{{.*}}
	fg_Slot(g_pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'g_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
	fg_Slot(_pHolder->m_pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
	_pHolder->m_pEntry = _pEntry; // C a direct store of what is declared so
	[&] { _pEntry = &g_Entry; }(); // C captured by reference: its stores in the lambda are direct
	[&rCaptured = _pEntry] { rCaptured = &gc_Entry; }(); // W an init-capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through w{{.*}}
	DMibCastsAwayConst CEntry const *const pLocal = &g_Entry;
	fg_SlotPointer(const_cast<CEntry const **>(&pLocal)); // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: const is taken away here from 'pLocal', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
}

// Level two through the declared slot: a load consumes level one, the second
// level is covered by its declaration.
void fg_LevelTwo()
{
	*const_cast<CEntry *>(*const_cast<CEntry const **>(static_cast<CEntry const *const *>(&g_pEntry))) = CEntry(); // C
	*const_cast<CEntry **>(static_cast<CEntry const *const *>(&g_pEntry)) = &g_Entry; // W level one, the slot, stored into
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'g_pEntry' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
}

// In a template: judged per instantiation, reported once where it is written.
template <typename tf_CType>
struct TCHolder
{
	void f_Bind() { tf_CType const *&rSlot = m_pValue; (void)rSlot; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_pValue' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through {{.*}}
	DMibCastsAwayConst tf_CType const *m_pValue = nullptr;
};
template struct TCHolder<CEntry>;
