.. title:: clang-tidy - malterlib-thread-local-storage

malterlib-thread-local-storage
==============================

Finds pointers and references to thread-local data stored where they can
outlive the expression that stores them, in any function, not only a
coroutine. Thread-local data is only to be referred to from locals and
parameters, and gotten again where it is used: what else holds it can be
used on another thread, after the thread is gone, or by a coroutine that
resumes on another thread, which
:doc:`malterlib-coroutine-thread-local-reference
<coroutine-thread-local-reference>` then can't see.

.. example-options malterlib-thread-local-storage.ThreadLocalTypes: 'CConcurrencyThreadLocal'

.. example-before
   struct CConcurrencyThreadLocal
   {
   };

.. code-block:: c++

  struct CView
  {
    CView(CConcurrencyThreadLocal &_ThreadLocal)
      : m_pThreadLocal(&_ThreadLocal)  // warning
    {
    }
    CConcurrencyThreadLocal *m_pThreadLocal;
  };

What is thread-local data is told within the function as by
:doc:`malterlib-coroutine-thread-local-reference
<coroutine-thread-local-reference>`: what :option:`ThreadLocalFunctions`
give, ``thread_local`` variables, what a parameter or a local of a reference or
a pointer to one of the thread-local types refers to, also ``this`` of a
member function of one, what a call gives whose return type is a reference or
a pointer to one, or whose body gives back thread-local data of its own, like
a getter of a ``thread_local`` variable, ``int &f_Counter() { static
thread_local int s_Value; return s_Value; }``, not one whose returns each
give what a thread named gives, ``return fg_SystemThreadLocal(_ThreadID);``,
a return of nothing, ``return nullptr;``, giving no way, and the local aliases, members and elements of those.

Reported is a pointer or a reference to it stored in:

- a member, by an assignment, a member initializer, a default member
  initializer, also of a template's instantiation, a constructor's body or an
  aggregate initialization, also of a local and of its arrays, ``CView
  View{&t_Value}`` or ``CView View{{&t_Value}}``;
- a base or a member by a constructor given it, ``CView View(&t_Value)``,
  ``CDerived(...) : CBase(&_Data.m_Value)``, also one a derived class
  inherits, ``using CBase::CBase;``, which is
  reported where the object is made, unless it ends with the expression or
  is a local of a function that isn't a coroutine: of a constructor that can
  be seen, one that stores the parameter it is given, or what it points or
  refers to, each at the level it is kept, what a parameter refers to, or
  the value loaded through it; of one that can't, a parameter of a pointer or
  a reference, also to what is ``const``, of a class that can hold a pointer
  or a reference to it, not a void pointer or bytes;
- a member, a global or an object on the heap by a function given it whose
  body stores it there where that can run, also through a local alias of the
  member, also by giving it to another that does, of an object that stays, or
  a local one in a coroutine, ``Holder.f_Set(&t_Value)``, also what a
  pointer to it points to, ``pHolder->f_Set(&t_Value)``, not a temporary that
  a member function gives back of itself, ``"{}"_f << Value``, or in what it is
  given for another parameter that stays, not a local of its own, like a
  formatter, nor a temporary, also with an
  explicit object parameter, reported where it is given, when the function
  can't tell it is thread-local data: a parameter of another type, ``int *``,
  also by reference, ``int *const &``, or of a type of a template's argument,
  ``t_CType *``; not a member the exemptions below cover. A template's instantiation isn't
  reported for what is thread-local data only as its arguments are, so a
  ``NOLINT`` where the data is given tells why; what it returns or captures
  of that, also in a lambda in it that isn't generic, ``[_pData] { return
  &_pData->m_Link; }()``, is reported where code that isn't a template's made
  the instantiation, ``m_ThreadLocals.f_Insert(this)`` of a generic list whose
  link from a member is returned as a pointer to the link, but is for what is
  thread-local data by itself, also through a local alias; a function given a
  reference or a pointer to a thread-local type reports its own stores where
  it is defined, also in another translation unit, so its callers don't; what
  a constructor delegated to keeps in the object is the object's own, judged
  where the object is made;
