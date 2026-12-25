// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

#include "malterlib-actor-phase.h"

// A function of a phase with an explicit object, called directly on the own
// object, and on another.
struct CExplicitObject : CPhaseActor
{
	DMibActorPhase(Destroy) void f_Clear(this CExplicitObject &_This)
	{
	}

	DMibActorPhase(Destroy) void f_Stop()
	{
		f_Clear();
	}

	DMibActorPhase(Destroy) void f_StopOther(CExplicitObject &_Other)
	{
		_Other.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Clear' runs only in the Destroy phase of its actor, but i{{.*}}
	}
};

namespace NRound175 {
// An operator with an explicit object that is a reference to const doesn't
// remove entries.
struct CSet {
  CSet operator&(this CSet const &_Self, CSet const &_Other) { return {}; }
  CSet &operator-=(this CSet &_Self, CSet const &_Other) { return _Self; }
};
struct CApp : CActor {
  DMibActorEntries(Destroy) CSet mp_Items;
  CSet f_Intersection(CSet const &_Other) { return mp_Items & _Other; }
  void f_Subtract(CSet const &_Other) { mp_Items -= _Other; }
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-=' here without the authority of those phases on its own object (names rule N1a)
};
}

namespace NRound200 {
// A member function with an explicit object is like any other: one that
// copies doesn't remove entries, one that removes does, and so does one
// named like it.
struct CSet {
  template <class t_CThis>
  CSet f_Difference(this t_CThis &&_This, CSet const &_Other) {
    return {};
  }
  template <class t_CThis> void f_Clear(this t_CThis &&_This) {}
  template <class t_CThis> int f_Remove(this t_CThis &&_This, int _Key) {
    return _Key;
  }
};
struct CApp : CActor {
  DMibActorEntries(Destroy) CSet mp_Items;
  CSet f_Copy(CSet const &_Other) { return mp_Items.f_Difference(_Other); }
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Items' is declared to lose entries only in Destroy, but 'f_Difference' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
  void f_Clear() { mp_Items.f_Clear(); }
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
  int f_Remove() { return mp_Items.f_Remove(1); }
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
};
}

namespace NRound213 {
// A binary operator that makes a new value, also with an object that isn't
// const, doesn't remove entries.
struct CSet {
  template <class t_CThis>
  CSet f_Difference(this t_CThis &&_This, CSet const &_Other) {
    return {};
  }
  template <class t_CThis>
  CSet operator-(this t_CThis &&_This, CSet const &_Other) {
    return _This.f_Difference(_Other);
  }
  template <class t_CThis>
  CSet &operator-=(this t_CThis &&_This, CSet const &_Other);
};
struct CApp : CActor {
  DMibActorEntries(Destroy) CSet mp_Items;
  CSet f_Remaining(CSet const &_Other) { return mp_Items - _Other; }
  void f_Subtract(CSet const &_Other) { mp_Items -= _Other; }
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-=' here without the authority of those phases on its own object (names rule N1a)
};
}

namespace NRound217 {
struct TCVector {
  void f_SetLen(int);
  int f_GetLen(this TCVector const &_Self);
  // Removes entries through its explicit object.
  int *f_GetArray(this TCVector &_Self, int _Len) {
    _Self.f_SetLen(_Len);
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'f_GetArray' is named by the options' lists as a function that keeps the entries, but its object loses entries by 'f_SetLen' here; declare it DMibRemovesEntries (names rule N1a)
    return nullptr;
  }
  int *f_View(this TCVector &_Self) {
    (void)_Self.f_GetLen();
    return nullptr;
  }
};
struct CApp : CActor {
  DMibActorEntries(Destroy) TCVector mp_Values;
  TCFuture<int> f_Run() {
    mp_Values.f_GetArray(0);
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Values' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_GetArray' here without the authority of those phases on its own object (names rule N1a)
    mp_Values.f_View(); // a non-const member function of a buffer owner (TCVector) that isn't element access: N2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Values' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_View' here without the authority of those phases on its own object (names rule N1a)
    co_return 0;
  }
};
}

namespace NRound227 {
// An operator that makes a new value of what it is given to consume, cast to
// an rvalue, can take its entries, like `TCSet::f_And` does, but not of what
// it copies.
template <class t_CKey>
struct TCSet {
  void f_Clear();
  template <class t_CSelf>
  TCSet operator&(this t_CSelf &&_Self, TCSet const &) {
    if constexpr (__is_rvalue_reference(t_CSelf &&))
      _Self.f_Clear();
    return {};
  }
  TCSet operator|(TCSet const &) &&;
  TCSet operator-(TCSet const &) const &;
};
struct CApp : CActor {
  DMibActorEntries(Destroy) TCSet<int> mp_Items;
  void f_Process(TCSet<int> const &_Other) {
    auto And = static_cast<TCSet<int> &&>(mp_Items) & _Other;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator&' here without the authority of those phases on its own object (names rule N1a)
    auto Or = static_cast<TCSet<int> &&>(mp_Items) | _Other;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator|' here without the authority of those phases on its own object (names rule N1a)
    auto Copied = mp_Items & _Other;
    auto Difference = static_cast<TCSet<int> &&>(mp_Items) - _Other;
  }
};
}

// Round 319: a member function with an explicit object parameter that has a
// const twin, called for what it gives back to read, also as an operator, is
// a read; one without a twin, or whose result is written, is a change.
namespace NRound319 {
struct CBox {
  int &f_Get(this CBox &_Self, int _iIndex);
  int const &f_Get(this CBox const &_Self, int _iIndex);
  int &operator[](this CBox &_Self, int _iIndex);
  int const &operator[](this CBox const &_Self, int _iIndex);
  int &f_Only(this CBox &_Self);
};
struct CApp : CActor {
  DMibSetInConstructor CBox mp_Box;
  int f_Read() { return mp_Box.f_Get(0) + mp_Box[1]; }
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
  void f_Write() { mp_Box.f_Get(0) = 1; }
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
  int f_NoTwin() { return mp_Box.f_Only(); }
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
};
}
