// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A function template that only passes its arguments on (a variadic forwarding constructor or factory: every use of each
// forwarding-reference parameter is `fg_Forward<tf_CParam>(p)`, given as an argument of a call, a construction or a `new`)
// keeps an argument exactly when the parameter it is given to keeps it, per instantiation, by that parameter's own
// declaration (DMibKeepsArgument): the forwarder needs no declaration (one on the pack would be false for every target that
// copies), and its callers are judged as if they called the target. Nothing in the forwarder itself is reported. A forwarder
// that uses the parameter otherwise isn't one. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using NMib::fg_Forward;
inline void *operator new(decltype(sizeof(0)), void *_p) noexcept { return _p; }
struct CKeeps
{
	CKeeps(DMibKeepsArgument char const &_c) : mp_p(&_c) {}
	char const *mp_p;
};
struct CCopies
{
	CCopies(char const &_c) : m_c(_c) {}
	char m_c;
};
template <typename tf_CType>
struct TCCounter
{
	template <typename... tfp_CParams>
	TCCounter(tfp_CParams &&...p_Params) : mp_Data(fg_Forward<tfp_CParams>(p_Params)...) {} // C: forwarded
	tf_CType mp_Data;
};
template <typename tf_CObject, typename... tfp_CParams>
tf_CObject *fg_New(tfp_CParams &&...p_Params) { return new tf_CObject(fg_Forward<tfp_CParams>(p_Params)...); } // C
template <typename tf_CObject, typename... tfp_CParams>
tf_CObject *fg_NewPlace(void *_pSpace, tfp_CParams &&...p_Params) { return new (_pSpace) tf_CObject(fg_Forward<tfp_CParams>(p_Params)...); } // C
inline char const *g_pKept;
template <typename tf_CObject, typename tf_CParam>
tf_CObject *fg_NewAndKeep(tf_CParam &&p_Param) { g_pKept = &p_Param; return new tf_CObject(fg_Forward<tf_CParam>(p_Param)); } // W: it uses the parameter otherwise (keeps its address), so it isn't a forwarder: judged as before
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'p_Param' is given by reference to const, which callers trust not to be kept beyond t{{.*}}
void fg_Caller()
{
	char Local = 0;
	TCCounter<CCopies> Copier(Local); // C: the target copies
	(void)fg_New<CCopies>(Local); // C
	(void)fg_New<CKeeps>(Local); // W: the target keeps the local
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'Local' ends with its scope, but what is kept here refers to it (given to a parameter{{.*}}
	(void)fg_NewPlace<CKeeps>(nullptr, Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'Local' ends with its scope, but what is kept here refers to it (given to a parameter{{.*}}
	char const Constant = 0;
	(void)fg_NewAndKeep<CCopies>(Constant);
}