- a global or a static variable, also in a member or a capture of its
  initializer, in a temporary it extends, ``const CView &View = CView{...}``,
  or in the array of a ``std::initializer_list`` it holds, and in what is
  copied or assigned from a temporary, ``g_View = CView{&t_Value}``;
- an object on the heap, ``new int *(&t_Value)`` or ``new int *[1]{&t_Value}``;
- the frame of a coroutine whose body can be seen given it as an argument,
  which keeps its parameters across its suspensions, ``co_await
  fg_ReadLater(&t_Value)``; not of one that can't suspend, a ``TCFuture``
  coroutine whose body never suspends and that an override can't replace,
  which runs to its end in the call, ``co_await fg_ReadNow(&t_Value)`` of
  ``TCFuture<int> fg_ReadNow(int const *_pValue) { co_return *_pValue; }``,
  nor of one called on it, ``co_await
  fg_ConcurrencyThreadLocal().m_Statistics.f_Read()`` of ``TCFuture<int>
  f_Read() const { co_return m_Count; }``;
- what an output parameter refers to, ``o_pData = &fg_ConcurrencyThreadLocal()``;
- a lambda capture: a reference to it or a pointer into it captured by
  reference, also a name of a structured binding or a reference to a local
  pointer, a pointer into it or an array of them copied, ``[pData]``, also
  through a reference to a pointer, ``[rpData]``, an initializer,
  ``[pData = &t_Data]``, or ``this`` of a member function of a thread-local
  type, ``[this]``; a local captured by reference, also by an init capture of
  a reference to it, ``[&pCurrent = pText]``, by what it holds where the
  lambda is made and after; not a copy of what a reference refers to,
  ``[Data]``, or of the object, ``[*this]``, nor a capture by reference of a
  copy the lambda around it keeps, ``[Stats] { [&Stats] { ... }; }``, unless
  that copy is a pointer into it;
- a return, unless the return type is a reference or a pointer to a
  thread-local type, by which callers recognize it, or the function is a
  member function of a thread-local type, what its callers tell is in it.

