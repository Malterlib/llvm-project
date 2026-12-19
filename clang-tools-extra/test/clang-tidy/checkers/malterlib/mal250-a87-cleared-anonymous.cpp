// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Pointers declared DMibActorEntryCleared in anonymous unions and structs (R6, NY9): an entry looked up in the step and
// stored through the anonymous member is credited as in the class without it; a store into a member of a union
// overlapping the pointer's bytes (a struct member of the union that holds it, or a member beside that struct)
// between the clearing and the removal disturbs, one beside the pointer in the same struct doesn't; views stored
// into objects too large for the solver's cells (F5). Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NU
{
	struct CEntry
	{
		int m_Value = 0;
	};
	using CEntries = TCMap<CStr, CEntry>;
	void fg_Call();

	struct CInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;
		CEntries m_Items;
		union
		{
			DMibActorEntryCleared(m_Items) CEntry *m_pCur = nullptr;
			int m_Raw;
		};
		struct
		{
			DMibActorEntryCleared(m_Items) CEntry *m_pOther = nullptr;
		};
		union
		{
			struct
			{
				DMibActorEntryCleared(m_Items) CEntry *m_pDeep; // W: no default member initializer (a misuse)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_pDeep' is declared to point to an entry (DMibActorEntryCl{{.*}}
				int m_DeepOther;
			};
			long m_DeepRaw;
		};

		void f_U01(CStr const &_Key) { m_Items.f_Remove(_Key); } // W: m_pCur not cleared
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' loses an entry here, but 'm_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'm_Items' loses an entry here, but 'm_pDeep', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-3]]:34: warning: 'm_Items' loses an entry here, but 'm_pOther', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_U02(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; m_pDeep = nullptr; m_Items.f_Remove(_Key); } // C
		void f_U03(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; m_pDeep = nullptr; m_Raw = 1; m_Items.f_Remove(_Key); } // W: a store into its union disturbs
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_Items' loses an entry here, but 'm_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:102: warning: 'm_Items' loses an entry here, but 'm_pDeep', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-3]]:102: warning: 'm_Items' loses an entry here, but 'm_pOther', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_U04(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; m_pDeep = nullptr; m_DeepOther = 1; m_Items.f_Remove(_Key); } // C: beside the pointer in its struct, no overlap
		void f_U05(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; m_pDeep = nullptr; m_DeepRaw = 1; m_Items.f_Remove(_Key); } // W: overwrites m_pDeep's storage
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_Items' loses an entry here, but 'm_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:106: warning: 'm_Items' loses an entry here, but 'm_pDeep', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-3]]:106: warning: 'm_Items' loses an entry here, but 'm_pOther', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_U06(CStr const &_Key) { m_pCur = m_Items.f_FindEqual(_Key); } // C: looked up in the step
		void f_U07(CEntry *_pEntry) { m_pCur = _pEntry; } // W: not an entry (R6.2)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_pCur' is declared to point to an entry of 'm_Items' and t{{.*}}
		void f_U08(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; fg_Call(); m_pDeep = nullptr; m_Items.f_Remove(_Key); } // W: m_pCur and m_pOther cleared before a call that disturbs them
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_Items' loses an entry here, but 'm_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:102: warning: 'm_Items' loses an entry here, but 'm_pOther', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_U09(CStr const &_Key) { m_pOther = nullptr; m_pDeep = nullptr; m_Items.f_Remove(_Key); m_pCur = nullptr; } // C: cleared after, on every way out
		void f_U10(CStr const &_Key) { m_pCur = nullptr; m_pOther = nullptr; m_Items.f_Remove(_Key); } // W: m_pDeep not cleared
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_Items' loses an entry here, but 'm_pDeep', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	};
	struct CNoUnion
	{
		CNoUnion() = default;
		CNoUnion(CNoUnion const &) = delete;
		CNoUnion &operator=(CNoUnion const &) = delete;
		CEntries m_Items;
		DMibActorEntryCleared(m_Items) CEntry *m_pCur = nullptr;
		void f_N01(CStr const &_Key) { m_pCur = m_Items.f_FindEqual(_Key); } // C: control without a union
	};
	struct CStructOnly
	{
		CStructOnly() = default;
		CStructOnly(CStructOnly const &) = delete;
		CStructOnly &operator=(CStructOnly const &) = delete;
		CEntries m_Items;
		struct
		{
			DMibActorEntryCleared(m_Items) CEntry *m_pCur = nullptr;
		};
		void f_N02(CStr const &_Key) { m_pCur = m_Items.f_FindEqual(_Key); } // C: an anonymous struct
	};
	struct CWide { int m_F0; int m_F1; int m_F2; int m_F3; int m_F4; int m_F5; int m_F6; int m_F7; int m_F8; int m_F9; int m_F10; int m_F11; int m_F12; int m_F13; int m_F14; int m_F15; int m_F16; int m_F17; int m_F18; int m_F19; int m_F20; int m_F21; int m_F22; int m_F23; int m_F24; int m_F25; int m_F26; int m_F27; int m_F28; int m_F29; int m_F30; int m_F31; int m_F32; int m_F33; int m_F34; int m_F35; int m_F36; int m_F37; int m_F38; int m_F39; int m_F40; int m_F41; int m_F42; int m_F43; int m_F44; int m_F45; int m_F46; int m_F47; int m_F48; int m_F49; int m_F50; int m_F51; int m_F52; int m_F53; int m_F54; int m_F55; int m_F56; int m_F57; int m_F58; int m_F59; int m_F60; int m_F61; int m_F62; int m_F63; int m_F64; int m_F65; int m_F66; int m_F67; int m_F68; int m_F69; int m_F70; int m_F71; int m_F72; int m_F73; int m_F74; int m_F75; int m_F76; int m_F77; int m_F78; int m_F79; int m_F80; int m_F81; int m_F82; int m_F83; int m_F84; int m_F85; int m_F86; int m_F87; int m_F88; int m_F89; int m_F90; int m_F91; int m_F92; int m_F93; int m_F94; int m_F95; int m_F96; int m_F97; int m_F98; int m_F99; int m_F100; int m_F101; int m_F102; int m_F103; int m_F104; int m_F105; int m_F106; int m_F107; int m_F108; int m_F109; int m_F110; int m_F111; int m_F112; int m_F113; int m_F114; int m_F115; int m_F116; int m_F117; int m_F118; int m_F119; int m_F120; int m_F121; int m_F122; int m_F123; int m_F124; int m_F125; int m_F126; int m_F127; int m_F128; int m_F129; int m_F130; int m_F131; int m_F132; int m_F133; int m_F134; int m_F135; int m_F136; int m_F137; int m_F138; int m_F139; int m_F140; int m_F141; int m_F142; int m_F143; int m_F144; int m_F145; int m_F146; int m_F147; int m_F148; int m_F149; int m_F150; int m_F151; int m_F152; int m_F153; int m_F154; int m_F155; int m_F156; int m_F157; int m_F158; int m_F159; int m_F160; int m_F161; int m_F162; int m_F163; int m_F164; int m_F165; int m_F166; int m_F167; int m_F168; int m_F169; int m_F170; int m_F171; int m_F172; int m_F173; int m_F174; int m_F175; int m_F176; int m_F177; int m_F178; int m_F179; int m_F180; int m_F181; int m_F182; int m_F183; int m_F184; int m_F185; int m_F186; int m_F187; int m_F188; int m_F189; int m_F190; int m_F191; int m_F192; int m_F193; int m_F194; int m_F195; int m_F196; int m_F197; int m_F198; int m_F199; int m_F200; int m_F201; int m_F202; int m_F203; int m_F204; int m_F205; int m_F206; int m_F207; int m_F208; int m_F209; int m_F210; int m_F211; int m_F212; int m_F213; int m_F214; int m_F215; int m_F216; int m_F217; int m_F218; int m_F219; int m_F220; int m_F221; int m_F222; int m_F223; int m_F224; int m_F225; int m_F226; int m_F227; int m_F228; int m_F229; int m_F230; int m_F231; int m_F232; int m_F233; int m_F234; int m_F235; int m_F236; int m_F237; int m_F238; int m_F239; int m_F240; int m_F241; int m_F242; int m_F243; int m_F244; int m_F245; int m_F246; int m_F247; int m_F248; int m_F249; int m_F250; int m_F251; int m_F252; int m_F253; int m_F254; int m_F255; int m_F256; int m_F257; int m_F258; int m_F259; int m_F260; int m_F261; int m_F262; int m_F263; int m_F264; int m_F265; int m_F266; int m_F267; int m_F268; int m_F269; int m_F270; int m_F271; int m_F272; int m_F273; int m_F274; int m_F275; int m_F276; int m_F277; int m_F278; int m_F279; int m_F280; int m_F281; int m_F282; int m_F283; int m_F284; int m_F285; int m_F286; int m_F287; int m_F288; int m_F289; int m_F290; int m_F291; int m_F292; int m_F293; int m_F294; int m_F295; int m_F296; int m_F297; int m_F298; int m_F299;  CEntries *m_p; };
	struct CImplicitCopy // W: R6.4 the class rule for an anonymous union's cleared pointer (at the class)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'CImplicitCopy' declares 'm_pCur', a member declared to hold{{.*}}
	{
		CEntries m_Items;
		union
		{
			DMibActorEntryCleared(m_Items) CEntry *m_pCur = nullptr;
			int m_Raw;
		};
	};

	// Too large for the cells.
	struct CBig
	{
		CEntries *m_Pointers[300];
	};
	struct CDeep6
	{
		struct C1 { struct C2 { struct C3 { struct C4 { struct C5 { struct C6 { struct C7 { CEntries *m_p; } m_7; } m_6; } m_5; } m_4; } m_3; } m_2; } m_1;
	};
	struct CBigWithCtor
	{
		CBigWithCtor(CEntries *_p) { m_Pointers[0] = _p; }
		CEntries *m_Pointers[300];
	};
	struct CManyFields
	{
		int m_Fields[255];
		CEntries *m_pItems;
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		void f_L01() { CBig Big; Big.m_Pointers[0] = &mp_Items; Big.m_Pointers[0]->f_Clear(); } // W: removal, or the refusal F5
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_Pointers', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L02() { CDeep6 Deep; Deep.m_1.m_2.m_3.m_4.m_5.m_6.m_7.m_p = &mp_Items; Deep.m_1.m_2.m_3.m_4.m_5.m_6.m_7.m_p->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L03() { CBigWithCtor Big(&mp_Items); Big.m_Pointers[0]->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'CBigWithCtor', whose parameter '_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L04() { CManyFields Many; Many.m_pItems = &mp_Items; Many.m_pItems->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L05() { CBig Big; Big.m_Pointers[0] = &mp_Items; } // W: by F5 refused (a warning)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_Pointers', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L06() { CBig Big; (void)Big; mp_Items.f_Clear(); } // W: a removal beside a large local that holds no view
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L07() { static CBig s_Big; s_Big.m_Pointers[0] = &mp_Items; } // W: kept in a static
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_Pointers', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L08() { CBig *pBig = new CBig; pBig->m_Pointers[0] = &mp_Items; } // W: kept in the heap
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here where the body doesn't follow it,, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L09() { CManyFields Many{}; Many.m_Fields[3] = 1; mp_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L11() { CWide Wide; Wide.m_p = &mp_Items; Wide.m_p->f_Clear(); } // W: removal or the F5 refusal
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L12() { CWide Wide; Wide.m_p = &mp_Items; } // W: the F5 refusal (or the keeping)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L13() { CWide Wide{}; Wide.m_F1 = 1; mp_Items.f_Clear(); } // W: a removal beside a wide local holding no view
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L10() { CBig Big; CEntries const *p = &mp_Items; (void)p; Big.m_Pointers[1] = nullptr; } // C: no changeable view
	};
}
