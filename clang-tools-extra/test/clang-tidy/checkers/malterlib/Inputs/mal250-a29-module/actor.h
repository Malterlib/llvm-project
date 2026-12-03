#pragma once
// Assignment 29 (the third audit of DMibActorEntriesOf, its part 3 (a)): the annotated declarations only in a
// precompiled header or a clang module (mal250-a29-pch-module.cpp).
#include "mal250-a29-h3.h"
typedef char const *TVS;
inline constexpr char gc_CS = 'x';
DMibStaticStorage TVS g_ps = &gc_CS;
struct CPApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TIC mp_Free;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	CEntry *mp_pOther = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *fp_First();
	void fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	void f01(); void f02(); void f03(); void f04(); void f05(); void f06() const; void f07(); void f08(); void f09(); void f10();
	void c01(); void c02(); void c03();
	// An inline bug in the header.
	void fh() { mp_pCur = &g_Foreign; }
};