A local, a parameter held by value, or an element of a local array can hold
it; a local object, of what its constructor or a member function keeps in
it, only outside a coroutine and when what it holds doesn't leave the
function: a member function called on it, or a member of it read as a number
or read through, also in a closure that stays local, is its own use, unless
what it gives can hold a reference or a pointer, by its type, and leaves; a
copy of a part of it that can't hold one either, a value of its own, ``return
Report.m_Stats;``, carries nothing it holds; a
copy, a return, a reference to it or a pointer of it given on, anywhere,
makes it leave, also ``return *View.m_pValue`` of a function that returns a
reference, a getter's result returned, or an array of them captured by a
closure that leaves; a value copied out of it can be stored anywhere; what
isn't evaluated, ``sizeof(View)``, isn't a use. So can a closure that
stays local, which ends with the function before it suspends, as one
classifier of each use of it tells, the same that tells
:doc:`malterlib-coroutine-thread-local-reference
<coroutine-thread-local-reference>` where a closure runs. Each use is a call,
by its call operator, also named or with it as the explicit object, by
``std::invoke``, or of what only gives it back, ``fg_Move(fRead)()``; an
inspection, a conversion to ``bool``, a presence check, ``if (fRead)`` or
``fRead.f_IsEmpty()``, a comparison, or ``sizeof`` or ``decltype`` of it; an
alias, a local reference to it, a local it is copied to as it is made, a
temporary, or a local or temporary function object of
``SynchronousFunctionTypes`` of the options file
(:doc:`../../MalterlibOptionsFile`) made of it or assigned it,
``TCFunction<bool ()> fRead = [&] { ... };`` or ``fRead = [&] { ... };``,
whose uses are classified the same way; a local one is a slot of closure
values, which holds the closure from where it is made with it or assigned it
to where it is assigned another callable, ``nullptr`` or another function
object, or is cleared, by a member function of it that can change it, has no
parameters and gives nothing, ``fRead.f_Clear()``, on the ways it reaches, and
only the uses it reaches are the closure's: a later callable given away,
``fRead = [] { return 0; }; fg_Save(fRead);``, isn't; a local reference bound
to it, ``auto &fAlias = fRead;``, is a second name of that slot, through
which it is called, given away, assigned or cleared as through its own; a
giving to a
parameter of a function that only calls it, which its body tells by the same
classifier, also through a temporary function object of such a type,
``fg_Run([&] { ... })`` of ``void fg_Run(TCFunction<void ()> const &)``,
``fg_ForEach(Items, [&](auto &) { ... })``; a capture by another closure that
stays local itself, whose uses of the capture in its body are classified the
same way, ``auto fBatch = [&] { fg_ForEach(Items, fVisit); };``, or by itself, through
the function object it is in, to call itself, ``fVisit = [&](int _Depth) {
if (_Depth) fVisit(_Depth - 1); };``, whose uses in its body are its own; or an
escape, anything else, also a copy of the closure, ``auto fCopy = fRead``. A closure
stays local when no use, also of an alias or in a capturing closure, escapes,
or when it is only given to make a local guard of one of
:option:`ScopeExitHelpers` that is only run or cancelled, ``auto Cleanup =
g_OnScopeExit / [&] { ... };`` or ``auto Cleanup = fg_OnScopeExit([&] { ...
});``; in a coroutine, not when a suspension that can
run is in its captures or in what calls it, or comes while a local it is in,
or the guard, is alive; of a local function object of
``SynchronousFunctionTypes``, while it holds the closure, not before it is
assigned it, ``TCFunction<int ()> fRead; co_await fg_Work(); fRead = [&Data]
{ ... };``, nor after it is assigned another or cleared, unless a copy of it
holds it then. What can't run, in a branch a
constant doesn't take or after a return, also by the control flow of a
lambda, isn't reported, also in a member initializer. The storage and what
a pointer stored in it points to are told apart, as the coroutine check tells
them: what a local array or aggregate holds is what it is made with, and a
function given a reference to a pointer that it reads stores the pointer's
value, not the storage it refers to. What a default argument or a default member
initializer gives, also what it evaluates, is checked where it is used and
reported there, of a default constructor the compiler defines where what it
makes is constructed, once for each place, and a call through a local pointer to a function
or a member function as a call of that function: to recognise thread-local data, the function the shared
tracked-local routine says it holds, or where that can't be told (a local captured by reference) the one
an unchanged local is made with; as a proof (a return declared ``DMibReturnsThreadLocal``, the given-thread
exemption), only what the routine tells. A pointer stepped, ``++pValue`` or ``pValue += 1``, points
where it did. A generic lambda is checked as instantiated. A function of
:option:`ThreadLocalFunctions` may return it by any type, and the member
functions of :option:`ThreadLocalTemplates` aren't checked.

A variable or a member that holds one of :option:`ThreadLocalTemplates` of a
class for each thread, also as an argument of another template,
``TCAggregate<TCThreadLocal<CData>>``, each of them, also in an argument pack
or a member of a template's instantiation, and an object made on the heap
that holds one, is reported when the class isn't one, in an instantiation of a
template where code that isn't a template's made it, a factory's call,
of :option:`ThreadLocalTypes`: only those are taken as thread-local data, in
every translation unit alike, also one that sees the class through a function
that gives it but not the template. Add it to :option:`ThreadLocalTypes` in
the options file, or hold a struct of its own for the thread instead, also of
a class that is used as ordinary data too. A template's class, like
``TCStr<...>``, and a type that isn't a class aren't reported; what one of
:option:`ThreadLocalFunctions` gives of them is still thread-local data.

Nothing is reported in a translation unit with an error that stops it from
compiling: its control flow isn't built, and what the errors leave can't be
relied on.

