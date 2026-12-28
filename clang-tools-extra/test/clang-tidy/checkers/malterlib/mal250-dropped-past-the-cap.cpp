// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// More than 64 locals come to two pointers that are handed round a loop. What the target cap cuts of a value comes back,
// up to the cap, with the next pass over the same state, so how often blocks are taken shows: a root in which a local that
// has ended leaves the state, and the cap cuts, is solved with it in the state (R454, step 1). Which of the locals are
// reported depends on that; each of these can be what is returned.
#include "malterlib-actor-phase.h"
struct CN { int m_n = 0; CN *m_pNext = nullptr; CN(); ~CN(); void f_Init(); }; struct CX {};
bool fg_B(); bool fg_N() noexcept; void fg_May(); CN *fg_New(); extern CN *g_pN; extern CN const *g_pC; CN *fg_Same(DMibReturnsPart() CN *_p);
template <typename T> struct TCBx { DMibReturnsPart() T *f_Get(); DMibReturnsPart() T const *f_GetC() const; T *m_pT; };
struct CAct : CPhaseActor { DMibSetInConstructor TCBx<CN> mp_F; TCBx<CN> mp_P;
CN *f2()
{
	CN v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v32, v33, v34, v35, v36, v37, v38, v39, v40, v41, v42, v43, v44, v45, v46, v47, v48, v49, v50, v51, v52, v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, v63, v64, v65, v66, v67, v68, v69, v70, v71, v72, v73, v74, v75, v76, v77, v78, v79, v80, v81, v82, v83, v84, v85, v86, v87, v88, v89, v90, v91, v92, v93, v94, v95, v96, v97, v98, v99;
	CN *p0 = nullptr;
	CN *p1 = mp_F.f_Get();
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_F' is declared to change only while its object is made
	CN *p2 = nullptr;
	if (fg_B()) p0 = &v79;
	if (fg_B()) p1 = &v48;
	if (fg_B()) p0 = &v90;
	if (fg_B()) p0 = &v95;
	if (fg_B()) p1 = &v78;
	if (fg_B()) p0 = &v89;
	if (fg_B()) p1 = &v98;
	if (fg_B()) p0 = &v32;
	if (fg_B()) p1 = &v27;
	if (fg_B()) p0 = &v10;
	if (fg_B()) p1 = &v14;
	if (fg_B()) p0 = &v74;
	if (fg_B()) p1 = &v51;
	if (fg_B()) p0 = &v93;
	if (fg_B()) p1 = &v75;
	if (fg_B()) p0 = &v61;
	if (fg_B()) p1 = &v66;
	if (fg_B()) p0 = &v92;
	if (fg_B()) p1 = &v44;
	if (fg_B()) p0 = &v73;
	if (fg_B()) p1 = &v87;
	if (fg_B()) p0 = &v41;
	if (fg_B()) p1 = &v56;
	if (fg_B()) p0 = &v26;
	if (fg_B()) p1 = &v28;
	if (fg_B()) p0 = &v31;
	if (fg_B()) p1 = &v72;
	if (fg_B()) p0 = &v9;
	if (fg_B()) p1 = &v33;
	if (fg_B()) p0 = &v15;
	if (fg_B()) p1 = &v97;
	if (fg_B()) p0 = &v59;
	if (fg_B()) p1 = &v64;
	if (fg_B()) p0 = &v91;
	if (fg_B()) p1 = &v99;
	if (fg_B()) p0 = &v55;
	if (fg_B()) p1 = &v45;
	if (fg_B()) p0 = &v19;
	if (fg_B()) p1 = &v68;
	if (fg_B()) p0 = &v3;
	if (fg_B()) p1 = &v7;
	if (fg_B()) p0 = &v71;
	if (fg_B()) p1 = &v53;
	if (fg_B()) p0 = &v57;
	if (fg_B()) p1 = &v62;
	if (fg_B()) p0 = &v5;
	if (fg_B()) p1 = &v38;
	if (fg_B()) p0 = &v25;
	if (fg_B()) p1 = &v70;
	if (fg_B()) p0 = &v82;
	if (fg_B()) p1 = &v20;
	if (fg_B()) p0 = &v40;
	if (fg_B()) p1 = &v4;
	if (fg_B()) p0 = &v96;
	if (fg_B()) p1 = &v29;
	if (fg_B()) p0 = &v80;
	if (fg_B()) p1 = &v6;
	if (fg_B()) p0 = &v85;
	while (fg_B())
	{
		if (fg_B()) p1 = &v34;
		if (fg_B()) p1 = &v84;
		if (fg_B()) p1 = &v35;
		if (fg_B()) p1 = &v47;
		if (fg_B()) p1 = &v83;
		if (fg_B()) p1 = &v37;
		if (fg_B()) p0 = p1;
		if (fg_B()) p2 = p0;
	}
	while (fg_B())
	{
		if (fg_B()) p0 = p1;
		if (fg_B()) p1 = p2;
			if (fg_B()) p2 = fg_B() ? p1 : p0;
			if (fg_B()) p1 = p1->m_pNext;
				{ CN *x9 = p2;  if (fg_B()) p0 = x9; }
		try { fg_May(); fg_May(); } catch (CX const &) { p0 = p2; }
	}
	if (p0) p0->f_Init();
	return p0;
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'v14' ends with its scope
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: 'v20' ends with its scope
// CHECK-MESSAGES: :[[@LINE-3]]:9: warning: 'v27' ends with its scope
// CHECK-MESSAGES: :[[@LINE-4]]:9: warning: 'v28' ends with its scope
// CHECK-MESSAGES: :[[@LINE-5]]:9: warning: 'v29' ends with its scope
// CHECK-MESSAGES: :[[@LINE-6]]:9: warning: 'v33' ends with its scope
// CHECK-MESSAGES: :[[@LINE-7]]:9: warning: 'v34' ends with its scope
// CHECK-MESSAGES: :[[@LINE-8]]:9: warning: 'v35' ends with its scope
// CHECK-MESSAGES: :[[@LINE-9]]:9: warning: 'v37' ends with its scope
// CHECK-MESSAGES: :[[@LINE-10]]:9: warning: 'v38' ends with its scope
// CHECK-MESSAGES: :[[@LINE-11]]:9: warning: 'v4' ends with its scope
// CHECK-MESSAGES: :[[@LINE-12]]:9: warning: 'v44' ends with its scope
// CHECK-MESSAGES: :[[@LINE-13]]:9: warning: 'v45' ends with its scope
// CHECK-MESSAGES: :[[@LINE-14]]:9: warning: 'v47' ends with its scope
// CHECK-MESSAGES: :[[@LINE-15]]:9: warning: 'v48' ends with its scope
// CHECK-MESSAGES: :[[@LINE-16]]:9: warning: 'v51' ends with its scope
// CHECK-MESSAGES: :[[@LINE-17]]:9: warning: 'v53' ends with its scope
// CHECK-MESSAGES: :[[@LINE-18]]:9: warning: 'v56' ends with its scope
// CHECK-MESSAGES: :[[@LINE-19]]:9: warning: 'v6' ends with its scope
// CHECK-MESSAGES: :[[@LINE-20]]:9: warning: 'v62' ends with its scope
// CHECK-MESSAGES: :[[@LINE-21]]:9: warning: 'v64' ends with its scope
// CHECK-MESSAGES: :[[@LINE-22]]:9: warning: 'v66' ends with its scope
// CHECK-MESSAGES: :[[@LINE-23]]:9: warning: 'v68' ends with its scope
// CHECK-MESSAGES: :[[@LINE-24]]:9: warning: 'v7' ends with its scope
// CHECK-MESSAGES: :[[@LINE-25]]:9: warning: 'v70' ends with its scope
// CHECK-MESSAGES: :[[@LINE-26]]:9: warning: 'v72' ends with its scope
// CHECK-MESSAGES: :[[@LINE-27]]:9: warning: 'v75' ends with its scope
// CHECK-MESSAGES: :[[@LINE-28]]:9: warning: 'v78' ends with its scope
// CHECK-MESSAGES: :[[@LINE-29]]:9: warning: 'v83' ends with its scope
// CHECK-MESSAGES: :[[@LINE-30]]:9: warning: 'v84' ends with its scope
// CHECK-MESSAGES: :[[@LINE-31]]:9: warning: 'v87' ends with its scope
// CHECK-MESSAGES: :[[@LINE-32]]:9: warning: 'v97' ends with its scope
// CHECK-MESSAGES: :[[@LINE-33]]:9: warning: 'v98' ends with its scope
// CHECK-MESSAGES: :[[@LINE-34]]:9: warning: 'v99' ends with its scope
}
};
