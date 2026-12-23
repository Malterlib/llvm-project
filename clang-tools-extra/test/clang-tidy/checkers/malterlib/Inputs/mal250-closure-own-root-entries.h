#pragma once
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
namespace std { template <typename T> void swap(T &, T &); }
using namespace NMib::NConcurrency; using namespace NMib;
using NMib::NStr::CStr;
using CMap = NMib::NContainer::TCMap<int, int>;
using CKeyMap = NMib::NContainer::TCMap<CStr, int>;
namespace NMib::NCryptography { template <typename T> int fg_RandomID(T &, int); }
template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; };
TCFuture<int> fg_Work(); void fg_May(); void fg_Change(CStr &o_K); void fg_Keep(CStr &); void fg_KeepP(CStr *); void fg_Take(CStr); void fg_Read(CStr const &);
bool fg_B(); CStr fg_AnyKey(); template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
#define PH DMibActorPhase(Destroy) void
#define DE DMibActorEntries(Destroy)
