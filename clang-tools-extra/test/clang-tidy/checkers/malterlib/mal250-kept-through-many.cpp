// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What is kept is followed through the objects that keep one another to its end: a walk that stopped at a number of
// objects said nothing of the rest, and which ones that were was a matter of the order in which the solve met them.
#include "malterlib-actor-phase.h"

struct CNode {
  ~CNode();
  int m_Number = 0;
};
struct CLink {
  CLink();
  ~CLink();
  void f_SetNode(DMibKeepsArgument CNode *_pNode);
  void f_Set(DMibKeepsArgument CLink *_pLink);
  CNode *m_pNode = nullptr;
  CLink *m_pLink = nullptr;
};
extern CLink *g_pLink;
CNode *fg_New();

// 70 objects, each kept by the next, the last by a global: each of them ends, and so does the node.
void fg_Kept() {
  CNode Node;
  CLink Link0, Link1, Link2, Link3, Link4, Link5, Link6, Link7, Link8, Link9, Link10, Link11, Link12, Link13, Link14, Link15, Link16, Link17, Link18, Link19, Link20, Link21, Link22, Link23, Link24, Link25, Link26, Link27, Link28, Link29, Link30, Link31, Link32, Link33, Link34, Link35, Link36, Link37, Link38, Link39, Link40, Link41, Link42, Link43, Link44, Link45, Link46, Link47, Link48, Link49, Link50, Link51, Link52, Link53, Link54, Link55, Link56, Link57, Link58, Link59, Link60, Link61, Link62, Link63, Link64, Link65, Link66, Link67, Link68, Link69;
  Link0.f_SetNode(&Node);
  Link1.f_Set(&Link0);
  Link2.f_Set(&Link1);
  Link3.f_Set(&Link2);
  Link4.f_Set(&Link3);
  Link5.f_Set(&Link4);
  Link6.f_Set(&Link5);
  Link7.f_Set(&Link6);
  Link8.f_Set(&Link7);
  Link9.f_Set(&Link8);
  Link10.f_Set(&Link9);
  Link11.f_Set(&Link10);
  Link12.f_Set(&Link11);
  Link13.f_Set(&Link12);
  Link14.f_Set(&Link13);
  Link15.f_Set(&Link14);
  Link16.f_Set(&Link15);
  Link17.f_Set(&Link16);
  Link18.f_Set(&Link17);
  Link19.f_Set(&Link18);
  Link20.f_Set(&Link19);
  Link21.f_Set(&Link20);
  Link22.f_Set(&Link21);
  Link23.f_Set(&Link22);
  Link24.f_Set(&Link23);
  Link25.f_Set(&Link24);
  Link26.f_Set(&Link25);
  Link27.f_Set(&Link26);
  Link28.f_Set(&Link27);
  Link29.f_Set(&Link28);
  Link30.f_Set(&Link29);
  Link31.f_Set(&Link30);
  Link32.f_Set(&Link31);
  Link33.f_Set(&Link32);
  Link34.f_Set(&Link33);
  Link35.f_Set(&Link34);
  Link36.f_Set(&Link35);
  Link37.f_Set(&Link36);
  Link38.f_Set(&Link37);
  Link39.f_Set(&Link38);
  Link40.f_Set(&Link39);
  Link41.f_Set(&Link40);
  Link42.f_Set(&Link41);
  Link43.f_Set(&Link42);
  Link44.f_Set(&Link43);
  Link45.f_Set(&Link44);
  Link46.f_Set(&Link45);
  Link47.f_Set(&Link46);
  Link48.f_Set(&Link47);
  Link49.f_Set(&Link48);
  Link50.f_Set(&Link49);
  Link51.f_Set(&Link50);
  Link52.f_Set(&Link51);
  Link53.f_Set(&Link52);
  Link54.f_Set(&Link53);
  Link55.f_Set(&Link54);
  Link56.f_Set(&Link55);
  Link57.f_Set(&Link56);
  Link58.f_Set(&Link57);
  Link59.f_Set(&Link58);
  Link60.f_Set(&Link59);
  Link61.f_Set(&Link60);
  Link62.f_Set(&Link61);
  Link63.f_Set(&Link62);
  Link64.f_Set(&Link63);
  Link65.f_Set(&Link64);
  Link66.f_Set(&Link65);
  Link67.f_Set(&Link66);
  Link68.f_Set(&Link67);
  Link69.f_Set(&Link68);
  g_pLink = &Link69;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Link0' ends with its scope
// CHECK-MESSAGES: :[[@LINE-2]]:13: warning: 'Link1' ends with its scope
// CHECK-MESSAGES: :[[@LINE-3]]:13: warning: 'Link10' ends with its scope
// CHECK-MESSAGES: :[[@LINE-4]]:13: warning: 'Link11' ends with its scope
// CHECK-MESSAGES: :[[@LINE-5]]:13: warning: 'Link12' ends with its scope
// CHECK-MESSAGES: :[[@LINE-6]]:13: warning: 'Link13' ends with its scope
// CHECK-MESSAGES: :[[@LINE-7]]:13: warning: 'Link14' ends with its scope
// CHECK-MESSAGES: :[[@LINE-8]]:13: warning: 'Link15' ends with its scope
// CHECK-MESSAGES: :[[@LINE-9]]:13: warning: 'Link16' ends with its scope
// CHECK-MESSAGES: :[[@LINE-10]]:13: warning: 'Link17' ends with its scope
// CHECK-MESSAGES: :[[@LINE-11]]:13: warning: 'Link18' ends with its scope
// CHECK-MESSAGES: :[[@LINE-12]]:13: warning: 'Link19' ends with its scope
// CHECK-MESSAGES: :[[@LINE-13]]:13: warning: 'Link2' ends with its scope
// CHECK-MESSAGES: :[[@LINE-14]]:13: warning: 'Link20' ends with its scope
// CHECK-MESSAGES: :[[@LINE-15]]:13: warning: 'Link21' ends with its scope
// CHECK-MESSAGES: :[[@LINE-16]]:13: warning: 'Link22' ends with its scope
// CHECK-MESSAGES: :[[@LINE-17]]:13: warning: 'Link23' ends with its scope
// CHECK-MESSAGES: :[[@LINE-18]]:13: warning: 'Link24' ends with its scope
// CHECK-MESSAGES: :[[@LINE-19]]:13: warning: 'Link25' ends with its scope
// CHECK-MESSAGES: :[[@LINE-20]]:13: warning: 'Link26' ends with its scope
// CHECK-MESSAGES: :[[@LINE-21]]:13: warning: 'Link27' ends with its scope
// CHECK-MESSAGES: :[[@LINE-22]]:13: warning: 'Link28' ends with its scope
// CHECK-MESSAGES: :[[@LINE-23]]:13: warning: 'Link29' ends with its scope
// CHECK-MESSAGES: :[[@LINE-24]]:13: warning: 'Link3' ends with its scope
// CHECK-MESSAGES: :[[@LINE-25]]:13: warning: 'Link30' ends with its scope
// CHECK-MESSAGES: :[[@LINE-26]]:13: warning: 'Link31' ends with its scope
// CHECK-MESSAGES: :[[@LINE-27]]:13: warning: 'Link32' ends with its scope
// CHECK-MESSAGES: :[[@LINE-28]]:13: warning: 'Link33' ends with its scope
// CHECK-MESSAGES: :[[@LINE-29]]:13: warning: 'Link34' ends with its scope
// CHECK-MESSAGES: :[[@LINE-30]]:13: warning: 'Link35' ends with its scope
// CHECK-MESSAGES: :[[@LINE-31]]:13: warning: 'Link36' ends with its scope
// CHECK-MESSAGES: :[[@LINE-32]]:13: warning: 'Link37' ends with its scope
// CHECK-MESSAGES: :[[@LINE-33]]:13: warning: 'Link38' ends with its scope
// CHECK-MESSAGES: :[[@LINE-34]]:13: warning: 'Link39' ends with its scope
// CHECK-MESSAGES: :[[@LINE-35]]:13: warning: 'Link4' ends with its scope
// CHECK-MESSAGES: :[[@LINE-36]]:13: warning: 'Link40' ends with its scope
// CHECK-MESSAGES: :[[@LINE-37]]:13: warning: 'Link41' ends with its scope
// CHECK-MESSAGES: :[[@LINE-38]]:13: warning: 'Link42' ends with its scope
// CHECK-MESSAGES: :[[@LINE-39]]:13: warning: 'Link43' ends with its scope
// CHECK-MESSAGES: :[[@LINE-40]]:13: warning: 'Link44' ends with its scope
// CHECK-MESSAGES: :[[@LINE-41]]:13: warning: 'Link45' ends with its scope
// CHECK-MESSAGES: :[[@LINE-42]]:13: warning: 'Link46' ends with its scope
// CHECK-MESSAGES: :[[@LINE-43]]:13: warning: 'Link47' ends with its scope
// CHECK-MESSAGES: :[[@LINE-44]]:13: warning: 'Link48' ends with its scope
// CHECK-MESSAGES: :[[@LINE-45]]:13: warning: 'Link49' ends with its scope
// CHECK-MESSAGES: :[[@LINE-46]]:13: warning: 'Link5' ends with its scope
// CHECK-MESSAGES: :[[@LINE-47]]:13: warning: 'Link50' ends with its scope
// CHECK-MESSAGES: :[[@LINE-48]]:13: warning: 'Link51' ends with its scope
// CHECK-MESSAGES: :[[@LINE-49]]:13: warning: 'Link52' ends with its scope
// CHECK-MESSAGES: :[[@LINE-50]]:13: warning: 'Link53' ends with its scope
// CHECK-MESSAGES: :[[@LINE-51]]:13: warning: 'Link54' ends with its scope
// CHECK-MESSAGES: :[[@LINE-52]]:13: warning: 'Link55' ends with its scope
// CHECK-MESSAGES: :[[@LINE-53]]:13: warning: 'Link56' ends with its scope
// CHECK-MESSAGES: :[[@LINE-54]]:13: warning: 'Link57' ends with its scope
// CHECK-MESSAGES: :[[@LINE-55]]:13: warning: 'Link58' ends with its scope
// CHECK-MESSAGES: :[[@LINE-56]]:13: warning: 'Link59' ends with its scope
// CHECK-MESSAGES: :[[@LINE-57]]:13: warning: 'Link6' ends with its scope
// CHECK-MESSAGES: :[[@LINE-58]]:13: warning: 'Link60' ends with its scope
// CHECK-MESSAGES: :[[@LINE-59]]:13: warning: 'Link61' ends with its scope
// CHECK-MESSAGES: :[[@LINE-60]]:13: warning: 'Link62' ends with its scope
// CHECK-MESSAGES: :[[@LINE-61]]:13: warning: 'Link63' ends with its scope
// CHECK-MESSAGES: :[[@LINE-62]]:13: warning: 'Link64' ends with its scope
// CHECK-MESSAGES: :[[@LINE-63]]:13: warning: 'Link65' ends with its scope
// CHECK-MESSAGES: :[[@LINE-64]]:13: warning: 'Link66' ends with its scope
// CHECK-MESSAGES: :[[@LINE-65]]:13: warning: 'Link67' ends with its scope
// CHECK-MESSAGES: :[[@LINE-66]]:13: warning: 'Link68' ends with its scope
// CHECK-MESSAGES: :[[@LINE-67]]:13: warning: 'Link69' ends with its scope
// CHECK-MESSAGES: :[[@LINE-68]]:13: warning: 'Link7' ends with its scope
// CHECK-MESSAGES: :[[@LINE-69]]:13: warning: 'Link8' ends with its scope
// CHECK-MESSAGES: :[[@LINE-70]]:13: warning: 'Link9' ends with its scope
// CHECK-MESSAGES: :[[@LINE-71]]:13: warning: 'Node' ends with its scope
}
// The same, kept by what ends with them: right.
void fg_KeptWithin() {
  CNode Node;
  CLink Link0, Link1, Link2, Link3, Link4, Link5, Link6, Link7, Link8, Link9, Link10, Link11, Link12, Link13, Link14, Link15, Link16, Link17, Link18, Link19, Link20, Link21, Link22, Link23, Link24, Link25, Link26, Link27, Link28, Link29, Link30, Link31, Link32, Link33, Link34, Link35, Link36, Link37, Link38, Link39, Link40, Link41, Link42, Link43, Link44, Link45, Link46, Link47, Link48, Link49, Link50, Link51, Link52, Link53, Link54, Link55, Link56, Link57, Link58, Link59, Link60, Link61, Link62, Link63, Link64, Link65, Link66, Link67, Link68, Link69;
  Link0.f_SetNode(&Node);
  Link1.f_Set(&Link0);
  Link2.f_Set(&Link1);
  Link3.f_Set(&Link2);
  Link4.f_Set(&Link3);
  Link5.f_Set(&Link4);
  Link6.f_Set(&Link5);
  Link7.f_Set(&Link6);
  Link8.f_Set(&Link7);
  Link9.f_Set(&Link8);
  Link10.f_Set(&Link9);
  Link11.f_Set(&Link10);
  Link12.f_Set(&Link11);
  Link13.f_Set(&Link12);
  Link14.f_Set(&Link13);
  Link15.f_Set(&Link14);
  Link16.f_Set(&Link15);
  Link17.f_Set(&Link16);
  Link18.f_Set(&Link17);
  Link19.f_Set(&Link18);
  Link20.f_Set(&Link19);
  Link21.f_Set(&Link20);
  Link22.f_Set(&Link21);
  Link23.f_Set(&Link22);
  Link24.f_Set(&Link23);
  Link25.f_Set(&Link24);
  Link26.f_Set(&Link25);
  Link27.f_Set(&Link26);
  Link28.f_Set(&Link27);
  Link29.f_Set(&Link28);
  Link30.f_Set(&Link29);
  Link31.f_Set(&Link30);
  Link32.f_Set(&Link31);
  Link33.f_Set(&Link32);
  Link34.f_Set(&Link33);
  Link35.f_Set(&Link34);
  Link36.f_Set(&Link35);
  Link37.f_Set(&Link36);
  Link38.f_Set(&Link37);
  Link39.f_Set(&Link38);
  Link40.f_Set(&Link39);
  Link41.f_Set(&Link40);
  Link42.f_Set(&Link41);
  Link43.f_Set(&Link42);
  Link44.f_Set(&Link43);
  Link45.f_Set(&Link44);
  Link46.f_Set(&Link45);
  Link47.f_Set(&Link46);
  Link48.f_Set(&Link47);
  Link49.f_Set(&Link48);
  Link50.f_Set(&Link49);
  Link51.f_Set(&Link50);
  Link52.f_Set(&Link51);
  Link53.f_Set(&Link52);
  Link54.f_Set(&Link53);
  Link55.f_Set(&Link54);
  Link56.f_Set(&Link55);
  Link57.f_Set(&Link56);
  Link58.f_Set(&Link57);
  Link59.f_Set(&Link58);
  Link60.f_Set(&Link59);
  Link61.f_Set(&Link60);
  Link62.f_Set(&Link61);
  Link63.f_Set(&Link62);
  Link64.f_Set(&Link63);
  Link65.f_Set(&Link64);
  Link66.f_Set(&Link65);
  Link67.f_Set(&Link66);
  Link68.f_Set(&Link67);
  Link69.f_Set(&Link68);
  CLink *pLast = &Link69;
  pLast->f_Set(&Link0);
}
