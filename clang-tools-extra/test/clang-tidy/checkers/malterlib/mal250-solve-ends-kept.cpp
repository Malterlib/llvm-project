// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A solve that is not where it was, though every state is: only what objects KEEP still grows. Three pointers with
// together more than 64 locals go round (that alone never ends: mal250-solve-ends.cpp), and 200 objects hand on what the
// first of them keeps, one object a pass. When it comes to the last one, the pointers are given it, are cut for good, and
// the solve ends. Taken for where it was before that, what was cut would stay cut, and the locals that the global keeps
// at the end would not be reported.
#include "malterlib-actor-phase.h"
struct CV { int m_n = 0; CV *m_pN = nullptr; ~CV(); }; bool fg_N() noexcept; void fg_Und(CV *_p) noexcept; extern CV *g_pV;
struct CStrPtr { CStrPtr() noexcept; void f_Set(DMibKeepsArgument CV *_p) noexcept; DMibReturnsPart() CV *f_Get() const noexcept; CV *m_p; };
template <typename T> struct TCB { DMibReturnsPart() T *f_Get(); };
struct CA : CPhaseActor { DMibSetInConstructor TCB<CV> mp_F;
void f0()
{
CV v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v32, v33, v34, v35, v36, v37, v38, v39, v40, v41, v42, v43, v44, v45, v46, v47, v48, v49, v50, v51, v52, v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, v63, v64, v65, v66, v67;
CV x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16, x17, x18, x19, x20, x21, x22, x23, x24, x25, x26, x27, x28, x29, x30, x31, x32, x33, x34, x35, x36, x37, x38, x39, x40, x41, x42, x43, x44, x45, x46, x47, x48, x49, x50, x51, x52, x53, x54, x55, x56, x57, x58, x59;
CV *p0 = &v0;
if (fg_N()) p0 = &v1;
if (fg_N()) p0 = &v2;
if (fg_N()) p0 = &v3;
if (fg_N()) p0 = &v4;
if (fg_N()) p0 = &v5;
if (fg_N()) p0 = &v6;
if (fg_N()) p0 = &v7;
if (fg_N()) p0 = &v8;
if (fg_N()) p0 = &v9;
if (fg_N()) p0 = &v10;
if (fg_N()) p0 = &v11;
if (fg_N()) p0 = &v12;
if (fg_N()) p0 = &v13;
if (fg_N()) p0 = &v14;
if (fg_N()) p0 = &v15;
if (fg_N()) p0 = &v16;
if (fg_N()) p0 = &v17;
if (fg_N()) p0 = &v18;
if (fg_N()) p0 = &v19;
if (fg_N()) p0 = &v20;
if (fg_N()) p0 = &v21;
if (fg_N()) p0 = &v22;
if (fg_N()) p0 = &v23;
if (fg_N()) p0 = &v24;
if (fg_N()) p0 = &v25;
if (fg_N()) p0 = &v26;
if (fg_N()) p0 = &v27;
if (fg_N()) p0 = &v28;
if (fg_N()) p0 = &v29;
if (fg_N()) p0 = &v30;
if (fg_N()) p0 = &v31;
if (fg_N()) p0 = &v32;
if (fg_N()) p0 = &v33;
if (fg_N()) p0 = &v34;
if (fg_N()) p0 = &v35;
if (fg_N()) p0 = &v36;
if (fg_N()) p0 = &v37;
if (fg_N()) p0 = &v38;
if (fg_N()) p0 = &v39;
CV *p1 = &v40;
if (fg_N()) p1 = &v41;
if (fg_N()) p1 = &v42;
if (fg_N()) p1 = &v43;
if (fg_N()) p1 = &v44;
if (fg_N()) p1 = &v45;
if (fg_N()) p1 = &v46;
if (fg_N()) p1 = &v47;
if (fg_N()) p1 = &v48;
if (fg_N()) p1 = &v49;
if (fg_N()) p1 = &v50;
if (fg_N()) p1 = &v51;
if (fg_N()) p1 = &v52;
if (fg_N()) p1 = &v53;
if (fg_N()) p1 = &v54;
if (fg_N()) p1 = &v55;
if (fg_N()) p1 = &v56;
if (fg_N()) p1 = &v57;
if (fg_N()) p1 = &v58;
if (fg_N()) p1 = &v59;
if (fg_N()) p1 = &v60;
if (fg_N()) p1 = &v61;
if (fg_N()) p1 = &v62;
if (fg_N()) p1 = &v63;
if (fg_N()) p1 = &v64;
CV *p2 = &v65;
if (fg_N()) p2 = &v66;
if (fg_N()) p2 = &v67;
CV *q = &x0;
if (fg_N()) q = &x1;
if (fg_N()) q = &x2;
if (fg_N()) q = &x3;
if (fg_N()) q = &x4;
if (fg_N()) q = &x5;
if (fg_N()) q = &x6;
if (fg_N()) q = &x7;
if (fg_N()) q = &x8;
if (fg_N()) q = &x9;
if (fg_N()) q = &x10;
if (fg_N()) q = &x11;
if (fg_N()) q = &x12;
if (fg_N()) q = &x13;
if (fg_N()) q = &x14;
if (fg_N()) q = &x15;
if (fg_N()) q = &x16;
if (fg_N()) q = &x17;
if (fg_N()) q = &x18;
if (fg_N()) q = &x19;
if (fg_N()) q = &x20;
if (fg_N()) q = &x21;
if (fg_N()) q = &x22;
if (fg_N()) q = &x23;
if (fg_N()) q = &x24;
if (fg_N()) q = &x25;
if (fg_N()) q = &x26;
if (fg_N()) q = &x27;
if (fg_N()) q = &x28;
if (fg_N()) q = &x29;
if (fg_N()) q = &x30;
if (fg_N()) q = &x31;
if (fg_N()) q = &x32;
if (fg_N()) q = &x33;
if (fg_N()) q = &x34;
if (fg_N()) q = &x35;
if (fg_N()) q = &x36;
if (fg_N()) q = &x37;
if (fg_N()) q = &x38;
if (fg_N()) q = &x39;
if (fg_N()) q = &x40;
if (fg_N()) q = &x41;
if (fg_N()) q = &x42;
if (fg_N()) q = &x43;
if (fg_N()) q = &x44;
if (fg_N()) q = &x45;
if (fg_N()) q = &x46;
if (fg_N()) q = &x47;
if (fg_N()) q = &x48;
if (fg_N()) q = &x49;
if (fg_N()) q = &x50;
if (fg_N()) q = &x51;
if (fg_N()) q = &x52;
if (fg_N()) q = &x53;
if (fg_N()) q = &x54;
if (fg_N()) q = &x55;
if (fg_N()) q = &x56;
if (fg_N()) q = &x57;
if (fg_N()) q = &x58;
if (fg_N()) q = &x59;
CStrPtr w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23, w24, w25, w26, w27, w28, w29, w30, w31, w32, w33, w34, w35, w36, w37, w38, w39, w40, w41, w42, w43, w44, w45, w46, w47, w48, w49, w50, w51, w52, w53, w54, w55, w56, w57, w58, w59, w60, w61, w62, w63, w64, w65, w66, w67, w68, w69, w70, w71, w72, w73, w74, w75, w76, w77, w78, w79, w80, w81, w82, w83, w84, w85, w86, w87, w88, w89, w90, w91, w92, w93, w94, w95, w96, w97, w98, w99, w100, w101, w102, w103, w104, w105, w106, w107, w108, w109, w110, w111, w112, w113, w114, w115, w116, w117, w118, w119, w120, w121, w122, w123, w124, w125, w126, w127, w128, w129, w130, w131, w132, w133, w134, w135, w136, w137, w138, w139, w140, w141, w142, w143, w144, w145, w146, w147, w148, w149, w150, w151, w152, w153, w154, w155, w156, w157, w158, w159, w160, w161, w162, w163, w164, w165, w166, w167, w168, w169, w170, w171, w172, w173, w174, w175, w176, w177, w178, w179, w180, w181, w182, w183, w184, w185, w186, w187, w188, w189, w190, w191, w192, w193, w194, w195, w196, w197, w198, w199, w200;
while (fg_N()) {
	{ CV *t = p0; p0 = p1; p1 = p2; p2 = t; }
	{ CV *r = w200.f_Get(); if (fg_N()) { p0 = r; p1 = r; p2 = r; } }
	w200 = w199;
	w199 = w198;
	w198 = w197;
	w197 = w196;
	w196 = w195;
	w195 = w194;
	w194 = w193;
	w193 = w192;
	w192 = w191;
	w191 = w190;
	w190 = w189;
	w189 = w188;
	w188 = w187;
	w187 = w186;
	w186 = w185;
	w185 = w184;
	w184 = w183;
	w183 = w182;
	w182 = w181;
	w181 = w180;
	w180 = w179;
	w179 = w178;
	w178 = w177;
	w177 = w176;
	w176 = w175;
	w175 = w174;
	w174 = w173;
	w173 = w172;
	w172 = w171;
	w171 = w170;
	w170 = w169;
	w169 = w168;
	w168 = w167;
	w167 = w166;
	w166 = w165;
	w165 = w164;
	w164 = w163;
	w163 = w162;
	w162 = w161;
	w161 = w160;
	w160 = w159;
	w159 = w158;
	w158 = w157;
	w157 = w156;
	w156 = w155;
	w155 = w154;
	w154 = w153;
	w153 = w152;
	w152 = w151;
	w151 = w150;
	w150 = w149;
	w149 = w148;
	w148 = w147;
	w147 = w146;
	w146 = w145;
	w145 = w144;
	w144 = w143;
	w143 = w142;
	w142 = w141;
	w141 = w140;
	w140 = w139;
	w139 = w138;
	w138 = w137;
	w137 = w136;
	w136 = w135;
	w135 = w134;
	w134 = w133;
	w133 = w132;
	w132 = w131;
	w131 = w130;
	w130 = w129;
	w129 = w128;
	w128 = w127;
	w127 = w126;
	w126 = w125;
	w125 = w124;
	w124 = w123;
	w123 = w122;
	w122 = w121;
	w121 = w120;
	w120 = w119;
	w119 = w118;
	w118 = w117;
	w117 = w116;
	w116 = w115;
	w115 = w114;
	w114 = w113;
	w113 = w112;
	w112 = w111;
	w111 = w110;
	w110 = w109;
	w109 = w108;
	w108 = w107;
	w107 = w106;
	w106 = w105;
	w105 = w104;
	w104 = w103;
	w103 = w102;
	w102 = w101;
	w101 = w100;
	w100 = w99;
	w99 = w98;
	w98 = w97;
	w97 = w96;
	w96 = w95;
	w95 = w94;
	w94 = w93;
	w93 = w92;
	w92 = w91;
	w91 = w90;
	w90 = w89;
	w89 = w88;
	w88 = w87;
	w87 = w86;
	w86 = w85;
	w85 = w84;
	w84 = w83;
	w83 = w82;
	w82 = w81;
	w81 = w80;
	w80 = w79;
	w79 = w78;
	w78 = w77;
	w77 = w76;
	w76 = w75;
	w75 = w74;
	w74 = w73;
	w73 = w72;
	w72 = w71;
	w71 = w70;
	w70 = w69;
	w69 = w68;
	w68 = w67;
	w67 = w66;
	w66 = w65;
	w65 = w64;
	w64 = w63;
	w63 = w62;
	w62 = w61;
	w61 = w60;
	w60 = w59;
	w59 = w58;
	w58 = w57;
	w57 = w56;
	w56 = w55;
	w55 = w54;
	w54 = w53;
	w53 = w52;
	w52 = w51;
	w51 = w50;
	w50 = w49;
	w49 = w48;
	w48 = w47;
	w47 = w46;
	w46 = w45;
	w45 = w44;
	w44 = w43;
	w43 = w42;
	w42 = w41;
	w41 = w40;
	w40 = w39;
	w39 = w38;
	w38 = w37;
	w37 = w36;
	w36 = w35;
	w35 = w34;
	w34 = w33;
	w33 = w32;
	w32 = w31;
	w31 = w30;
	w30 = w29;
	w29 = w28;
	w28 = w27;
	w27 = w26;
	w26 = w25;
	w25 = w24;
	w24 = w23;
	w23 = w22;
	w22 = w21;
	w21 = w20;
	w20 = w19;
	w19 = w18;
	w18 = w17;
	w17 = w16;
	w16 = w15;
	w15 = w14;
	w14 = w13;
	w13 = w12;
	w12 = w11;
	w11 = w10;
	w10 = w9;
	w9 = w8;
	w8 = w7;
	w7 = w6;
	w6 = w5;
	w5 = w4;
	w4 = w3;
	w3 = w2;
	w2 = w1;
	w1 = w0;
	w0.f_Set(q);
}
g_pV = p0;
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'x0' ends with its scope
// CHECK-MESSAGES: :[[@LINE-2]]:8: warning: 'x1' ends with its scope
// CHECK-MESSAGES: :[[@LINE-3]]:8: warning: 'x10' ends with its scope
// CHECK-MESSAGES: :[[@LINE-4]]:8: warning: 'x11' ends with its scope
// CHECK-MESSAGES: :[[@LINE-5]]:8: warning: 'x12' ends with its scope
// CHECK-MESSAGES: :[[@LINE-6]]:8: warning: 'x13' ends with its scope
// CHECK-MESSAGES: :[[@LINE-7]]:8: warning: 'x14' ends with its scope
// CHECK-MESSAGES: :[[@LINE-8]]:8: warning: 'x15' ends with its scope
// CHECK-MESSAGES: :[[@LINE-9]]:8: warning: 'x16' ends with its scope
// CHECK-MESSAGES: :[[@LINE-10]]:8: warning: 'x17' ends with its scope
// CHECK-MESSAGES: :[[@LINE-11]]:8: warning: 'x18' ends with its scope
// CHECK-MESSAGES: :[[@LINE-12]]:8: warning: 'x19' ends with its scope
// CHECK-MESSAGES: :[[@LINE-13]]:8: warning: 'x2' ends with its scope
// CHECK-MESSAGES: :[[@LINE-14]]:8: warning: 'x20' ends with its scope
// CHECK-MESSAGES: :[[@LINE-15]]:8: warning: 'x21' ends with its scope
// CHECK-MESSAGES: :[[@LINE-16]]:8: warning: 'x22' ends with its scope
// CHECK-MESSAGES: :[[@LINE-17]]:8: warning: 'x23' ends with its scope
// CHECK-MESSAGES: :[[@LINE-18]]:8: warning: 'x24' ends with its scope
// CHECK-MESSAGES: :[[@LINE-19]]:8: warning: 'x25' ends with its scope
// CHECK-MESSAGES: :[[@LINE-20]]:8: warning: 'x26' ends with its scope
// CHECK-MESSAGES: :[[@LINE-21]]:8: warning: 'x27' ends with its scope
// CHECK-MESSAGES: :[[@LINE-22]]:8: warning: 'x28' ends with its scope
// CHECK-MESSAGES: :[[@LINE-23]]:8: warning: 'x29' ends with its scope
// CHECK-MESSAGES: :[[@LINE-24]]:8: warning: 'x3' ends with its scope
// CHECK-MESSAGES: :[[@LINE-25]]:8: warning: 'x30' ends with its scope
// CHECK-MESSAGES: :[[@LINE-26]]:8: warning: 'x31' ends with its scope
// CHECK-MESSAGES: :[[@LINE-27]]:8: warning: 'x32' ends with its scope
// CHECK-MESSAGES: :[[@LINE-28]]:8: warning: 'x33' ends with its scope
// CHECK-MESSAGES: :[[@LINE-29]]:8: warning: 'x34' ends with its scope
// CHECK-MESSAGES: :[[@LINE-30]]:8: warning: 'x35' ends with its scope
// CHECK-MESSAGES: :[[@LINE-31]]:8: warning: 'x36' ends with its scope
// CHECK-MESSAGES: :[[@LINE-32]]:8: warning: 'x37' ends with its scope
// CHECK-MESSAGES: :[[@LINE-33]]:8: warning: 'x38' ends with its scope
// CHECK-MESSAGES: :[[@LINE-34]]:8: warning: 'x39' ends with its scope
// CHECK-MESSAGES: :[[@LINE-35]]:8: warning: 'x4' ends with its scope
// CHECK-MESSAGES: :[[@LINE-36]]:8: warning: 'x40' ends with its scope
// CHECK-MESSAGES: :[[@LINE-37]]:8: warning: 'x41' ends with its scope
// CHECK-MESSAGES: :[[@LINE-38]]:8: warning: 'x42' ends with its scope
// CHECK-MESSAGES: :[[@LINE-39]]:8: warning: 'x43' ends with its scope
// CHECK-MESSAGES: :[[@LINE-40]]:8: warning: 'x44' ends with its scope
// CHECK-MESSAGES: :[[@LINE-41]]:8: warning: 'x45' ends with its scope
// CHECK-MESSAGES: :[[@LINE-42]]:8: warning: 'x46' ends with its scope
// CHECK-MESSAGES: :[[@LINE-43]]:8: warning: 'x47' ends with its scope
// CHECK-MESSAGES: :[[@LINE-44]]:8: warning: 'x48' ends with its scope
// CHECK-MESSAGES: :[[@LINE-45]]:8: warning: 'x49' ends with its scope
// CHECK-MESSAGES: :[[@LINE-46]]:8: warning: 'x5' ends with its scope
// CHECK-MESSAGES: :[[@LINE-47]]:8: warning: 'x50' ends with its scope
// CHECK-MESSAGES: :[[@LINE-48]]:8: warning: 'x51' ends with its scope
// CHECK-MESSAGES: :[[@LINE-49]]:8: warning: 'x52' ends with its scope
// CHECK-MESSAGES: :[[@LINE-50]]:8: warning: 'x53' ends with its scope
// CHECK-MESSAGES: :[[@LINE-51]]:8: warning: 'x54' ends with its scope
// CHECK-MESSAGES: :[[@LINE-52]]:8: warning: 'x55' ends with its scope
// CHECK-MESSAGES: :[[@LINE-53]]:8: warning: 'x56' ends with its scope
// CHECK-MESSAGES: :[[@LINE-54]]:8: warning: 'x57' ends with its scope
// CHECK-MESSAGES: :[[@LINE-55]]:8: warning: 'x58' ends with its scope
// CHECK-MESSAGES: :[[@LINE-56]]:8: warning: 'x59' ends with its scope
// CHECK-MESSAGES: :[[@LINE-57]]:8: warning: 'x6' ends with its scope
// CHECK-MESSAGES: :[[@LINE-58]]:8: warning: 'x7' ends with its scope
// CHECK-MESSAGES: :[[@LINE-59]]:8: warning: 'x8' ends with its scope
// CHECK-MESSAGES: :[[@LINE-60]]:8: warning: 'x9' ends with its scope
CV *pF = mp_F.f_Get(); fg_Und(pF);
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_F' is declared to change only while its object is made
}
};
