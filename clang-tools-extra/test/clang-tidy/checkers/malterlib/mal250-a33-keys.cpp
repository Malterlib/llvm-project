// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 33, item 1 (CONTRACTS.md §2.3 "Usability on real actors", P1a and P1b; the new engine only).
// P1a: a string is plain data: the type summary reads what a collection holds from the aliases it declares under the
// standard library's spellings and Malterlib's (ElementTypeAliases: `value_type`, `mapped_type`, `element_type`,
// `CData`, `CValue`, `CChar`; KeyTypeAliases: `key_type`, `CKey`), and the framework's TCStr declares
// `using CChar = ...;`; an argument of a call on an annotated collection "can carry entries" when it can give back an
// element (§3.4 canGiveBack), not when it can refer to something (it was canReferBack, which a string's buffer pointer
// fails). What an owner of OwnerTypes or NodeStableContainers declares it holds is a TRUST, in either spelling alike:
// one whose alias says plain data but which keeps an element pointer in a member or through a traits-named parameter
// is taken at its word (f_Premises; stated; the old engine reports it).
// P1b: a key of plain data unrelated to the element, bound to a reference to non-const (`K &`, `K &&` of a forwarding
// reference), is a key (disagreement 9 settled as the text has it); a reference to a pointer to the element
// (`T *&`) is still judged as an element.
// The wrong programs the caution existed for stay reported by both engines: a key holding a pointer to the element,
// an owning pointer to the element, an owner of element pointers, a string class the options don't name `string`
// whose traits hold an element pointer, a pointer key, a second argument related to the element.
#include "malterlib-actor-phase.h"

namespace NA33
{
	// As the framework's string template: its only template argument a traits class (a policy by its name), its
	// buffer a pointer, what it holds declared by `CChar`. The traits named CStrTraits_CStr* make it an owner
	// (OwnerTypes 'TCStr<CStrTraits_CStr*>=sharedbuffer'); others don't.
	struct CEntry;
	struct CStrTraits_CStr { using CHidden = int; };
	struct CStrTraits_CStrEntry { using CHidden = CEntry *; }; // an owner by its name (OwnerTypes): the trust
	struct CStrTraitsEntry { using CHidden = CEntry *; }; // not an owner: walked by its members
	template <typename t_CTraits>
	struct TCStr
	{
		using CChar = char;
		TCStr();
		TCStr(char const *);
		char *m_pData = nullptr;
		typename t_CTraits::CHidden m_Hidden{};
	};
	using CStr = TCStr<CStrTraits_CStr>;
	using CUntoldStr = TCStr<CStrTraitsEntry>;
	using CLyingStr = TCStr<CStrTraits_CStrEntry>;

	struct CEntry { int m_Value = 0; };
	// Owners by name (OwnerTypes TCVector=buffer) declaring plain elements in each spelling while they keep an element
	// pointer: in a member (std / Malterlib), or through a traits-named parameter (std / Malterlib).
	struct CTraitsWithEntry { using CHidden = CEntry *; };
	template <typename t_CData, int t_Spelling, typename t_CTraits = void>
	struct TCVector;
	template <> struct TCVector<int, 0> { using value_type = int; CEntry *m_pKept = nullptr; };
	template <> struct TCVector<int, 1> { using CData = int; CEntry *m_pKept = nullptr; };
	template <typename t_CTraits> struct TCVector<int, 2, t_CTraits> { using value_type = int; typename t_CTraits::CHidden m_Hidden{}; };
	template <typename t_CTraits> struct TCVector<int, 3, t_CTraits> { using CData = int; typename t_CTraits::CHidden m_Hidden{}; };
	// The same classes not owners (not of OwnerTypes): walked by their members in either spelling.
	template <typename t_CData, int t_Spelling> struct TCNotOwner;
	template <> struct TCNotOwner<int, 0> { using value_type = int; CEntry *m_pKept = nullptr; };
	template <> struct TCNotOwner<int, 1> { using CData = int; CEntry *m_pKept = nullptr; };
	// Owners whose alias says what they hold: plain data in each spelling.
	template <> struct TCVector<int, 4> { using value_type = int; int *m_pData = nullptr; };
	template <> struct TCVector<int, 5> { using CData = int; int *m_pData = nullptr; };
	struct CHint { CEntry *m_pEntry = nullptr; };
	struct CNameKey { CStr m_Name; int m_iSequence = 0; };
	struct CHintKey { CStr m_Name; CEntry *m_pHint = nullptr; };
	enum class EKind { A, B };
	struct CPlainKey { int m_A; EKind m_K; };

	// Member: a pool whose accessors take keys (the real TCMap's by forwarding reference).
	template <typename T>
	struct TCPool
	{
		using value_type = T;
		template <typename K> T *f_FindEqual(K &&_Key);
		T *f_FindByCookie(CHint const *_pCookie);
		T *f_FindByHint(CHint const &_Hint);
		T *f_FindByHintRef(CHint &_Hint);
		T *f_FindOr(int &_Key, T &_Default);
	};
	// A pointer-form collection keyed like a map, and an intrusive-form one.
	template <typename K, typename T>
	struct TCKeyedPointers
	{
		using value_type = T *;
		template <typename tf_CKey> bool f_Remove(tf_CKey &&_Key);
		template <typename tf_CKey> bool f_RemoveConst(tf_CKey const &_Key);
	};
	template <typename T>
	struct DMibIntrusiveCollection TCKeyedFree
	{
		using value_type = T;
		template <typename tf_CKey> T *f_RemoveBy(tf_CKey &&_Key);
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
		DMibActorEntriesOf(mp_Pool) TCKeyedPointers<CStr, CEntry> mp_ByName;
		DMibActorEntriesOf(mp_Pool) TCKeyedFree<CEntry> mp_Free;
		DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;