.. example-options malterlib-thread-local-storage.ThreadLocalTypes: 'CConcurrencyThreadLocal'

.. example-check

  struct CConcurrencyThreadLocal
  {
    int m_Value;
    int *m_pValue;
  };
  CConcurrencyThreadLocal &fg_ConcurrencyThreadLocal();
  thread_local int t_Value = 0;
  thread_local int *t_pValue = nullptr;
  struct CView
  {
    int *m_pValue;
  };
  struct CHolder
  {
    void f_Set(int *_pValue) { m_pValue = _pValue; }
    int *m_pValue = nullptr;
  };
  CView g_View;
  CHolder g_Holder;
  int *g_pValue = nullptr;
  void fg_Member()
  {
    g_View.m_pValue = &t_Value; // warning: stored in a member of a global
  }
  void fg_Global()
  {
    g_pValue = &fg_ConcurrencyThreadLocal().m_Value; // warning: stored in a global
  }
  void fg_Setter()
  {
    g_Holder.f_Set(&t_Value); // warning: stored by a function whose body stores it
  }
  void fg_Aggregate()
  {
    CView View{&t_Value}; // warning: a member of a local by aggregate initialization
    (void)View;
  }
  void fg_Local()
  {
    int *pValue = &t_Value; // fine: a local
    (void)pValue;
  }
  void fg_ThreadLocalItself()
  {
    t_pValue = &t_Value; // fine: what is thread-local data itself, of the same thread
  }
  void fg_NotRun()
  {
    if (false) // fine: what can't run
      g_pValue = &t_Value;
  }

Not reported is what is thread-local data itself, of the same thread, like
what a ``TCThreadLocal`` of a pointer holds or a ``thread_local`` variable,
also an object an accessor gives, ``g_View.f_Get()->f_Set(&t_Value)``, not
what a pointer it holds points to, ``t_pHolder->f_Set(&t_Value)``, and the
own storage of the classes below, also a member of a member of one or of a
base of it, not what a pointer it holds points to,
also as it is initialized, through a local reference to it, a setter called on
it, an object assigned to it, or the capture of a closure held in it, nor a
member of the following, what their constructors keep in the object (what
they store elsewhere still is):

- a thread-local type itself, like ``CConcurrencyThreadLocal::m_SystemThreadLocal``;
- a class that derives from one of :option:`ThreadLocalHandlerTypes`, like
  ``CCoroutineThreadLocalHandler``, which the coroutine runtime suspends and
  resumes with the coroutine, on the thread it resumes on;
- one of :option:`ThreadLocalScopeTypes`, a scope that keeps a reference to it
  and that :doc:`malterlib-coroutine-thread-local-reference
  <coroutine-thread-local-reference>` reports alive across a suspension.

Relying on the verifying checks
-------------------------------

The annotations this check credits are verified by another check, from
their declarations alone at the uses here: its credit of ``DMibReturnsPart`` relies on :doc:`malterlib-actor-phase <actor-phase>`, which verifies it, being enabled. A configuration that
enables this check without it credits annotations nothing verifies.

The ``return`` statements of functions declared ``DMibReturnsThreadLocal``
or ``DMibReturnsGivenThreadLocal`` are verified by this check under its own
effective :option:`ThreadLocalFunctions` list. With different per-check
lists, an annotation on a function this check's list names isn't verified
(the listed rule applies to it here), though
:doc:`malterlib-coroutine-thread-local-reference
<coroutine-thread-local-reference>`, when its list doesn't name the
function, credits the annotation.

