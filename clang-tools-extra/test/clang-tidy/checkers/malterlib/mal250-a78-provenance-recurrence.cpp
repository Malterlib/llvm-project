// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 78, item 1 (K1 of the sanitizer run of 69a01d581e34): a slot taken as the link whose member it is
// (`reinterpret_cast<CLink *>(&_pSlot)->m_p0`) and descended in a loop is a recurrence of the link's class within one
// level of what the walk of provenance takes: one node of the recurring structure stands for every node (ValueFlow's
// collapseRecurrences). Before, each turn of the loop was a way one member longer, never one told before: the check
// took gigabytes in a second and never ended (the five lines of f_Walk1, at the default). Now each ends in a few
// hundredths of a second (measured: 0.04 s user, 31 MB); a walk that still runs out of the work it may do refuses its root.

struct CLink { CLink *m_p0; CLink *m_p1; CLink *m_p2; CLink *m_p3; };
CLink **fg_Descend(CLink *&_pSlot) { return &reinterpret_cast<CLink *>(&_pSlot)->m_p0; }
void fg_Walk1(CLink **_ppSlot, int _n) { // C
	while (_n--)
		_ppSlot = fg_Descend(*_ppSlot);
}

// Four members, in any order: still one node.
CLink **fg_Descend1(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p1; }
CLink **fg_Descend2(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p2; }
CLink **fg_Descend3(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p3; }
void fg_Walk4(CLink **_ppSlot, int _n) { // C
	for (int i = 0; i < _n; ++i)
		switch (i % 4) {
		case 0: _ppSlot = fg_Descend(*_ppSlot); break;
		case 1: _ppSlot = fg_Descend1(*_ppSlot); break;
		case 2: _ppSlot = fg_Descend2(*_ppSlot); break;
		case 3: _ppSlot = fg_Descend3(*_ppSlot); break;
		}
}

// The check still follows what flows through such a walk: thread-local data's address stored in a global after it.
thread_local CLink t_Root;
CLink **g_ppKept;
void fg_Keep(int _n) {
	CLink **ppSlot = &t_Root.m_p0;
	while (_n--)
		ppSlot = fg_Descend(*ppSlot);
	g_ppKept = ppSlot; // W
	// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a pointer to thread-local data is stored in {{.*}}
}