		// P1a, the argument routine of a call on an annotated collection.
		void f_StringKeys(CStr const &_Name, CStr &_Mutable, CNameKey const &_Key)
		{
			mp_ByName.f_RemoveConst(_Name); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(_Name); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_Key); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(_Mutable); // C (P1a and P1b)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(CStr("x")); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_Free.f_RemoveBy(_Name); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
		}
		void f_StringKeysWrong(CHintKey const &_HintKey, NMib::NStorage::TCSharedPointer<CEntry> const &_pShared,
			NMib::NContainer::TCVector<CEntry *> const &_Pointers, CUntoldStr const &_Untold)
		{
			mp_ByName.f_RemoveConst(_HintKey); // W: holds a pointer to the element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_pShared); // W: an owning pointer to the element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_Pointers); // W: an owner of element pointers
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_Untold); // W: a string that isn't an owner, its traits hold an element pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_Free.f_RemoveBy(_HintKey); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
		}

		// P1b: plain keys bound to a reference to non-const.
		void f_PlainKeys(int _i, CPlainKey &_Key)
		{
			mp_ByName.f_Remove(_i); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(3); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(NMib::fg_Move(_i)); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(_Key); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(CPlainKey{}); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(nullptr); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(EKind::A); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_Free.f_RemoveBy(_Key); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
		}
		void f_PlainKeysWrong(CEntry *_pForeign, CHint &_Hint, CEntry &_Foreign)
		{
			mp_ByName.f_Remove(_pForeign); // W: a reference to a pointer to the element is judged as an element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(_Hint); // W: holds a pointer to the element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_Remove(_Foreign); // W: an element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_Free.f_RemoveBy(_pForeign); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
		}

		// The premises. P1b: what a callee can write into a plain key is plain data: a pointer made from it again (an
		// integer converted back, bytes copied) is no entry. P1a: an owner holds what its alias says, in either
		// spelling alike: one whose alias says plain data but which keeps an element pointer in a member or through a
		// traits-named parameter is taken at its word (stated; the old engine reports each).
		void f_Premises(CLyingStr const &_Lying)
		{
			unsigned long Bits = 0;
			mp_ByName.f_Remove(Bits); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_pCur = reinterpret_cast<CEntry *>(Bits); // W: a pointer made from an integer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			char Bytes[sizeof(CEntry *)] = {};
			mp_ByName.f_Remove(Bytes); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			CEntry *pFromBytes = nullptr;
			__builtin_memcpy(&pFromBytes, Bytes, sizeof(pFromBytes));
			mp_pCur = pFromBytes; // W: a pointer copied from bytes
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_ByName.f_RemoveConst(_Lying); // W-old (the stated trust)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Lying); // W-old (the stated trust)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
		void f_SpellingsTrust(TCVector<int, 0> const &_StdMember, TCVector<int, 1> const &_MalterlibMember,
			TCVector<int, 2, CTraitsWithEntry> const &_StdTraits, TCVector<int, 3, CTraitsWithEntry> const &_MalterlibTraits)
		{
			mp_ByName.f_RemoveConst(_StdMember); // W-old (the stated trust)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_MalterlibMember); // W-old (the stated trust)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_StdTraits); // W-old (the stated trust)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_MalterlibTraits); // W-old (the stated trust)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_StdMember); // W-none (the stated trust; the old engine is silent too)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_MalterlibMember); // W-none (the stated trust; the old engine is silent too)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_StdTraits); // W-old (the stated trust)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_MalterlibTraits); // W-old (the stated trust)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
		void f_SpellingsNotOwner(TCNotOwner<int, 0> const &_Std, TCNotOwner<int, 1> const &_Malterlib)
		{
			mp_ByName.f_RemoveConst(_Std); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_Malterlib); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Std); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Malterlib); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
		void f_SpellingsPlain(TCVector<int, 4> const &_Std, TCVector<int, 5> const &_Malterlib)
		{
			mp_ByName.f_RemoveConst(_Std); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_ByName.f_RemoveConst(_Malterlib); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'mp_ByName' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Std); // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Malterlib); // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
		}

		// The accessor credit (Member's accessors): the wrong programs it refuses stay reported.
		void f_Accessors(CStr const &_Name, CStr &_Mutable, int _i)
		{
			mp_pCur = mp_Pool.f_FindEqual(_Name); // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Mutable); // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<NA33::TCStr<NA{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<NA33::TCStr<NA{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_i); // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<int &>', where{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<int &>', where{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
		void f_AccessorsWrong(CHint const *_pCookie, CHint const &_Hint, CHint &_HintRef, CUntoldStr const &_Untold,
			CHintKey const &_HintKey, int _i, CEntry &_Other)
		{
			mp_pCur = mp_Pool.f_FindByCookie(_pCookie); // W: a pointer key
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByCookie', where the{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByCookie', where the{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindByHint(_Hint); // W: a key holding an element pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByHint', where the c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByHint', where the c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindByHintRef(_HintRef); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByHintRef', where th{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindByHintRef', where th{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_Untold); // W: a string that isn't an owner, its traits hold an element pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::TC{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindEqual(_HintKey); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::CH{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindEqual<const NA33::CH{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_pCur = mp_Pool.f_FindOr(_i, _Other); // W: a second argument related to the element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_FindOr', where the check{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_Pool' is given away here, to 'f_FindOr', where the check{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
	};
}