A pointer to a function declared ``DMibReturnsThreadLocal`` or
``DMibReturnsGivenThreadLocal`` that leaves the function it is formed in
loses the annotation: what a call through it gives isn't known to be
thread-local data, so a reference to it kept across a suspension would not
be reported. It is reported where it leaves: given to a call (but a
recognised move or forward, whose result is followed), stored anywhere but a
local of the function (a member, a global, also in its initializer, a
capture of a closure that isn't called in place), returned. Kept in a local
of the function and called through it, it is followed: the call gives what
the function gives. The explicit opt-out is to name the function through
``fg_Unannotated`` (a function declared ``DMibDropsAnnotation``):
``fg_TakeFunction(&fg_Unannotated(fg_Hidden))`` is not reported.

Options
-------

.. option:: ThreadLocalFunctions

   As of :doc:`malterlib-coroutine-thread-local-reference
   <coroutine-thread-local-reference>`. A function of it may return the data
   by any type, and so may a function declared ``DMibReturnsThreadLocal`` or
   ``DMibReturnsGivenThreadLocal``: that, not a list entry, is what to write
   on an accessor of Malterlib's whose return is reported as "returned as a
   type that isn't a reference to a thread-local type".

   An annotated function is verified function by function against
   declarations, never by the bodies it calls: each ``return`` of
   ``DMibReturnsThreadLocal`` must give null, a ``thread_local`` variable or
   a part of it by containment, what a function declared so (or listed and
   called with nothing but its object) gives, or a local reference or local
   pointer each of whose values is one of those, through conditionals, commas,
   conversions and a braced initializer of one value (``T *p{nullptr}``, ``T
   *p{&t_X}``, ``T &r{t_X}``, ``return {&t_X};``, round 361), also an explicit cast of such a pointer to another
   pointer type (it designates the same storage, like a slot cast from
   ``void *``); one of ``DMibReturnsGivenThreadLocal`` must give what a
   function declared so, or listed and given the thread, gives, the same way,
   never the calling thread's. Anything else is reported at the ``return``.
   The primitives themselves (a platform slot turned into a pointer, raw
   per-thread storage, a given-thread function that returns the caller's data
   when the thread named is the caller) can't be proven by any list: they are
   the axioms, and each states so with a ``NOLINT`` at its ``return`` that
   says it is the primitive. What a callee declared ``DMibReturnsPart``
   gives, when what it names is thread-local data, is thread-local data, also
   where it is kept.
   A reference or pointer to a thread-local type alone proves nothing there,
   nor does a function whose body gives the data without the annotation. The
   annotation must be on the first declaration and alike on an override;
   otherwise it is reported. The override rule is decided on the classes
   clang instantiates, every instantiated member function that overrides,
   also without the ``override`` keyword, of a nested class of a class
   template, of a partial specialization, and of a local class in an
   instantiated body, a generic lambda's too. An explicit specialization, and
   anything instantiated from a member template specialized for one
   instantiation of its class, is told by its own first declaration; stated only on a later one, it is
   reported and credits nothing. Conversions are as in B, an
   implicit one to ``void *`` included. A tracked local is proven by its
   reaching values, also loaded through a conditional, a comma or a
   recognised move, ``return b ? p : q;``, and a copy of a conditional of
   iterator or handle locals by each arm alike, ``return b ? It1 : It2;``. A
   static ``thread_local`` data member named through member access,
   ``g_Holder.ms_Plain``, is that variable, and a structured binding of a
   ``thread_local`` decomposition names what it binds, a part by containment
   when that is a member or an element held in it, also of a reference
   decomposition bound to a ``thread_local`` variable, ``auto &[a, b] =
   t_Array``. The shared summaries of the flow are kept per ThreadLocalFunctions
   list, so neither thread-local check sees what was worked out under the
   other's list. Null is the lists' one
   definition: a null pointer constant or a value-initialized pointer,
   ``return {};``, ``P()``, ``CPlain *p{}``. What a ``DMibReturnsPart``
   result is follows the one classification of :doc:`malterlib-actor-phase
   <actor-phase>`: a place is judged as the part is; the value a part holds
   (a copy of an iterator or a record, a reference into what a raw pointer
   slot points to) as a load of the part, so a copy out of a thread-local
   place through such a callee is not proven, as written directly; of a
   handle or iterator part given back by reference or pointer, both: every
   report of either reading, the place and what it points to, also of a
   callee with no body in the translation unit. A local initialized,
   assigned or copied from such a call (also a member of an aggregate made
   of one, a lifetime-extended reference, a structured binding) holds what a
   copy of the argument would hold, of an unknown part of it when the types
   differ; of the member form what that member of the object holds; an init
   capture made of such a call alike. An object made in an argument given to
   a parameter declared a part, or that a member function declared so is
   called on, ends up where the call's result does, as through a recognised
   move (round 346). A read written inline on such a call
   goes the same way as through a local, of a copy of a named local what
   its member holds, of another type each member of fitting type of the
   argument. A conditional between two records isn't followed, with or
   without the annotation, and the coroutine check doesn't follow a member
   two levels deep in a temporary, with or without it (known gaps).
   A call through a local function pointer is a call of the function it
   holds only when every value that reaches the call, by the shared
   tracked-local routine, is that same function (also a pointer changed
   through a reference bound by braces or a reference member of an
   aggregate is told); otherwise it proves nothing, in list D, the
   given-thread form and the credit alike.
   For a call of a callee declared ``DMibReturnsPart`` the walks of the
   thread-local checks use EITHER what they find without the annotation OR
   the annotation, never a mixture. Where the walk without it can tell what
   the call gives, every body that can run is seen and followed and no
   override that can't be seen can run (a non-virtual function, or a virtual
   one whose call can only reach seen bodies; decided by the bodies being
   visible, not by their summaries, so a body whose summary is still being
   worked out in a recursion or a mutual recursion is visible, and the
   result doesn't depend on the order of definitions), that answer is used alone,
   exactly as if the function weren't annotated, so the annotation removes
   nothing these checks report without it; :doc:`malterlib-actor-phase
   <actor-phase>` still verifies the body against the annotation. Only
   where it can't tell (a declaration with no body in the translation unit,
   a virtual function that may be overridden) does the annotation supply
   the answer. There it
   gives SOME part of the argument, not which (handed over to the flow of
   the argument, a place in a record of another type is each slot of
   fitting type anywhere in it, read by its path as the access written on
   the argument is, also of a holder copied from another local or reached
   through a pointer local, and a member read through a pointer to such a
   part is taken to that member): a member read through its
   result is at an unknown place in the argument's object, anything stored
   anywhere in it, and a store through it can be in any slot of the
   object whose type its value can be, of a record each member's value in
   any slot of fitting type, the slots found through by-value members,
   bases and arrays at any depth by their element type; such a store at an
   unknown position is a weak update, which only adds a possible value to
   each slot it could have hit and never replaces or covers what is known
   of a slot, and a record copied through it may hold in
   each member anything of fitting type stored anywhere in the object, also
   through a local reference, pointer or structured binding bound to the
   result, read and written exactly as the inline form: such a binding to a
   part at a place that can't be told never designates the whole object, a
   write through it being a weak update whatever the object is (a record, an
   array of pointers, a scalar slot). The object a pointer argument points to
   is found through the flow, as the access written on the argument
   (``pH->m_Ref``) finds it, not only when the argument is written
   ``&Local``, also when it is given as ``*pL`` or ``pL[0]`` to a reference
   parameter or as the object, and a handle given by value from a named local
   is that local; where the flow can't tell either, the call is judged as
   without the annotation; what the thread-local types identify of its
   result, and what is told about the arguments the parts name (and about
   the object, when the object or the member form names it), stay told,
   while what the unannotated call tells only through the fallback for an
   unknown result (an unseen member function's reference result taken as an
   unknown part of its object, the type fallback) is replaced by the declared
   parts, which the verification of the function's returns proves where it
   is defined; and its result is in addition thread-local data when the parts
   it names are:
   a call of a callee so declared is judged exactly as the same expression
   written on the argument itself, never more leniently (the fall back to
   the type rule is decided from what is found without the parts, also
   through a reference member); a function still on ThreadLocalFunctions has
   no thread annotations, at the one place they are looked up, in the credit
   and the verification alike, and the listed rule alone applies to it, its
   ``DMibReturnsPart`` parts not consulted in the verification of a return
   either (what the
   checks share of the walks it changes is kept per list); a
   materialized temporary is never thread-local data as a place, a
   reference to a temporary pointer slot, only the value loaded from it is
   judged; a reference that extends a temporary is a local holding its value;
   a tracked local of class type, an iterator or handle, is proven by the
   lists' routine, also through the copy or move at its return, and a copy
   or move of one out of any other place (a ``thread_local`` variable, a
   member) is a load of that place, judged as a pointer read from it; a
   callee that names ``DMibReturnsPart`` parts never stops the walk before
   they are added, also when its object is of a named thread (the callee
   declared ``DMibReturnsGivenThreadLocal`` aside); a reference
   to plain data is judged by its initializer; clang's bookkeeping nodes
   around a call, also the binding of a temporary with a destructor, are
   looked through;
   a callee declared both ways is proven by its thread-local annotation; in
   the given-thread form one declared ``DMibReturnsThreadLocal`` is never
   proven, whatever else it carries, and symmetrically one declared
   ``DMibReturnsGivenThreadLocal`` gives the given thread's data everywhere,
   its ``DMibReturnsPart`` parts not followed for thread purposes. Both thread
   annotations on one function are a misuse, reported at the declaration and
   credited as neither. The value of a local at a use is told by the one
   routine of :doc:`malterlib-actor-phase <actor-phase>` (tracked locals): a
   loaded conditional's arms are the pointers stored, not the slots. On a
   coroutine, by the one routine of :doc:`malterlib-actor-phase
   <actor-phase>` (a function whose body is a coroutine, never decided by
   the result type), the two annotations
   are a misuse, reported at the declaration and credited nowhere: what its
   future gives crosses a suspension, and possibly a thread, before the
   caller sees it; no ``co_return`` is verified and an awaited call gives
   nothing by them. On any other function whose result type has a promise they
   are credited, and verified, only when it is declared ``DMibNotCoroutine``,
   and reported at the declaration when it isn't. The annotation vouches for the result only:
   what the function is given is judged as for any function that stores it.
   The annotated member functions of one of :option:`ThreadLocalTemplates`
   are verified like any other (a primitive there takes a ``NOLINT``); their
   other uses of the data are where it is made.

