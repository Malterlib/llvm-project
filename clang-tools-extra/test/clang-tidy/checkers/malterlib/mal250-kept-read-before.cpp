// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"

// What an object keeps is read in the body before something makes it keep more. The solve reads it while it fills it,
// and takes no block again when it grows, so how often blocks are taken shows: a root in which it grew after it was read
// is solved with each local that has ended in the state (R454, step 1).
struct CN {
  CN();
  ~CN();
  void f_Init();
  int m_Number = 0;
};
struct CNStrPtr {
  CNStrPtr();
  void f_Set(DMibKeepsArgument CN *_pNode);
  DMibReturnsPart() CN *f_Get() const;
  CN *m_pNode;
};
struct CHolder {
  CHolder();
  ~CHolder();
  void f_Set(DMibKeepsArgument CN *_pNode);
  CN *m_pNode = nullptr;
};
bool fg_Test();
void fg_May();
CN *fg_New();
CN *fg_Held(DMibResultHoldsCopyOfArgument CNStrPtr const &_View);
extern CN *g_pNode;

// The second time round what is read is the local.
void fg_Loop() {
  CN Node;
  CNStrPtr View;
  while (fg_Test()) {
    CN *pRead = View.f_Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Node' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is kept here
    View.f_Set(&Node);
  }
}
void fg_DeclaredOutside() {
  CN Node;
  CNStrPtr View;
  CN *pRead = nullptr;
  while (fg_Test()) {
    pRead = View.f_Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// (Missed: the pointer declared outside leaves nothing at the loop's head that has the loop taken again. Step 2.)
    View.f_Set(&Node);
  }
}
CN *fg_Returned() {
  CN Node;
  CNStrPtr View;
  for (;;) {
    CN *pRead = View.f_Get();
    if (fg_Test())
      return pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Node' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is returned here
    View.f_Set(&Node);
  }
}
void fg_ResultHoldsCopy() {
  CN Node;
  CNStrPtr View;
  while (fg_Test()) {
    CN *pRead = fg_Held(View);
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Node' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it)
    View.f_Set(&Node);
  }
}
void fg_Copied() {
  CN Node;
  CNStrPtr View, Copy;
  while (fg_Test()) {
    Copy = View;
    if (fg_Test())
      fg_May();
    CN *pRead = Copy.f_Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Node' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is kept here
    View.f_Set(&Node);
  }
}
void fg_Ring() {
  CN Node;
  CNStrPtr First, Second, Third;
  while (fg_Test()) {
    CN *pRead = First.f_Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// (Missed: the local comes round to it in more passes than the loop is taken. Step 2.)
    First = Second;
    Second = Third;
    Third.f_Set(&Node);
  }
}
void fg_ClosureInPlace() {
  CN Node;
  CNStrPtr View;
  while (fg_Test()) {
    auto Get = [&] { return View.f_Get(); };
    CN *pRead = Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Node' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is kept here
    View.f_Set(&Node);
  }
}
void fg_CapturedHolder() {
  CN Node;
  CHolder Holder;
  while (fg_Test()) {
    auto Get = [&] { return Holder.m_pNode; };
    CN *pRead = Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Node' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it)
    Holder.f_Set(&Node);
  }
}

// What it comes to keep outlives what it is kept in: right.
void fg_NothingLocal(CN *_pNode) {
  CNStrPtr View;
  while (fg_Test()) {
    CN *pRead = View.f_Get();
    if (fg_Test())
      fg_May();
    g_pNode = pRead;
    View.f_Set(_pNode);
    View.f_Set(fg_New());
  }
}
// The local is only used while it lives: right.
void fg_OnlyUsed() {
  CN Node;
  CNStrPtr View;
  while (fg_Test()) {
    CN *pRead = View.f_Get();
    if (fg_Test())
      fg_May();
    pRead->f_Init();
    View.f_Set(&Node);
  }
}
// Read before the object is set, and never after: right.
void fg_ReadBefore() {
  CN Node;
  CN *pOther = nullptr;
  CNStrPtr View;
  auto Function = [&] { pOther->f_Init(); };
  CN *pRead = View.f_Get();
  if (pOther)
    fg_May();
  pOther = fg_New();
  if (fg_Test())
    fg_May();
  View.f_Set(&Node);
  if (fg_Test())
    fg_May();
  g_pNode = pRead;
  Function();
}
