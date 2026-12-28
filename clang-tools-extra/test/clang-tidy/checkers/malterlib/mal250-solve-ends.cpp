// RUN: %python -c "import subprocess, sys; sys.exit(subprocess.run(sys.argv[1:], timeout=60).returncode)" clang-tidy %s '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not=warning:
// RUN: %python -c "import subprocess, sys; sys.exit(subprocess.run(sys.argv[1:], timeout=60).returncode)" clang-tidy %s '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not=warning: --check-prefix=CHECK-ON

// More than 64 locals come together in a pointer in a loop. The target cap cuts them to what can't be told, the next
// pass brings the same ones again, they are cut again: this solve went round without end. Once it is where it was, what
// is cut stays cut, and it ends. What the pointer holds can't be told then, so nothing is said of those locals; what is
// stored into it in a handler is told where it is stored, and is a true report: 'l' ends before 'p1'.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CV { int m_n = 0; CV *m_pN = nullptr; ~CV(); void f_Set(); void f_Look() const; }; struct CP { CV *m_p; CV *m_q; }; struct CX {};
bool fg_B(); bool fg_N() noexcept; int fg_I(); CV *fg_Ptr(); CV *fg_PtrN() noexcept; void fg_Und(CV *_p); void fg_Seat(CV *&_p); CV *fg_Same(DMibReturnsPart() CV *_p); extern CV *g_pV; TCFuture<int> fg_Suspend();
template <typename T> struct TCB { DMibReturnsPart() T *f_Get(); DMibReturnsPart() T const *f_GetC() const; }; template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
struct CA : CPhaseActor { DMibSetInConstructor TCB<CV> mp_F; TCB<CV> mp_P; CV mp_V; CV *mp_pV;
int f0(CV *_a0, CV *_a1)
{ int s = 0;
CV v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v32, v33, v34, v35, v36, v37, v38, v39, v40, v41, v42, v43, v44, v45, v46, v47, v48, v49, v50, v51, v52, v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, v63, v64, v65, v66, v67, v68, v69, v70, v71, v72, v73, v74, v75, v76, v77, v78, v79, v80, v81, v82, v83, v84, v85, v86, v87, v88;
CV *p0 = &v31;
CV *p1 = fg_Same(&v54);
CV *p2 = mp_F.f_Get();
// CHECK: :[[@LINE-1]]:10: warning: 'mp_F' is declared to change only while its object is made
// CHECK-ON: :[[@LINE-2]]:10: warning: 'mp_F' is declared to change only while its object is made
CV *p5 = &v65;
CV *p8;
if (fg_B()) p1 = &v0;
if (fg_B()) p0 = &v2;
if (fg_B()) p0 = &v4;
if (fg_B()) p0 = &v5;
if (fg_B()) p1 = &v7;
if (fg_B()) p1 = &v8;
if (fg_B()) p1 = &v10;
if (fg_B()) p0 = &v11;
if (fg_B()) p1 = &v12;
if (fg_B()) p1 = &v13;
if (fg_B()) p1 = &v14;
if (fg_B()) p1 = &v15;
if (fg_B()) p1 = &v17;
if (fg_B()) p0 = &v18;
if (fg_B()) p0 = &v19;
if (fg_B()) p1 = &v20;
if (fg_B()) p1 = &v21;
if (fg_B()) p1 = &v22;
if (fg_B()) p0 = &v23;
if (fg_B()) p0 = &v24;
if (fg_B()) p0 = &v26;
if (fg_B()) p0 = &v27;
if (fg_B()) p0 = &v28;
if (fg_B()) p1 = &v29;
if (fg_B()) p0 = &v30;
if (fg_B()) p0 = &v33;
if (fg_B()) p1 = &v34;
if (fg_B()) p1 = &v36;
if (fg_B()) p0 = &v37;
if (fg_B()) p1 = &v39;
if (fg_B()) p1 = &v41;
if (fg_B()) p1 = &v42;
if (fg_B()) p1 = &v43;
if (fg_B()) p0 = &v46;
if (fg_B()) p0 = &v48;
if (fg_B()) p0 = &v50;
if (fg_B()) p1 = &v52;
if (fg_B()) p1 = &v53;
if (fg_B()) p1 = &v55;
if (fg_B()) p1 = &v56;
if (fg_B()) p0 = &v57;
if (fg_B()) p1 = &v58;
if (fg_B()) p0 = &v59;
if (fg_B()) p0 = &v60;
if (fg_B()) p1 = &v62;
if (fg_B()) p0 = &v64;
if (fg_B()) p0 = &v65;
if (fg_B()) p1 = &v66;
if (fg_B()) p1 = &v67;
if (fg_B()) p1 = &v71;
if (fg_B()) p1 = &v72;
if (fg_B()) p1 = &v73;
if (fg_B()) p0 = &v74;
if (fg_B()) p1 = &v75;
if (fg_B()) p1 = &v76;
if (fg_B()) p0 = &v77;
if (fg_B()) p1 = &v78;
if (fg_B()) p0 = &v79;
if (fg_B()) p0 = &v81;
if (fg_B()) p0 = &v84;
if (fg_B()) p0 = &v85;
if (fg_B()) p0 = &v86;
while (fg_B()) {
	if (fg_B()) p1 = p0;
	fg_In([&] {
		try {
			fg_Und(p1);
			p5 = p8;
		} catch (CX const &) {
			{ CV l; CV *q = p0; p1 = q; p1 = &l; }
// CHECK-ON: :[[@LINE-1]]:37: warning: 'l' ends with its scope, but what refers to it is kept here in 'p1'
		}
	});
}
return s; }
};