.. option:: ThreadLocalTypes

   As of :doc:`malterlib-coroutine-thread-local-reference
   <coroutine-thread-local-reference>`.

.. option:: ThreadLocalTemplates

   As of :doc:`malterlib-coroutine-thread-local-reference
   <coroutine-thread-local-reference>`. Their member functions, which are
   their implementation, aren't checked.

.. option:: ThreadLocalScopeTypes

   As of :doc:`malterlib-coroutine-thread-local-reference
   <coroutine-thread-local-reference>`.

.. option:: ThreadLocalHandlerTypes

   As of :doc:`malterlib-coroutine-thread-local-reference
   <coroutine-thread-local-reference>`.

.. option:: ScopeExitHelpers

   Semicolon-separated list of the variables, by name, whose ``operator /``
   makes a guard that runs the closure it is given where the guard ends,
   ``g_OnScopeExit / [&] { ... }``, and of the functions that make one of the
   closure they are given first, ``fg_OnScopeExit([&] { ... })``. None is
   built in; Malterlib's options file has ``g_OnScopeExit``,
   ``g_OnScopeExitWithException``, ``g_OnScopeExitCatch``,
   ``fg_OnScopeExit`` and ``fg_OnScopeExitCatch``.

Each is also an option of all checks in the options file
(:doc:`../../MalterlibOptionsFile`).

The options `Engine` and `NewEngineRules`, which chose between the
annotation rules' old and new engines, were removed with the old engine: every
rule is verified by one engine. A configuration that still sets either is
reported as a configuration error naming the option, and the check runs as it
does without it; remove the option from the configuration.
