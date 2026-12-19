.. title:: clang-tidy - malterlib-actor-phase

malterlib-actor-phase
=====================

Verifies the phase contracts that the annotations of
``Mib/Core/TidyAnnotations`` declare. A phase is a part of the life of
an actor that, once it begins, lasts until the actor is gone:

- **Destroy**: the actor is destroyed. ``fp_DestroyInternal`` sets the flag
  that ``f_IsDestroyed()`` returns, then runs ``fp_Destroy``.
- **StopApp**: the app stops. ``f_StopApp`` sets ``m_bStoppingApp``, then runs
  ``fp_StopApp``.

The flags are only ever set, not cleared, also not by an output of assembly,
``asm("..." : "=m"(mp_bStopped))``, so what runs in a phase, and what it starts, like
a lambda or a call of the actor itself, runs with the flag set. That lets
``malterlib-coroutine-actor-reference`` accept data that is only removed in a
phase, when a guard of the phase, like ``fp_CheckStoppedOrDestroyedOnResume``,
ends the coroutine on resume once the phase began; one called on the object
or given it, ``fs_CheckDestroyedOnResume(pThis)``, only when that can't be
null: ``fs_CheckDestroyedOnResume(bKeep ? this : nullptr)`` and
``fs_CheckDestroyedOnResume(dynamic_cast<CApp *>(pBase))`` don't guard, also
through casts, local aliases, ``*&pMaybe``, helpers that give back what they
are given, ``fg_Move(pMaybe)``, and accessors, ``f_MaybeSelf(bKeep)``, as
:doc:`malterlib-coroutine-actor-reference <coroutine-actor-reference>` tells
what an expression is relative to the object. Another argument that can be
null, like a message, ``f_Guard(nullptr)``, or a member of the actor,
``fs_Guard(this, bKeep ? &m_Context : nullptr)``, doesn't change what it
guards.

The annotations:

.. example-skip the declarations of the annotations, which say nothing of a report

.. code-block:: c++

  // The flags, and the guards that end a coroutine on resume once they are set.
  DMibActorPhaseFlag(Destroy) bool f_IsDestroyed() const;
  DMibActorPhaseFlag(StopApp) bool m_bStoppingApp = false;
  DMibActorPhaseGuard(Destroy) TCFuture<COnResume> f_CheckDestroyedOnResume() const;
  DMibActorPhaseGuard(Destroy, StopApp) TCFuture<COnResume> fp_CheckStoppedOrDestroyedOnResume() const;

  // What sets the flag and then runs the phase, which is trusted.
  DMibActorPhaseEntry(Destroy) TCFuture<void> fp_DestroyInternal();

  // Functions that run only in one of the phases. An override has the phase
  // of the function it overrides.
  DMibActorPhase(Destroy) virtual TCFuture<void> fp_Destroy();
  DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();

  // A collection whose entries are removed only in the phases, and, with
  // Owner, by the call that added them.
  DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;

The names in the annotations are ``Destroy``, ``StopApp`` and ``Owner`` (in
any case); any other name, like ``DMibActorEntries(Destory)``, names nothing
and is a misuse, reported once at the declaration: the name is ignored, so
what it was meant to say is neither verified nor credited.

Each translation unit verifies what it uses, and the declarations are in the
headers that each one sees, so together they verify the whole program:

- What an object made where it is runs, its constructor and destructor, and
  the member functions they call on it, ``~CStop() { f_Cleanup(); }``, can
  start the phases of the own actor, through what it is given or keeps,
  ``m_pThis->f_StopApp()``, not its own.
- An override runs in its own phases and in those of each function it
  overrides. A pointer to a ``DMibActorPhase`` member function must be called
  right away on the own object, like ``(this->*&CApp::fp_DestroyAll)()``.
- A ``DMibActorPhase`` function is only used in a function whose phases are
  all among its own, a ``DMibActorPhaseEntry`` of them, or a lambda made in
  one, and only on the object of the actor whose phase it is: ``this``, what
  is proven to be it by what it is made from, not by its name: the member
  ``m_pThis`` that the framework macro ``DMibDelegatedActorImplementation``
  declares (told by the macro its declaration is written in), read on such an
  object, and a local or a lambda's capture initialized from one of them and
  never given another value, ``auto pThis = m_pThis``, ``[pThis]``; a local
  named ``pThis`` given another object, a parameter ``_pThis`` of a member
  function or a member ``mp_pThis`` of an actor that points to another actor
  is another object. A pointer or reference parameter, or a pointer or
  reference data member, declared ``DMibOwnActor`` is the actor its function
  or object works for, ``CInternal(DMibOwnActor CApp *_pThis)``,
  ``DMibOwnActor CApp *m_pThis``, read on such an object: what is given to it
  is verified where it is given, each argument of a call or a construction
  (also through a construction function of ``ConstructionFunctions``,
  ``fg_Construct``, ``fg_ConstructObject``, ``std::construct_at``,
  ``std::make_unique``, ``std::make_shared``, a container's
  ``emplace_back``, by the class it constructs and the arguments it gives
  its constructor, verified at the call; the construction inside it is its
  own) and each store into the
  member (a constructor's initializer, its default initializer, an
  aggregate's initialization in every form clang has for it: braces,
  parentheses ``CAgg Agg(p)``, ``CAgg(p)``, ``new CAgg(p)``, and the
  construction functions above deducing or naming an aggregate, by its
  members after its bases; an assignment, a copy of the object) must be the
  own object of the code that gives it or what that object holds by value, as
  a call of a static or free function of a phase is verified, or null; a use
  that changes a pointer member otherwise, and a pointer formed to a function
  with such a parameter, are reported (a reference member can't be bound
  again: what a use changes through it is the actor, and its initializer is
  its one store). A copy of an object with such a member is
  reported at its class's copy constructor or assignment (once, at the class
  where they are implicit): the object copied may be another actor's. It is a
  misuse, crediting nothing, on what isn't a pointer or a reference, on a
  static data member, on a later declaration of a function only, on a
  lambda's parameter and on an override of a function whose parameter isn't
  declared alike. (Until the code carries the declaration, three kinds keep
  their status by name where it isn't written: a parameter named for it,
  ``_pThis``, of a static or free function of a phase, whose calls are checked
  as below, or of a constructor of a helper class that doesn't derive from
  ``CActor``, and a pointer member named for it written by hand in such a
  helper, like a ``CActorInternal``'s ``m_pThis`` or a guard made with
  ``this``.) A stated limit: an actor parameter of a static or free function given on
  through ``fg_Construct``'s forwarding reference, or as ``&_App`` of a
  reference parameter, is reported at that construction inside the function,
  not at the function's callers; a forwarding template that constructs with
  what it is given and isn't of ``ConstructionFunctions`` is reported inside
  the template, so in a library's header, where the report isn't shown, not
  at all: list such a function (Malterlib's ``TCMap::operator[](Key,
  Params...)`` constructs in ``TCMapNode``'s constructor, which isn't the
  listed function's own body, and stays reported there). Also a parameter of a static or
  free function given the object of the actor it runs on, ``CApp *_pApp``
  (see :doc:`malterlib-actor-dispatch-this <actor-dispatch-this>`), also cast
  to another class of it, and either value of a conditional when both are,
  ``(bChoose ? this : pOwn)``, the one a constant condition chooses, the right
  of a comma, and what that holds by value or owns: a member, also of a
  member, an element of an array member, or what an owning pointer member
  points to, unless that is another actor, not what a pointer or reference
  member points to, ``m_pOther``, also through a local alias of it, as
  :doc:`malterlib-coroutine-actor-reference <coroutine-actor-reference>`
  tells what an expression is relative to the object. A static or free function of
  phases that is given an actor, like ``fs_Clear(pThis)``, must be given the
  own object, also for what is part of an actor, like ``fg_Clear(&m_State)``
  and not ``fg_Clear(&pOther->m_State)``, also through a local pointer to it,
  ``auto *pState = &pOther->m_State``, each value it can be by itself, the
  values of a conditional, also through a cast, a comma or a local alias,
  ``CState *pState = bOwn ? &m_State : &Local``, where a local isn't
  another actor's, and called right away: a pointer to
  it can be called by another actor. An override with phases, also one in
  an instantiation of a template, ``TCApp<CBase>::f_Clear``, also
  annotated on its definition or inherited from one of the functions it
  overrides, runs in those of all of them, so each must be annotated too:
  callers of one that isn't may call it in any phase.
- A ``DMibActorPhaseFlag`` member, also a static one, through its definition
  outside of its class too, or a structured binding of it, is only set to
  ``true`` (and what that assignment gives is the flag too, and so is what a
  function gives back of it, ``fg_Const(m_bDestroyed)``), and no pointer to
  it as a non-const member, like ``&CApp::m_bDestroyed``, is taken: by
  assignment of what is true, also a constant, ``bFlag = c_bYes``, by or-ing,
  ``bFlag |= bOther``, also in the value, ``bFlag = bFlag || bOther`` or
  ``bFlag = bOther || true`` (not when what is or-ed after the flag suspends,
  ``bFlag = bFlag || co_await fg_Work()``, which assigns what the flag was
  before it was set while suspended, nor when it starts the phase, ``bFlag =
  bFlag || f_Begin()``, also by setting the flag in a function it calls,
  which sets the flag before it is assigned what it was), or
  for an atomic, ``store(true)``, ``exchange(true)`` or
  ``compare_exchange_strong(Expected, true)``, and for Malterlib's,
  ``f_Store(true)``, ``f_Exchange(true)`` or
  ``f_CompareExchangeStrong(Expected, true)``, also of a constant that is
  true, ``store(c_bYes)``. Its other non-const
  member functions and operators, like ``store(false)`` or ``++``, and binding
  it to a non-const reference or pointer, can clear it. So can a const view of it cast to a non-const one,
  ``const_cast<bool &>(bStopping) = false``, also through a local pointer to
  const, ``*const_cast<bool *>(pStopping) = false`` or
  ``const_cast<bool &>(pStopping[0]) = false``, also a reference bound to what
  it points to, ``bool const &bAlias = *pStopping``, and copies of it,
  ``bool const *pCopy = pStopping``, also a reference to it,
  ``bool const *&pAlias = pStopping``, also as a value of a conditional or the
  last of a comma, ``bChoose ? pStopping : &bLocal``, where it still points
  there; one cast to a pointer that isn't const and kept is reported where it
  is cast. An object that holds such a member (by value, in a base, in the
  elements of an array, or through an owning pointer of ``OwnerTypes`` that
  isn't to an actor) overwrites it where it is assigned, swapped, exchanged,
  cleared or reset through its owner (``mp_pState.f_Clear()``,
  ``mp_pState = nullptr``: an owner of ``OwnerTypes`` assigned ends what it
  owned) or destroyed by its destructor's call, all at what is written
  there; an assignment by an ``operator=`` from what holds no flag,
  ``mp_State = 0``, is no such overwrite: what the operator writes of the
  flag is judged in its body, where that is compiled, and is not seen
  otherwise. It takes or overwrites the flag where it is moved out (bound to
  a reference to non-const rvalue: a parameter of that type, also the object
  of a member function qualified ``&&``, ``fg_Move(mp_State).f_Consume()``,
  and an explicit object parameter of that type), made again where it is or
  its bytes written (``new (&mp_State) CState{}``, ``std::construct_at``,
  ``memset``, ``fg_MemClear(mp_State)``) or ended by ``delete``, also
  through a pointer to a base with a virtual destructor (which ends the
  derived object: of a pointer whose object can't be told, when a class of
  the translation unit derived from its class holds a flag), wherever the
  check follows the object to: an accessor's result (one that can't be told,
  of a bodiless accessor, is a holder of the type it is taken as; of a class
  made with the holder's class whose layout can hold one, T8, it may be one),
  a local alias, a pointer, also one that can point to anything (``void *``,
  a pointer to a character or byte type, a pointer to any type that isn't
  the holder's class, a base or a derived class of it, ``int *``, and one
  made from an integer) (the same as for an object that holds a collection
  declared ``DMibActorEntries``); not a temporary of the full expression,
  ``mp_State = {}`` moving from ``{}`` (a temporary bound to a reference,
  ``CState &&rTemp = CState{}``, lives as a local and is judged as one), nor
  what an rvalue-reference parameter refers to, which its caller's binding
  moves.
- ``DMibActorPhase``, ``DMibActorPhaseEntry`` and ``DMibActorPhaseGuard`` are
  read from a function's first declaration, which every caller sees, also for
  its body and for whether the function may remove from a collection declared
  ``DMibActorEntries``: one answer for both rules. One written on a later
  declaration that isn't on the first, or that differs from it, is a misuse
  reported there ("declare it so there, the same on every declaration"), and
  its body runs in the first declaration's phases. ``DMibActorPhaseEntry`` is
  the framework's: only a non-static member function of the class that holds
  the flag of each phase it names (``DMibActorPhaseFlag`` declared in that
  class, on a member function or a data member, or in what it holds by value,
  not inherited from a base), like ``CActor::fp_DestroyInternal``
  (``f_IsDestroyed``) and ``CDistributedAppActor::f_StopApp``
  (``mp_State.m_bStoppingApp``), begins a phase. On any other function, a
  user's function of a class derived from an actor among them, it is a misuse
  reported at the written declaration and credits nothing: the function runs
  in no phase (its removals are reported), and the coroutine rule treats a
  call of it as a normal one. A phase annotation (``DMibActorEntries``,
  ``DMibActorPhase``, ``DMibActorPhaseEntry``, ``DMibActorPhaseFlag``,
  ``DMibActorPhaseGuard``) written twice on one declaration with different
  phases is a misuse: only the first is read.
- A collection declared ``DMibActorEntries`` loses entries only as the section
  "Collections declared DMibActorEntries" below says.

How ``DMibSetInConstructor``, ``DMibActorEntriesOf`` and ``DMibStaticStorage``
are verified, like Rust's borrow checker: one function body at a time, by a
closed list of what each may do. Everything the list doesn't name is reported;
when correct code is reported, the answer is a ``const``, an annotation, or the
direct form. A function, a member function, or a capture-less lambda
converted to a function pointer, with a parameter declared
``DMibStaticStorage`` or ``DMibActorEntriesOf`` (the annotations whose
arguments are verified at each call) is reported where it is named, but as
the callee of a direct call and in an actor call, ``Actor(&C::f, ...)``,
``Actor.f_Bind<&C::f>(...)`` or ``Actor.f_BindByValue<&C::f>(...)``, whose
arguments are verified as the member function's parameters: a call through
a pointer to it can't be verified. Such a bound call holds REFERENCES to its
arguments and gives them to the target when it runs. Kept is about the bound-call
object: it is a temporary of its full expression in three uses only: the
operand of ``co_await`` (through parentheses and recognised moves); a member
function or conversion of its own called on it (``f_Call()``, the conversion
to a future, which runs the call there, ``TCFuture<int> F = Actor(&C::f,
r);``, ``return Actor(...);`` from a future-returning function,
``f_Dispatch``, and the operators that give an object holding it, judged in
turn); a discarded expression statement, not the value of a statement
expression, which is handed on. Given as an argument it is kept when what it
is given to holds it: the left side of an assignment, ``g_Bound =
Actor(...)``, an object under construction, a member function of an object
whose type holds or can refer to it; given to a free or static function,
the parameter's declaration decides: a recognised move or forward gives it
back, a reference or pointer to const keeps nothing unless it is declared
``DMibKeepsArgument``, a parameter declared ``DMibRunsGivenFunctionInPlace``
runs it during the call, and any other parameter (by value, an rvalue or
forwarding reference, a C-variadic argument) can keep it; an object of the bound-call type outliving it
(a variable, a member, a field, a capture of that type, also ``auto``,
through braces, a conditional, a comma or ``new``, or returned from a
function returning it) is kept, and then an argument is proven only by an lvalue naming an annotated
declaration: never a prvalue, whose temporary is gone when the call runs, nor
a local's current value; ``f_BindByValue<&C::f>`` copies them at the bind
and is judged where it is written. Kept FOLLOWS the bound call into every
object whose type holds it by containment or can refer to it, by its type:
what a call, a member access or a constructor of it gives, Malterlib's
``Actor(&C::f, r) % "msg"`` (a ``TCFutureWithExceptionTransformer`` holding
it by value), ``Actor(&C::f, r) + Actor(&C::g)`` (a ``TCFuturePack``) and
``.f_Wrap()`` (a ``CNoUnwrapAsyncResult`` holding a pointer to it), is judged
by the same list, so ``co_await (Actor(&C::f, r) % "msg")`` and
``(Actor(&C::f, r) % "msg").f_Dispatch()`` run it in their full expression
and ``auto Kept = Actor(&C::f, r) % "msg";`` keeps it; a call giving
anything else, a future, runs or takes it there. An object that refers to it
in a way its type doesn't show (through ``void *`` or a type-erased
callable) isn't followed. A stated limit: the LIFETIME of what a
kept by-reference bound call refers to isn't verified by these annotations;
one that outlives an automatic variable it was given, annotated or not,
dangles, and the annotation vouches for the value only. Annotated slots read through a
conditional are a load of each arm; a member of a declared owner is stepped
into alike through ``.`` and ``->``. A stated limit: a callee given a temporary bound call that keeps it
beyond the full expression. Every constructor clang makes, the inheriting
constructor of ``using Base::Base`` too, is verified for the members it
makes, reported at what declares it. The object and parameter forms of
``DMibReturnsPart`` prove nothing through ``this``, a parameter's address or
a local naming the object once it is indexed or offset (``this[1]``, ``p +
1``). Naming a data member of a declared owner on the path of a
``DMibSetInConstructor`` member, one that is a part of it (not ``mutable``,
not a reference), is reported where it is named, whatever is then done with
it, also only read and also in a constructor: the owner's internals aren't
followed. What an argument holds is judged by its
own object, found through the body's local references and pointers and
both arms of a conditional; at a declaration (a parameter, a member, a
global, a call's result) by its declared type: that an object reached
through a declaration of a base type may be of a derived class is beyond
what one body can know (a stated limit). An iterator of an owner is told by
structure, never by its class's name: what the owner's ``begin`` / ``end``
forms (also ``f_GetIterator...``) return, or a class it declares that can be
dereferenced.

- Within a body a value is followed through tracked locals: a local or
  parameter of pointer, iterator or reference type that nothing takes the
  address of, binds a non-const reference to, or captures by reference in a
  lambda that isn't called where it is made. At a use of such a local, the
  values that can reach the use count. A local that isn't tracked proves
  nothing, and holding a view of an annotated member, it is reported where it
  becomes untracked (``int **pp = &p``). One routine tells the value of a local
  at a use for every list here and for
  :doc:`malterlib-thread-local-storage <thread-local-storage>`: a local of
  class type, an iterator or a handle, is tracked only while every use of it
  is one of a closed list of reads (``*It``, ``It->``, a const member function,
  a comparison, copying it, and a step, after which its value proves nothing);
  any other use (a member function that isn't const by any syntax, a data
  member named for anything but a load, ``.*`` or ``->*``, its address, a
  non-const reference) makes it prove nothing; with one initializer and only
  reads it is judged by that initializer; a
  local reference to a slot is followed to the local, judged by its values at
  the use, only when its initializer is the bare name of a tracked local or of
  another such reference (a conditional, a comma or a cast naming a local slot
  proves nothing); a conditional value keeps its value category and its load,
  so an arm of a loaded conditional is the pointer stored, never the slot; and
  one function tells which declaration a name stands for at a use, for the
  verification and the credit alike: walking every lambda between the use and
  the declaration, the declaration only when each captures it by reference, or
  by copy while not ``mutable`` and not of a reference variable (a by-copy
  capture of a reference is the closure's own copy of the object); a local
  reference followed to a slot stands for what the slot's name stands for;
  otherwise the name is an ordinary local of the lambda, neither the
  annotated declaration nor proven. Every name met in a proof is resolved
  this way before anything else. The values of a local at a use are decided
  once per (local, use), a pair met again while decided contributing nothing,
  so a loop stepping a pointer, ``p = p + 1``, costs as many steps as pairs;
  each pair is decided from depth 0, and one cut off by a depth limit isn't
  kept, so no answer depends on the order of the uses. Every tracked local,
  a pointer too, stays tracked only through a closed list of uses: a load,
  an assignment, compound assignment or step of the whole local, a
  comparison, binding to a reference to const (and of a class-typed one the
  reads above); any other appearance of its name, an inline-asm operand
  included, makes it prove nothing. The walk outward through lambdas for a
  local's values stops at the lambda whose body declares it. A local
  reference is a reference to a slot by its own referent type alone (a
  reference to plain data, ``CPlain &r = *p``, is judged by its initializer
  where it is made), and one that extends a temporary's lifetime is a local
  holding its value. One helper looks through what changes no value on the
  way into every proof: parentheses, implicit no-op conversions and clang's
  full-expression, cleanup, constant-expression and temporary-binding
  wrappers. The credit of an annotation at a use of a name is asked through
  one accessor that resolves the name, never of the declaration a name
  merely refers to (a copy a lambda holds isn't the annotated declaration). The credit side gets
  a local's values from the same routine, a local it doesn't track
  unresolved. A local reference is followed as a reference to a slot by its
  referent type, a pointer, an iterator or a handle (a class with ``*`` or
  ``->``); a reference to plain data is followed like any reference. A
  ``co_return`` reads what it names when the promise takes it by value; of a
  future giving a reference it is judged as ``return``. A brace construction
  of an aggregate collection is judged like the constructor form: what is
  value-initialized is empty, and each field or element, written or by its
  default member initializer, is judged by its DECLARED type (a reference
  field as a reference) by the same routine as a collection-call argument:
  null of any pointer type (also ``void *``, a
  function or member pointer), a proven entry, a key (``int m_Count = 0;``),
  a nested aggregate walked the same way, or the collection's own type made
  empty; a default-constructed object of any other class isn't empty.
  A value is discarded only in a closed list of statement positions: an
  expression statement in a compound statement or as the body or else of an
  ``if``, a ``while``, a ``do``, a ``for``, a range-for, a ``switch``, a
  ``case`` or a label, and a ``for``'s init and increment; an inline-asm
  operand, or any other position, is a use.
- Everything else is a boundary, decided by the declaration on the other side,
  never by a body: an argument and its parameter, what a call gives back, a
  store into a member, a global or a static, a ``return``, ``co_return``,
  ``co_yield`` or ``throw``, and a lambda that isn't called where it is made.
  A lambda called in place is followed only through its captures (by
  reference, the local itself); its parameters and its result are boundaries.
  A coroutine lambda, which can outlive the call that starts it, and a generic
  lambda, whose body is another instantiation, are never called in place:
  both are closures that leave. The instantiated call operator of a generic
  lambda is verified as a body of its own, except for what it does to a holder of a collection declared ``DMibActorEntries`` that entered it through a generic parameter, which is judged at the call (R4 of "Collections declared DMibActorEntries" below). An Objective-C block is a closure
  that leaves, never called in place: its body is verified as part of the
  function, a return in it is the block's, and what it captures is judged
  like a capture by a lambda that leaves, by copy, or by reference for a
  ``__block`` variable, which is then untracked. A reference that extends a
  temporary's lifetime is a local of the temporary's type made with its
  value, in every list: what is assigned to it reaches its uses, and its
  address or a non-const reference to it untracks it.
- ``DMibKeepsGivenFunction``, ``DMibReturnsPart``, ``DMibReturnsThreadLocal``
  and ``DMibReturnsGivenThreadLocal`` on a lambda or a lambda's parameter are
  a misuse, reported at the lambda and credited nowhere. Whether a
  declaration comes from a specialization the user wrote is one test for
  every annotation and every kind of declaration: it does when it, or
  anything it was instantiated from, is an explicit specialization (a class,
  a member class, a non-template member, a function template's), a partial
  specialization, or a member template specialized for one instantiation of
  its class, ``template <> template <class F> TCBox<int>::TCBox(F)``; such a
  declaration is covered only by its own annotation, in the class, the
  function and the parameter form alike. Every declaration
  rule (first declaration only, an explicit specialization only when it is
  annotated itself, an override annotated like what it overrides, down to
  which parameter and which member) holds alike for the function and the
  parameter form, also on instantiations. A misuse that the types decide
  (of ``DMibReturnsPart`` a slot, a parameter by value, a result that can't
  be a part or an owner by value; of ``DMibStaticStorage`` a reference to a
  pointer or another value) is decided on each instantiation when the
  written declaration is a template's, and reported once at the written
  declaration.
- The same object is told by an object path: ``this`` (also ``this->`` and
  ``(*this).``), a by-value member of a path, a pointer or owner member of a
  path dereferenced (``mp_pInternal->``, the pimpl form, on the stated
  assumption that it isn't pointed elsewhere in the body; the ``Owner`` credit of ``DMibActorEntries`` doesn't assume it: R5 below), and a local
  reference or pointer made once from a path and never assigned. Nothing else
  is a path: a parameter, a by-value local, an array element, what a call
  gives, a conditional.
- A move or a forward is recognised as clang knows the standard's
  (``std::move``, ``std::forward``, ``std::addressof``) and by the
  MoveFunctions and ForwardFunctions options for Malterlib's free functions;
  no callee is recognised by reading its body or by any other name.
- Templates are verified as clang instantiated them, as the rest of these
  checks decide: code that isn't a template, and each instantiation, never an
  uninstantiated template, so a template nothing instantiates isn't
  verified. In an instantiation ``this`` isn't dependent, so the member bodies
  of a class template are verified like any other, except for what they do to a holder of a collection declared ``DMibActorEntries`` that entered them generically, which is judged at the call (R4 of "Collections declared DMibActorEntries" below). A report is made once for
  each place and message, whatever number of instantiations make it. Code
  that can't run, a branch an ``if constexpr`` discards or a constant
  condition never takes, isn't verified. Nothing is verified in a translation
  unit that doesn't compile.

A result annotation on a coroutine, a function whose definition's body is a
coroutine or, from a declaration, whose result type the language finds a
promise for (a future of :option:`FutureTypes`, a class that declares or
inherits ``promise_type``, or one a specialization of
``std::coroutine_traits`` is declared for, partial ones included, as
Malterlib's ``TCAsyncGenerator`` and ``TCWrapped``), is a
misuse reported at the declaration and credited nowhere: ``DMibReturnsPart``
(on the function, with or without a member, or on a parameter) and
``DMibActorEntriesOf``, like ``DMibReturnsThreadLocal`` and
``DMibReturnsGivenThreadLocal`` (:doc:`malterlib-thread-local-storage
<thread-local-storage>`). What a future gives crosses a suspension, and
possibly a thread, before the caller sees it; an awaited call gives nothing
by these annotations and no ``co_return`` is verified for them.
``DMibStaticStorage`` on a coroutine's result is the one exception.

**DMibSetInConstructor** (a member that only its constructors and destructor
change). In a constructor or the destructor of its class acting on ``this``
(the whole body, the member initializers, the default member initializers,
and a lambda called there that isn't a coroutine), the same analysis runs as
anywhere else (a non-const view of the member given to a call is only a
change made while constructing when the callee is known directly, what is
given is bound to a declared parameter, not an extra argument of a variadic
function, that parameter isn't declared kept, the callee's result isn't a
future or another coroutine type and it isn't an actor call; through a
function pointer, a reference to function or a pointer to member it is a
view that leaves), following views through what calls give (free functions
too), objects made from it (``CWrap(m_Fixed)``, ``new CWrap(m_Fixed)``),
built-in assignments and steps, xvalues, actor calls and pointers to the
member applied to ``this``; only the verdict differs by the nature of what
is found: that the member is changed there (a write, a non-const call, a
move out, also through a view that stays in the constructor's locals, also
through local references to such a local) is dropped, and what the change
gives is followed on as a view; that a view of it that isn't const (a
pointer, reference, iterator or handle that can change it) leaves is
reported there like anywhere else: stored in a member or a global (by a
member initializer or a default member initializer too), returned, captured
by a closure that leaves, given to a callee that keeps it
(``DMibKeepsArgument``, also through an actor call or an explicit object
parameter, also outside a constructor, before the allowance of a const
twin), or given to a callee that runs after the call returns, which keeps
what it is given: an actor call whatever its target's parameter says, and a
callee whose declared result is a future or another coroutine type, also
called on it, whether or not the result is kept; a copy or a move of it,
another object, isn't a view. A local
reference that stands for a local holding a view (by the designation of its
initializer) is another name for it whatever ``const`` the reference or the
slot carries; what the view can change is told by the pointee's constness.
A constructor's member initializer is read by the member it initializes,
also one reached through anonymous structs or unions. Elsewhere, each
use of the member, of a part of it (a by-value member that isn't ``mutable``
or a reference, an element), or of a view of it that isn't const, must be
one of these; as an xvalue (through ``std::move``, ``fg_Move``, a cast to an
rvalue reference) it is a change wherever it is and whatever it is given to,
a reference to const, an actor call's forwarded argument or a ``co_return``
into a promise that takes its value by value included:

1. a read: loaded, not evaluated (``sizeof``), or discarded;
2. made const: bound to a reference to const, converted to a pointer to const,
   or given to a parameter by value or by reference or pointer to const (a
   pointer view given to a ``T const *`` parameter is this case);
3. a member function: const (or static) is a read whose result isn't followed;
   one that isn't const is accepted only with a declared, callable const twin
   (same name and parameters, found by member lookup, also inherited) on M or
   a part of it whose class is a declared owner, by no class name, of the
   object's own type before the conversion to the base the function is
   inherited from (the handles an owner's accessor gives are judged by 5)
   (on any other class the non-const
   overload may do something else, like a copy-on-write detach, so there it
   is a change whatever twins exist), and only as an ACCESSOR: its result is
   a view of the member when it is a reference or a pointer, a handle when it
   is a class by value, followed; one that gives no view (``void``, a value)
   is a change, twin or not, as no callee's body is read; any other, and one
   qualified ``&&`` on an rvalue of it, is a change;
4. a free function given it by non-const reference, only when it is a
   declared owner and with a declared, callable overload that takes that
   parameter by reference to const and is otherwise the same (its result as
   in 3);
5. a view kept in a tracked local (``auto &r = m_Value``, ``int *p =
   &m_Array[0]``, ``auto i = m_Range.begin()``): each use of it is a use of the
   view; ``*p``, ``p->x``, ``p[i]`` and ``*h``, ``h->``, ``h[i]`` of a handle
   give the member; stepping, comparing and copying read; a const member
   function of a handle is judged by what it gives, an allow-list: it reads
   only when its result can't refer back into the data (a number, a
   boolean, plain data); a pointer or a reference (a conversion function
   ``operator T *() const`` like Malterlib's vector iterator's,
   ``operator*``, ``operator->``, any accessor) is a view of what the handle
   points into, a class by value another handle (``CIterator::f_GetIterator()
   const``), both followed; any other member function of a handle, giving
   a view to a parameter that isn't a reference or pointer to const, and
   giving a handle by value to a parameter, which could write through it, are
   changes;
6. a range-for has no rule of its own: its range is a local reference to
   what it ranges over, its ``begin`` and ``end`` are the calls they are
   (3 and 4) and its hidden iterator an iterator of the range, and its loop
   variable is a local made from the current element, judged by exactly the
   rules of the same declaration written by hand: by value a copy (a read,
   unless what makes it, a converting constructor, a conversion function,
   a copy constructor from a reference to non-const, changes the element),
   by reference to const a read of what it binds (a temporary made from the
   element is judged as that use of it), by non-const reference a view, also
   through its structured bindings, ``for (auto &[a, b] : mp_Pairs)``; what a
   proxy ``operator*`` gives is a handle.

Assigning, moving or swapping an object that holds the member by value is an
ordinary use that isn't const, judged by the list above (a defaulted
assignment is a member function that isn't const). Beside it, the HOLDER
REPORT, as before this work: where what holds the member, the object that
holds it or the member's own class object, is replaced (the target of an
implicit or defaulted copy or move assignment) or moved from (the source of
an implicit or defaulted move construction or move assignment), or given to
a swap or an exchange (``std::swap``, ``std::exchange``, ``fg_Swap``,
``std::ranges::swap`` unless the class has a swap of its own), outside a
constructor or the destructor of the member's class, the member is changed
there and that is reported. At each level the operation clang selects
decides: a user-written one is judged in its own body, a move that copies
(no move, a const member) leaves its source unchanged, a trivially copyable
source is unchanged, an owner of OwnerTypes moved from is changed. A copy's
source isn't changed, and the function's own object (a local, a by-value
parameter, a temporary, a local reference bound to one of them, their parts)
isn't reported. The report also fires inside instantiated generic code, as it
did before this work: a container relocating or assigning the elements of a
class that has such a member is reported in its instantiated body. The
credit doesn't rely on this report. The credit by
coroutine-actor-reference is only on a fixed path: every by-value member
between the actor and the annotated one is const or
``DMibSetInConstructor`` itself, and each class from the object's class down
to the class declaring it, the bases it is inherited through included, can't
be replaced as a whole: each copy assignment, move assignment and move
constructor it declares, and each copy constructor from a reference to
non-const, is deleted, by clang or by the user (as coroutine-actor-reference
has it). A member inherited from a base that can be replaced isn't credited,
whatever the base is called, an actor class too. A const member is credited
through any by-value holders; a write to it through a cast that takes its
const away (``const_cast``, a C-style or functional cast that removes const,
also of its address) is reported, as before this work: what the cast gives is
followed as a view that isn't const, not into a call it is given to, and a
cast to a reference to a pointer member isn't followed (stated limits kept
from before this work).

Anything else is reported where it happens: a write, a store of a view into a
member, a global, a static or an out-parameter, a ``return``, ``co_return``,
``co_yield`` or ``throw`` of a view that isn't const, a capture by a lambda
that isn't called in place, a pointer to the member formed, a cast of a pointer
to it to an integer. When correct code is reported: make the view ``const``,
declare the const twin, or use the member directly.

**DMibActorEntriesOf(Member)** and **DMibStaticStorage**. The declaration
that carries ``DMibActorEntriesOf`` may itself be ``mutable`` or a reference
member; the steps on the path to it from the object are what must be
creditable. A declaration so
annotated of pointer type is given a value by the declaration alone: a local
by an initializer, a non-static member by a default member initializer,
whatever its constructors do (of a class template decided on each
instantiation); else it is reported at the declaration, an indeterminate
pointer not being what the annotation says. What is put into an
annotated declaration must be proven, by these lines only; only parentheses
and implicit no-op conversions are looked through on the way into a proof:

- null (a null pointer constant, a value-initialized pointer);
- of ``DMibActorEntriesOf``: an entry of ``Member`` on the destination's object
  path obtained here, from an accessor of ``Member`` (recognised by its
  declared result, a pointer or a reference to the element type or an iterator
  of it, and given nothing that can give back what isn't an entry, as the
  credit side tells it: no pointer or reference to the element type or a base
  of it, no ``void *``, no reference to such a pointer, nor anything that
  holds by containment, by value, in an array, or as an element or key of a
  declared owner inside it at any depth, what is related to the element type
  by inheritance either way or a pointer to it, an owner of unrelated plain
  data such as a string staying a key, by the one argument test the
  verification of a call on an annotated collection uses too
  (argumentCanGiveBack), whose only definition of a key is plain data, but
  of a listed container whose element is its key (its ``KeyTypeAliases``
  alias, or a template parameter named as a key), a key of that type is
  compared, not given back (the lists' trust: a set's element is its key,
  ``m_Set.f_FindEqual(Key)`` gives the set's own entry); what
  never gives an entry, iterating (``begin``, ``end`` and their forms, an
  iterator result), is told before the collection's form; one giving a
  reference to a pointer to the element type gives a slot ``Member`` keeps,
  what is loaded from it no entry; a slot an annotated collection's
  non-const accessor gives is judged as an annotated pointer named directly,
  loaded at once or assigned a proven value, anything else, a use without a
  parent such as a member initializer included, reported), its address
  or dereference, the loop variable of a range-for over ``Member`` bound to
  an element, or a ``T *`` obtained the same way from a collection on that
  path annotated with the same member (``mp_Free.f_Pop()``, a slot loaded at
  once); what ``Member`` itself gives is an entry only when it IS an
  element, by an accessor, by dereferencing its iterator, or as a range-for
  element alike, never a pointer value it stores and hands out (a ``T *&``
  slot, a ``T *`` element by value);
- of ``DMibStaticStorage``: the address of, or a reference to, a variable of
  static storage duration that isn't ``thread_local``, a string literal or
  ``__func__`` (and the other predefined function-name variables), a
  part of such by containment, a proven pointer stepped by a number, and of an
  annotated pointer ``A``: ``*A``, a part of it and its address; a call of a
  function declared so is proven by its declared result, also one that
  returns a reference; of an iterator, a handle or a view in a static slot,
  only a loaded pointer whose slot is itself declared so (the slot being
  static says nothing of what it refers to);
- the loaded value of a declaration annotated alike (of
  ``DMibActorEntriesOf``: a member on that path, or a parameter of a member
  function whose ``this`` is that path), and the result of a call of a
  function annotated alike (a member function called on that path);
- a tracked local each of whose reaching values is proven (a local assigned
  inside any lambda, called in place or not, is untracked), and a by-copy
  capture or by-copy init capture of a lambda that isn't ``mutable``, of what
  was proven where the lambda is made; a by-reference init capture,
  ``[&r = p]``, is a local reference like any other: one to a slot is judged
  by the slot's values at the use (the slot it is bound to is untracked when
  the reference isn't to const), one to plain data by its initializer;
- ``c ? a : b`` with both proven, the right side of a comma, an implicit,
  const-adding or derived-to-base conversion, a recognised move or forward;
- never what a callee declared ``DMibReturnsPart`` gives: a part isn't an
  entry, and a part of static data isn't static storage (it can be an entry of
  an owner in it); a helper declares ``DMibActorEntriesOf`` or
  ``DMibStaticStorage`` on its result instead. Of static data, what is static
  is the referent and what is in it by containment; what is reached from it by
  leaving containment (a pointer, view or reference member, an entry of an
  owner, an iterator) is ordinary data. An array or a string literal given
  through an actor call is proven as in a direct call.
- A range-for over ``Member`` or over a declared owner is judged by the
  ``begin`` and ``end`` it selects: each a member accessor of the owner
  recognised by its declared result (an iterator is the owner's iterator
  type), or a free function taking the owner declared ``DMibReturnsPart`` on
  that parameter.

What a call gives is decided by its callee's declaration alone: a function's
body is never read for it.

It is asked at: an assignment to or an initialization of an annotated
declaration (of ``DMibActorEntriesOf``, on an object path), member and default
member initializers, aggregate initialization of a struct with an annotated
member (a new object, on no path: only null), an argument given to an
annotated parameter (of ``DMibActorEntriesOf``, of a member function called on
a path; default arguments and actor calls included), a ``return`` of a
function annotated on its result and each ``co_return`` of a coroutine
declared ``DMibStaticStorage`` on its result (the one result annotation a
coroutine takes: it is about the future's value, and the awaited result is
static), and, for an annotated collection, every argument
given to one of its non-const member functions, an insert and a removal
alike: a pointer or a reference to the element type must be a proven entry;
anything else that can carry entries (the collection's own type or another
collection, an iterator, a view, a record or a pointer that can refer to
elements) must be a collection on the same path annotated with the same
member (``f_InsertAfter(_OtherList, _pAnchor)`` and ``f_Swap(_Foreign)`` are
reported); a value that can't refer is fine; and a whole copy, move or
assignment of it from anything but a collection on the same path annotated
with the same member, or a construction given nothing written however it is written (``{}``,
``T{}``, ``T()``, an aggregate with a base) and using no defaulted argument, a
copy or move of a collection on the same path annotated with the same member,
or one given arguments that are each a proven entry; a construction given
anything else (a number, a callable, a foreign pointer, a defaulted argument
used) is reported. A constructor reached through ``using Base::Base`` is
judged as the base's, for ``DMibStaticStorage`` too. The
arguments of a call on an annotated collection pass without a proof only from
an allow-list, PLAIN DATA, the one "can't give anything back" test of a key
(its own closed definition, the verification's and the credit's alike for
accessors and collection-call arguments, not the walk of a by-value result
of :doc:`malterlib-coroutine-reference-parameter <coroutine-reference-parameter>`):
a number, an enumeration, ``bool``, ``nullptr_t``, an array of plain data,
a declared owner all of whose element and key types are plain data (a
string, a vector of numbers), or a class that isn't polymorphic, has no call
operator and no conversion to anything that isn't plain, whose bases,
fields and template type arguments are all plain data (also those of the
class templates it is nested in and of the function template
specialization an ordinary local class is defined in; a class defined
inside a lambda's body isn't plain); no pointer of any
kind (owning, shared, annotated static), no link, view, iterator or
callable; plain data and what a type holds by containment are one walk over
the type: by-value members, bases, array elements, the elements of declared
owners at any depth and template type arguments (an optional keeps its value
in bytes); judged by the argument's own type before any implicit conversion
(to a base, to ``void *``, of a pointer its pointee's class), in every gate
judging an argument, the credits' too, as well as the parameter's, a key of a derived class that holds an entry, or an
optional of an entry, can give it back, and a callable given to an accessor
can give back whatever it returns); anything else (a callable, with or without
captures, a function pointer or reference, a pointer to member, an object of a
class with a call operator) is reported unless a line here proves it, every
argument judged, also those past the parameters of a C-variadic one. A class-level annotation,
``DMibIntrusiveLink``, ``DMibIntrusiveCollection`` or the class form of
``DMibKeepsGivenFunction``, is read one way: an implicit instantiation has it
when the primary template or the partial specialization it is instantiated
from carries it, a specialization nothing was declared for yet has the
primary template's, and an explicit or partial specialization, also an
explicitly specialized member class, ``template <> struct
TCOuter<int>::CInner``, has it only by its own. A range-for loop variable
stands for an element only when bound to the element itself (its
initializer a glvalue of the element with no temporary materialized), in
every list. An assignment through a structured binding by value of a
member declared ``DMibStaticStorage`` or ``DMibActorEntriesOf`` is verified
like one to the member of any other object; what a coroutine declared
``DMibStaticStorage`` on its result gives, awaited, is proven static, and so
is what a conversion function declared so gives, also as an implicit
conversion; a ``co_return`` of an annotated pointer reads it. Stated limit: a
flow into an annotated declaration through the body of a function in a system
header (``std::make_unique<CHolder>(&Local)``, ``emplace``, ``construct_at``)
isn't verified: bodies in system headers are not verified, and a report could
only point into the library; Malterlib's own helpers aren't system headers and
are verified as instantiations.
Stated limit: writing an object's whole representation (``memcpy`` into a
holder, ``__builtin_bit_cast`` to one, a union, a ``reinterpret_cast`` of it)
is not followed in any list; a ``memcpy`` into the annotated member itself is
reported. "Before it has its value" is an allow-list: while an object is being
initialized (a member, base or delegating initializer of a constructor, a
default member initializer, a variable's own initializer, ``CPair
X{X.m_pB}``, ``(&Y)->m_pB``), nothing reached through it is proven by an
annotation and no object path through it is formed, with one exception: in
a member initializer or a default member initializer of a constructor that
doesn't delegate, a non-static data member of that same class (not of a
base, not inside an anonymous struct or a sub-object), named directly on
``this`` (implicitly or ``this->m``), declared strictly before the member
being initialized; the path a function declared
``DMibActorEntriesOf(Member)`` stands for goes through ``Member`` alike. A
call made on the object being initialized or given it (``f_Get()``,
``this->f_Get()``, ``V.f_Get()``, ``fg_Read(*this)``) proves nothing by its
result annotation then, ``DMibStaticStorage``, ``DMibActorEntriesOf``,
``DMibReturnsPart`` and the thread-local ones alike, whatever members are made
before, in the verification and in every credit (one accessor of a call's
result annotation); a call on another object does. A member function called
on a ``DMibSetInConstructor`` member through a pointer to member in a
constructor is followed by what it gives, as a direct call. A local pointer
or reference that names the object (``this``, a path) and is then stepped,
indexed or offset names nothing in the member and object forms of
``DMibReturnsPart``. A
by-reference init capture is a local reference made where the lambda is
made, judged by its initializer there; an init capture is a local declared
with its initializer for every list and every kind of view: by copy a new
local holding a copy of the view (a handle, a pointer), followed as
``auto J = It;`` is, by a non-const reference a local reference, reported at
the binding as ``auto &r = ...;`` is, for an annotated slot and an annotated
collection alike (one classification of how a non-const view is formed).
An element-wise copy of an array (a structured binding by value, a capture
by copy) is the copy of one element, judged by the element class's copy
constructor. Every element of an aggregate collection is judged, written or
not: the array filler, what is value-initialized and the default member
initializers they run. A class given a template template argument is never
plain data, deeply static, unable to refer or free of a callable. A materialized temporary is never a
proven place unless the reference it initializes extends it. An annotated
declaration read before it has its value is credited nowhere, in the credit
and the verification alike (the use-site accessors decide it), judged as
the same declaration unannotated. An argument the language gives a
parameter without a written call is bound like any other: the placement
arguments of ``new`` to ``operator new`` (after the size and an alignment),
a coroutine's parameters to the promise's constructor, the operand of
``co_await`` to ``await_transform``. The member form of ``DMibReturnsPart``
names the object as the object form does, also through a local reference
or pointer made from ``this``, and through a conversion of ``this`` to a base
(an inherited member, ``CBase::m_Y``, ``static_cast<CBase const *>(this)->m_Y``). User-written
code is read in its semantic form, each once: of a ``co_return`` the
initialization of the returned value in the promise's ``return_value``
call (braces to an aggregate with an annotated member, braces or a
conversion to a constructor with an annotated parameter), of a
``co_await`` the conversion of its operand into ``await_transform``'s
parameter; what no user wrote (the awaiter's ready, suspend and resume
calls, the promise's machinery) isn't read. The code of a lambda and of an
Objective-C block is its own place for every check, also in a constructor
or a member initializer; one made in a function of a collection's phases runs in those phases (T10 of "Collections declared DMibActorEntries" below). The object a member function is called on is a
use like any argument: given to an explicit object parameter declared
``DMibKeepsArgument`` (also of an operator) it is kept. A direct call
written with operator syntax, ``*this << e``, is a direct call, not a
pointer to the function. An annotation of this work on
a structured binding is a misuse reported at the binding, credited
nowhere. A finding in a function in user code is never dropped: its location falls
back from the node's spelling (rejected in a system header or token-paste
scratch space) to the macro's expansion point, then the enclosing nodes,
then the function. A lambda written in a type (the operand of a
``decltype``: an alias, a member's or a variable's type, a trailing return
type) is reached by no body walk and is a root of its own, judged as a
lambda that leaves (one in a template's parameter list is a pattern, not
verified). A non-const call on M given a callable argument is a change
whatever twins exist, a member call (A3) and a free function with a const
twin (A4) alike, by the one "holds a callable anywhere" test: a closure, a
function pointer or reference, a pointer to member function, a class with a
call operator, or any of those wrapped in a struct, base, element or
template argument.
The body walk visits every child of every statement, a lambda's and a
block's bodies aside, also the size expression of a variable-length array
wherever its type appears (a local, a typedef, behind a pointer or
``__typeof__``, the type operand of ``sizeof``, a cast, and the operand of
``sizeof(expr)`` of a variably modified type), evaluated code. An
Objective-C method definition is a root like a function definition, its
blocks and lambdas walked as in a function. The
"empty collection" axiom applies to a construction of the annotated
collection's own type only, a default-constructed record of any other class
judged like any argument, by the one routine of what is given to an
annotated collection (a call's arguments, a constructor's, where each must
be a proven entry, and brace fields), whatever the parameter's spelling (a
base pointer, a reference to a pointer); an argument given by reference or pointer whose
own type is related to the element type by inheritance in either direction
(the element type, derived from it, or a base of it, ``CPlainBase &rLocal =
Local``) may be an element: a proven entry whatever the parameter's type,
never a key, by the one test the credit's "can give an entry back" uses. A by-copy
capture of a by-copy capture stands for what the outer copy stood for where
the outer lambda is made, each non-mutable level resolved through the next. A default argument is
judged where it is written, as the argument it will be at every call that
uses it, once before the object, pointer and handle cases divide: a
non-const reference or pointer parameter, or a handle by value, defaulted to
a ``DMibSetInConstructor`` member or a part of it is reported there. An
implicit construction of an annotated collection member (no initializer
written, by an implicit or defaulted default constructor or one that omits
it) is judged like the same constructor call written out. The pimpl path is
formed through ``operator->`` and ``operator*`` whether const or not. A
verified annotation (``DMibReturnsPart``, ``DMibStaticStorage`` or
``DMibActorEntriesOf`` on a result, and the others the checks verify) on a
function with no body of its own, defaulted or deleted, is a misuse
reported at the declaration and credited nowhere.
Declaration-level misuse (of ``DMibReturnsPart`` and
``DMibActorEntriesOf``, the object form on what has no object, a member name
that names no member) is decided on the instantiation of a template by the
same rules as on a plain declaration, reported once at the written one. Also reported: a non-const reference or pointer to an annotated
slot or collection given to a parameter that isn't const, stored, returned, or
captured by reference in a lambda that leaves; a pointer to an annotated
member formed, also to const; the annotation where it isn't for (reported at
the declaration and credited nowhere: ``DMibStaticStorage`` on a reference
parameter of a non-static member function of an actor, which an actor call
binds to its copy, and on a reference whose referent is a pointer, another
reference, a view, an iterator or a handle, which only refers on, the
annotation vouching for it and not for what it shows, of a parameter, a
member or a result alike, a reference to an ordinary class object staying
valid; any annotation of this work on a declaration kind it isn't for, by
one table: ``DMibSetInConstructor`` on members, ``DMibActorEntriesOf`` on
members and on parameters and results of member functions,
``DMibStaticStorage`` on parameters, variables, members and results,
``DMibReturnsPart`` on parameters and functions, ``DMibKeepsGivenFunction``
on functions, parameters and classes, ``DMibReturnsThreadLocal`` and
``DMibReturnsGivenThreadLocal`` on functions, ``DMibIntrusiveLink`` and
``DMibIntrusiveCollection`` on classes, and on any other kind, a type alias
and an enumeration included, reported once; a function with no body of its
own to verify, defaulted or deleted, also in a template, reported on the
template's own declaration whether or not it is instantiated; a static data
member of a class template specialized explicitly is covered only by its own
annotation); an override annotated differently from what it overrides.
When correct code is reported: annotate the helper's parameter or result, or
write the direct form (the lookup, the address of the static object) in the
function.

**DMibReturnsPart** (on a parameter, or on a non-static member function for
the object it is called on: what the function returns, by pointer, reference,
view or iterator, is that argument or object or a part of it by containment,
or null; of a coroutine, what its future gives; ``DMibReturnsPart(Member)`` on
a member function: a part of that member of the object, which must resolve to
one non-static data member that isn't a reference or ``mutable`` (else it is
reported at the declaration and credits nothing); a part of it is never an
entry of it for ``DMibActorEntriesOf``, whose proof such a result doesn't
give, reported where it is put into a declaration so). With several roots declared, the member and
parameters declared so, the result is credited with only what all of them
have.
Written ``DMibReturnsPart()`` without a member. On a reference to a pointer
the annotation is a misuse unless the function gives a reference or a pointer
to that slot: a pointer given by value is the value loaded from it, never a
part of it. Each ``return`` of a function
declared so must give, by these lines only: null;
the parameter declared so (a pointer one never pointed elsewhere in the body),
``*this`` (also the explicit object parameter), or of the member form
``this->Member``; a part of one by containment: a by-value member that isn't
``mutable`` or a reference, an element of a built-in array, ``_p[i]`` of a
pointer as ``*(_p + i)``, an entry an accessor of a declared owner gives
(recognised by its declared result, given nothing it can give back, by the
credit side's test as in B), the loop variable of a range-for over
such a part (only of a built-in or fixed array, or of a declared owner by the
``begin`` and ``end`` it selects, as above; a declared owner is the exclusive
buffer kind of OwnerTypes laid out on the heap, NodeStableContainers and
FixedArrayTypes), what a callee declared ``DMibReturnsPart`` gives given such
parts, a pointer stepped by a number; a tracked local each of whose reaching
values is one of those, also stepped by ``++``, ``--`` or ``+=``, both arms of
a conditional, the conversions above; a copy or a move is looked through only
of an iterator or a handle, never of an owner, a new object; the root
parameter itself, an iterator or a handle by value or by reference to const
that the body neither changes nor gives where it can be, returned as it is or
copied.
A call of a function so declared is judged exactly as the same expression
written on the argument itself, never more leniently. What such a result
IS is one classification every consumer uses (this credit, list D, the
thread-local credit and store walks, and this verification of a nested
call): a PLACE, judged as the part is, when it is a reference or pointer to
the part itself, or into what a part that isn't a slot holds or owns (an
iterator or handle by value into it too); otherwise the VALUE the part
holds, judged as a load of it is: a result by value of a slot or a record
copy, and a reference or pointer into what a raw pointer slot points to;
and BOTH, of a slot of class type (an iterator, a view or a handle, which
can hold data by value too) given back by reference or pointer to what
isn't the slot itself, ``int &fg_Deref(DMibReturnsPart() CIt const &_It)``:
the declaration can't tell a member of it from what it points to, so the
result gets every report of either reading and is credited only when both
credit it, and either kind of body is accepted. A declaration of the value kind may return the
value its slot part holds or what it points to, of an iterator or handle
as of a pointer slot (const, ``int *const &``, ``int *const *``): ``return
_Slot;``, ``return *_Slot;``, ``return *_pSlot;``. A nested call of the value kind is the root's
own value only, ``return fg_Deref(_It);``, never a part of what holds a
slot, ``return fg_Deref(_h.m_It);``. In the member and object forms naming
a raw pointer slot while the result's referent isn't the slot type, or a
slot whose iterator or handle is returned by value, ``DMibReturnsPart(m_It)
CIt f_It() const``, is a misuse at the declaration, credited nowhere: what a
slot points to is never a part of it; owners are not slots (a slot of class
type given back by reference is of both readings, no misuse, round 347).
Whether a call is an accessor of a declared owner that gives one of its
elements is one test for this verification, list B and the credit: the
result is a pointer or reference to one of its element types or its
iterator, of that owner; the accessor isn't C-variadic, nor virtual unless
final; its arguments can't give anything back (the credit asks instead that
what one can give back never changes). The parameter
form has no such misuse. An explicit recognised move
of a root parameter is its value.
Anything else is reported at the ``return``. The annotation on a parameter
that isn't a pointer, a reference, a view or an iterator, on a function whose
result can't refer to anything or is a declared owner by value, or, for the object, on what isn't a
non-static member function, is reported at the declaration, and an override
must be declared as what it overrides.

Deliberate limits: a const member function is a read, also of a class with
``mutable`` members, unless it is a handle's giving a view that isn't const; a
cast that removes const is followed only from a member that is const itself; a
callee not declared ``DMibKeepsArgument`` keeps nothing it is given by
reference or pointer to const (with the option :option:`KeptConstParameters`
whether its body is seen or not, and checked in the callee's own body; a
const taken away there is :doc:`malterlib-cast-away-const
<cast-away-const>`'s report); what a
constructor starts or gives ``this`` to isn't followed (its exemption covers
its whole body); a pointer or owner member isn't taken to be pointed elsewhere
within a body. That last limit isn't one of the ``Owner`` credit of
``DMibActorEntries``, which follows a pointer member's changes (R5 of
"Collections declared DMibActorEntries" below).

Each rule is verified on its own: what a rule reports never depends on
whether another rule is declared in the translation unit or looks at the
function. The value rules (``DMibStaticStorage``, ``DMibActorEntriesOf``,
``DMibReturnsPart``) judge every function by their own closed list above, also
one that the rule of ``DMibActorEntries`` looks at: what that rule's R2 says of
a local a closure only reads is its own.

A lost annotation is an error. A non-const reference or pointer to a variable,
member or parameter declared ``DMibStaticStorage``, ``DMibActorEntriesOf``,
``DMibActorEntryCleared`` or ``DMibSetInConstructor``, through which what the
annotation promises could be broken, is reported where it is bound to what
doesn't carry the annotation: given to a parameter, stored, returned, or
captured by a closure that isn't called in place. The value of what is
guaranteed, passed on (a static pointer given to a plain pointer parameter),
loses nothing, and the object that holds an annotated member keeps the
annotation in its type. The explicit opt-out is a call of a function declared
``DMibDropsAnnotation``, ``fg_Unannotated``: ``fg_TakeIntRef(fg_Unannotated(
m_Fixed))`` and ``g_ppPlain = &fg_Unannotated(m_pStatic)`` are not reported,
and what the call gives isn't followed. A parameter that is a reference to a
pointer declared ``DMibStaticStorage``, ``void fg_Set(DMibStaticStorage
CPlain const *&_rp)``, refers to a pointer declared so: it is bound only to
one (``fg_Set(m_pStatic)``; ``fg_Set(pPlain)`` is reported at the call), and
in the callee what is stored through it is judged, and what is loaded from it
credited, as of its own annotated pointer. It credits nothing to the checks
that credit static data: the pointer it refers to needn't have static storage
duration itself. (On a reference variable, a member or a result such a
reference is still the misuse it was.)

A closure that leaves (given to a call that can keep it, stored, returned,
captured by another closure) is a boundary: what its body may rely on of what
it captures by copy is what the captured variable is declared, or, of an init
capture, what the declaration its initializer loads is declared
(``[pEntry = _pEntry]`` of a parameter declared ``DMibActorEntriesOf``); a
value form isn't inferred (``[p = &g_D]``: use ``&g_D`` in the body, or capture
a local declared ``DMibStaticStorage``); such an init capture is judged where
the closure is made, as what is given to that declaration. A ``mutable``
closure's copy is its own variable, proven only with every store into it.
Made while the object it captures is being initialized, it hands out every
annotated member that has no value yet, whatever its body reads. A closure
called in place is a part of the body it is written in: called where it is
written, kept in a local of that body and only called there (never given,
stored, returned or captured), or given to a parameter declared
``DMibRunsGivenFunctionInPlace``.

Collections declared DMibActorEntries
-------------------------------------

1. What the annotation promises
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``DMibActorEntries(Destroy, StopApp, Owner)`` on a collection member of an actor
promises three things:

1. The collection loses entries only in a function of the named phases, on its
   own object, and while its object is made or ended.
2. With ``Owner``, a call may also remove the entry that it added itself, by the
   fresh key that it made for it.
3. Nothing else removes entries. Every way to reach the collection that could
   remove is either followed by the check or reported where it is made.

A phase, once it began, lasts until the actor is gone: the flags that tell it
are only ever set. So code that runs outside the phases can keep a pointer or a
reference to an entry across a suspension.
:doc:`malterlib-coroutine-actor-reference <coroutine-actor-reference>` credits
that, while a guard of the phases is alive. That credit is why this rule exists.

The phases only begin. Nothing in the rule models a phase that ends. The
annotations name phases and nothing names an end. Only a
``DMibActorPhaseEntry`` function begins a phase, and whatever can clear a
phase's flag is reported. A guard (``DMibActorPhaseGuard``,
``f_CheckDestroyedOnResume``) is not read by this rule. When it goes out of
scope, it ends only the protection that malterlib-coroutine-actor-reference
takes from it: an entry used after a later suspension is reported again there.
It never ends a phase. If a phase could end, three things would break: a
callback kept by a function of the phase could run after the end and remove an
entry that a pointer is credited for; a removal accepted in a function of the
phase would no longer mean that the actor stays in it; and the credit, which
promises nothing inside the phases, would cover a use after the end.

The names in the annotation are ``Destroy``, ``StopApp`` and ``Owner``, in any
case. ``Owner`` is not a phase. With no phase named, ``DMibActorEntries()`` or
``DMibActorEntries(Owner)``, the collection loses entries only while its object
is made or ended, and with ``Owner`` by the fresh key. This is how the
framework's pools are declared:

.. code-block:: c++

  struct CPostgresDatabaseBackend : CActor
  {
    // Checkouts borrow pointers to entries, which remain until actor destruction.
    DMibActorEntries() TCLinkedList<CPostgresConnectionPoolEntry> mp_ConnectionPool;
  };

  struct CDebugManagerApp : CDistributedAppActor
  {
    DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();
    DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;
  };

.. example-headers malterlib-actor-phase.h malterlib-concurrency-void.h

.. example-before
   struct CDownload
   {
   };
   struct CApp : CDistributedAppActor
   {
     DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();
     DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;

.. example-after
   };

.. code-block:: c++

  TCFuture<void> f_Download()
  {
    auto DownloadID = fg_RandomID(mp_Downloads);
    auto &Download = mp_Downloads[DownloadID];
    auto Cleanup = g_OnScopeExit / [&]
      {
        mp_Downloads.f_Remove(DownloadID); // OK, the entry of this call
      }
    ;
    mp_Downloads.f_Clear(); // warning: not in Destroy or StopApp
    co_await fp_DestroyAll(); // warning: not in Destroy or StopApp
  }

The rest of this part has six sections: the terms (2), the rules R1 to R7 (3),
the lists that the rules read (4), the stated limits (5), what the check
reports when it can't analyse a function (6), and the options (7).

2. Terms
~~~~~~~~

Each term is defined once here. The rules use them as defined.

**T1. The collection.** A non-static data member declared ``DMibActorEntries``
whose type is a container that the options file lists: a class of
``NodeStableContainers`` (``TCMap``, ``TCSet``, ``TCMapWithPool``,
``TCSetWithPool``, ``TCLinkedList``) or a buffer owner of ``OwnerTypes``
(``TCVector``). The class may be written as itself, as a specialization of a
listed template, through an alias, or as an array of them.

- A reference or pointer member declared ``DMibActorEntries`` that refers to a
  listed container names what it refers to. A removal through it is a removal
  from that collection. Binding the collection to it is not a hand-out.
- These are misuses. Each is reported once, at the declaration, and the
  annotation then credits nothing:

  - a class derived from a listed container, a user's collection class (a
    struct with maps and member functions of its own), and an intrusive list
    (``DMibListLinkDS_List``). The message tells to annotate the container
    members inside it, or to list the class if its functions keep the lists'
    promises. The same message is given at a ``DMibActorEntryCleared(Member)``
    or ``DMibActorEntriesOf(Member)`` whose ``Member`` is of such a class;
  - ``DMibActorEntries`` on a static data member, a variable or a local. Only a
    non-static data member belongs to the actor;
  - a name that names no phase, like ``DMibActorEntries(Destory)``. The name
    is ignored, so what it was meant to say is neither verified nor credited;
  - the annotation written twice on one declaration with different phases.
    Only the first is read.

.. TODO(decision): D3's intrusive kind (an intrusive collection listed with a
   kind of its own, its entries the nodes linked into it) has no decided
   sentence; it would change the first misuse above. OPEN-2.md item 4.

Listing a class is the owner's trust that its functions keep the lists'
promises (section 4).

**T2. An entry.** An element of the collection. The kind of the class's entry
in ``NodeStableContainers`` says which template argument the element is: of a
``map`` the mapped value, of a ``set`` the key, of a ``list`` the data. Of an
entry without a kind, the element is inferred from the class's aliases or the
names of its template parameters. Of a buffer owner it is the first template
argument.

What a function of the collection gives of an entry is an entry too, by the
lists alone: a lookup of ``EntryGivingMethods`` (``f_FindEqual``), an adding
function of ``EntryAddingMethods`` of the kind ``entry`` (``operator[]``), an
iterator that ``IteratorMethods`` makes and what it gives, a buffer owner's
element access. So is an element's value and anything inside it, and its key
that an iterator or a node gives. A call that the lists say gives an entry of
a listed container gives that entry, or null where it gives a pointer, and
nothing else, of an annotated container or not. A function with a body that
returns such an entry gives it to its callers.

An entry's key that a function of ``EntryGivingMethods`` of the kind ``key``
gives (``f_FindSmallestKey``) is not an entry: through a non-const pointer or
reference it is a view of the collection's representation (T4), since changing
a key in place breaks the collection's order. ``*mp_Subs.f_FindSmallestKey() =
"x"`` changes the collection (R1.5); keeping that pointer or giving it by
non-const reference is a hand-out. Through a const one it is read. So it is of
a map whose values are collections, ``*mp_Nested.f_FindSmallestKey() = "x"``:
a key is never inside an entry's value; the key of an inner collection,
``*mp_Nested.f_FindEqual("a")->f_FindSmallestKey()``, is in an entry's value
(L5).

An entry designates its element wherever a type is read. In a container of
owners the entry is the owner, and what that owns is reached through it:
``*mp_SharedVec[0] = {}`` and ``fg_Reset(*mp_SharedVec[0])`` replace the actor's
own holder.

An entry is not a view of the collection (stated limit L7).

**T3. The representation.** The collection itself and its data members, which
are its implementation, and what is reached from them through its own pointer
members, up to an entry.

**T4. A view.** A pointer or a reference from which the representation is
reached through pointers and references, at any depth: ``&mp_Items``, a
pointer to a local pointer to it, a reference to such a pointer
(``CMap *const &``, also a generic ``T const &`` given one), the address of a
data member of the collection (``&mp_Pool.mp_pFirst``).

A reference or a pointer that any function of the collection gives, other than
an entry (T2), is a view of its representation, whatever its type. That
includes a reference to its own count (``int &f_CountRef()``) and a pointer to
its own pointer member.

**T5. A handle.** An object that a function of the collection makes and that
refers to it: an iterator (``IteratorMethods``, a free ``begin``), or a view
object, a result of a class that holds a non-const reference or pointer to the
collection (``f_Entries() &``, ``f_Keys() &``). A handle stands for its
collection:

- a copy of a handle, assigned, moved or chosen by a conditional, is a handle
  of the same collection, however many copies there are;
- an iterator made from an iterator, ``iEntry.f_GetIterator()``, is of the same
  collection, and so is what ``std::exchange(iEntry, {})`` returns;
- ``std::ref(It).get()`` is ``It``;
- an iterator assigned another one on every path is of what that one is of.
  One assigned a conditional that can keep it, ``iEntry = bKeep ? iEntry :
  iOther``, is still of the collection;
- an iterator that the lists make carries its collection's entry: its ``*``,
  its ``->`` and its conversions to a pointer or a reference give that entry,
  also the node of a ``TCMap`` reached through ``operator TCMapNode *``, whose
  ``f_Key()`` is a read.

**T6. Changeable.** A view or a handle can change the collection when nothing
on the way from it to the collection is a pointer or reference to const.
``TCMap<...> const *`` can't. A const pointer to the collection,
``TCMap<...> *const &``, can: what it reaches isn't const.

- Converted to a pointer to const, ``const void *`` included, the address of
  the collection, of a holder or of the actor is only read.
- A const view cast to a non-const one is changeable again: ``const_cast``, a
  C-style cast that takes const away, ``(TCMap<int, int> &)Items``. That holds
  also of what a pointer to const points to,
  ``const_cast<TCMap<int, int> &>(*pItems)``, of what a getter gives,
  ``*f_Items()``, also kept in a local, ``auto pItems = f_Items()``, and of what
  a function given the collection by a reference to const gives back of it,
  ``const_cast<TCMap<int, int> &>(fg_Const(mp_Items)).f_Clear()``. It holds
  through every alias of the const view: a reference bound to what it points
  to, a copy of it, a reference to it, a value of a conditional or the last of
  a comma, another const alias made of one, while it still points there. A
  const pointer cast to a non-const one and kept is reported where it is cast.
- A pointer made back into a pointer to the collection's own class, a cast
  back from ``void *``, designates the collection again. What is done through
  it is judged where it is done.
- The collection taken as a class derived from its own, or as a base of it,
  ``static_cast<CMapDerived &>(mp_Items)``, is the same object. A class
  unrelated to its own takes it only through a conversion of its address
  (R2, H5).

**T7. A copy.** A copy is not a view. It has collections of its own.

- ``auto Copy = mp_Items`` and ``auto Copy = mp_State`` are the function's own.
- A listed container's constructor or assignment given the collection as an
  lvalue copies it: ``auto Copy = mp_Items``, ``Out = mp_Items``, a parameter by
  value. This is the lists' trust.
- A structured binding of a copy, ``auto [Items] = mp_State``, is of the copy.
- An object of class type given by value is a copy. What it holds views
  nothing further.

**T8. A holder.** An object whose class holds collections declared
``DMibActorEntries``:

- by value, at any depth: a member, a member of a member, a base, an element
  of an array member (``mp_State.m_Items``);
- through an owner of ``OwnerTypes`` of the ``shared`` or ``unique`` kind:
  what it owns, unless that is an actor;
- as elements of a listed container, a container of holders
  (``TCMap<int, CState>``);
- of a class that no list names and that is made with the holder's class:
  when its layout can hold one. That is a data member of the holder's class at
  any depth (also of a base, of a member held by value, of an array's element),
  one reached through a pointer or a reference at any depth (an owner's among
  them), or storage that can hold anything: a pointer to ``void``, an array of
  bytes, a class that is only declared. A layout too deep to walk is taken to
  hold one.

A pointer of the ``pointer`` kind of ``OwnerTypes`` (``TCAutoClearPtr``)
refers to one object that it doesn't own. Ending or clearing it removes
nothing. Its ``*``, ``->`` and listed accesses give the object it refers to,
like a pointer member loaded, never the own object.

The actor's pimpl, a struct deriving from ``CActorInternal`` owned by
``mp_pInternal``, is the actor's own state, not another actor. Only a class
derived from ``NMib::NConcurrency::CActor`` is an actor.

**T9. The own object.** The object of the actor whose collection it is:

- ``this`` of a member function, and the ``this`` a closure captures;
- what the object holds by value, and what its owner members own;
- the actor's pointer to itself as the function phases tell it, one predicate
  for every rule: the member ``m_pThis`` of
  ``DMibDelegatedActorImplementation``, a member or parameter declared
  ``DMibOwnActor``, what keeps that status by its name until the code carries
  the declaration (a ``CActorInternal``'s hand-written ``m_pThis``), and a
  local or a capture initialized from one of them and never given another
  value, ``auto pThis = m_pThis``; and an actor parameter of a static or free
  function of the phases, whose calls are verified to give it the own object;
- through a local owner, by its kind:

  - a ``shared``, ``weak`` or ``pointer`` local made from an owner member,
    ``auto pLocal = mp_pState``, also one assigned from another or a weak one
    locked, refers to what that member refers to: the actor's own;
  - a ``unique`` local, or one made in the function from a new object (a
    ``new`` expression, a function of ``ConstructionFunctions``), owns its own.
    That holds only where nothing else may have given it a value on a way from
    its making to the use: a call given it by a changeable reference or
    pointer, an assignment, its address kept where it isn't followed before
    the use. What it is given to after the use doesn't matter;
  - a ``shared``, ``weak`` or ``pointer`` local set any other way, by a call's
    result, through an out-parameter, from a by-value parameter, refers to what
    can't be told. It may be the actor's own state, so a removal through it is
    reported in every function.

A phase function on another object, ``_pOther->mp_State.m_Items.f_Clear()``, is
not on its own object.

**T10. A function of the phases.** A function may remove from a collection on
its own object when its phases are all among the collection's:

- a function whose first declaration says ``DMibActorPhase``, or the
  framework's ``DMibActorPhaseEntry``. The annotation is read from the first
  declaration, which every caller sees, for this rule and the function phases
  alike. An override has the phases of what it overrides;
- a lambda or an Objective-C block made in such a function, whether it is
  called there, kept, dispatched or a coroutine lambda. The phases only begin,
  so it runs in them;
- a member function of a holder or a pimpl declared ``DMibActorPhase``, like
  ``CInternal::fp_Destroy``. Calling it from code outside its phases is
  reported by the function phase rule.

A test of a flag, a guard or any other control flow never allows a removal. In
a normal function, ``if (f_IsDestroyed()) mp_Items.f_Clear();`` is reported.

**T11. Made or ended.** While its object is made or ended, a collection may
lose entries:

- in the constructor or destructor of the class that declares it, or of a class
  derived from the class that declares it, acting on the object being constructed or destroyed, also on
  what that object holds by value (``mp_State.m_Items``);
- in a default member initializer of that class;
- in a lambda that is only called there: held in a local that is only called,
  given to what only calls it (``fg_CallSafe``), or given to a local scope guard,
  ``g_OnScopeExit / [this] { ... }`` or ``fg_OnScopeExit([this] { ... })``.

Not in a lambda made there that can run after it returns: one kept in a member,
also by a default member initializer; a scope guard that is shared
(``g_OnScopeExitShared``) or whose value is moved away; a coroutine lambda,
which goes on after it suspends. A default member initializer of another class,
and the initializer of a variable, run outside of any phase.

**T12. Known code.** A call is of known code when the callee can be told:

- a direct call, also one written with operator syntax;
- a call through a pointer to a function or a member function that can only be
  one function: a call of that function;
- a final virtual call: a direct call to its body.

Its body may be in the translation unit or not. Given the collection, it is
judged by its declaration (R2, H1). Given a holder, by its body, where that is
compiled (R3.2).

**T13. Code that isn't known.** A virtual call that isn't final, a call through
a pointer that can be more than one function, a type-erased callable
(``TCFunction``, ``std::function``), and an Objective-C message send. Such code
may keep what it is given. A type-erased callable's call is a call of a member
of a class template's specialization that has no body in the unit and whose
parameters are the class template's own parameter pack,
``TCErased<void (CMap &)>::operator()``: what it calls is set at run time.

An Objective-C message send is given its receiver and its arguments by their
types: the collection or a holder given by a non-const reference or pointer is
given away; given by a reference or pointer to const, or by value, it is read.
What a message send returns can't be told: it is no view of what it was given.
An out-parameter under ARC (``[Object f: &pError]`` for ``NSError **``) is
given the variable's address. The Objective-C literals are message sends of
code that isn't known too: an array literal (``@[A, B]``) is given its
elements, a dictionary literal its keys and values, a boxed expression
(``@(Value)``) its value, each by its type; a string, selector, protocol or
boolean literal is given nothing.

The Objective-C statements are the constructs they correspond to for this
rule: ``@autoreleasepool`` is its body; ``@synchronized (Object)`` takes the
lock by a call of code that isn't known given ``Object``, then runs its body;
``for (id Element in Collection)`` is a loop whose element, an Objective-C
object pointer, is no view, the collection given to the enumeration, code
that isn't known; ``@throw`` is a throw; ``@try`` with ``@catch`` and
``@finally`` is a block whose exceptions may reach each handler (``@catch
(...)`` catches all), its ``@finally`` run on every way out of the block and
the handlers. A jump out of an ``@finally`` block is refused (section 6,
F6).

A call through a function wrapper (``std::function``, ``TCFunction``) is such
an indirect call: what the closure it holds returns isn't followed, and the
closure is judged where it is given to the wrapper (stated limit L11).

**T14. Generic code.** The code of a template: a function template, a member
function of a class template, the call operator of a generic lambda or of a
function object, a constructor. It is generic in a holder's class for what
enters it by a parameter, or as its object, whose declared type depends on the
template's parameters and is made of the holder's class: ``T &``, ``T *``,
``TCVector<T> &``, the object of ``TCMyOptional<T>``, at any depth of template
arguments, ``TCStorage<TCSharedPointer<T>>``, the storage of a future's
result. A closure written in a template's instantiation is generic code of
what that instantiation is made of (the enclosing function's and classes'
template arguments, at any depth) for what enters it with a declared type
that depends on the template's parameters: a capture of a variable so
declared, a parameter; the user's call of the template is judged. A capture of
any other type (``CApp *``, ``CApp &``) and the closure's ``this`` are judged
in its body, in every instantiation. The future and promise templates' own
closures (the framework's promise machinery: the namespace
``NMib::NConcurrency::NPrivate`` and the class templates ``TCFuture``,
``TCUnsafeFuture``, ``TCFutureWithFlags`` and ``TCPromise``) are generic code
of the holder they were instantiated for, whatever they capture. What it reaches along such a type's own structure,
the closure's captures among it, is reached generically.

The code of the actor's own class and of the holder's own class, a class that
itself declares an annotated collection, is never generic code. Neither is a
closure written in it. So it is of a class template's instantiation for the
members it or its bases declare, also of a type that depends on the template's
parameters: a member function of each instantiation, explicit or implicit, a
partial specialization's, a member function template's specialization, is
judged as a non-template class's member function; generic code is about what
enters through a template parameter or an argument, never about a class
template's own functions on its own annotated members.

**T15. Code that runs.** Only code that can run is judged:

- not a branch that an ``if constexpr`` discards, nor one a constant condition
  never takes, ``if (false)``, ``while (false)``;
- not the value a constant condition doesn't select,
  ``(false ? mp_Items : Local).f_Clear()``;
- not what comes after a ``return``, or after a ``switch`` whose every case,
  its ``default`` among them, returns;
- not a lambda made where code can't run;
- not what isn't evaluated, ``noexcept(Items.f_Clear())``, ``sizeof(...)``.

The ``default`` of a ``switch`` over each enumerator of an enum runs, and so
does what follows one without a ``default``: an enum can hold a value that no
enumerator names. Templates are judged as clang instantiated them. A report is
made once for each place and message, whatever number of instantiations make
it. Nothing is reported in a translation unit with an error that stops it from
compiling.

3. The rules
~~~~~~~~~~~~

**R1. Removing.** An entry may be lost only in these places:

- in a function of the collection's phases (T10), on its own object (T9);
- while the object is made or ended (T11);
- with ``Owner``, by the fresh key (R5).

Anything else that loses an entry is reported where it happens.

What loses an entry, a closed list:

R1.1. A call on the collection whose list effect is a removal (section 4,
table 4.2):

- a function of ``RemovingMethods`` (``f_Remove*``, ``f_Clear*``, ``erase``,
  ``clear``, ...), or one given only the constant 0 that the list says empties
  the collection (``f_SetLen(0)``);
- a function of the collection whose body calls a removing function on its
  object, also in a lambda that body calls where it is made (also through
  parentheses or as ``.operator()()``), at any depth of such calls and of the
  functions it calls; in a lambda that captures ``*this`` its ``this`` is a
  copy, another object;
- its destructor, ``mp_Items.~TCMap()``;
- an operator that isn't a lookup, an addition or a value operator:
  ``mp_Map = {}``, ``mp_Map -= Other``, also called by name, ``operator=``;
- a function that consumes the collection by its declaration (an explicit
  object parameter of rvalue-reference type, or a ``&&`` ref-qualifier), given
  an rvalue however it is made: ``fg_Move(mp_Map).f_Xor(Other)``,
  ``static_cast<CMap &&>(mp_Items).f_Xor(Other)``, ``((CMap &&)mp_Items)``,
  ``fg_Move(mp_State).m_Items.f_Difference(Other)``,
  ``f_GetIteratorDestructive() &&``, ``f_Entries() &&``. Not a const one, and
  not one whose explicit object is a reference to const or a copy,
  ``operator&(this CSet const &, ...)``;
- of a buffer owner that isn't node-stable (``TCVector``): every non-const
  function of it or of a view of it, adding operators (``<<``, ``+=``) too,
  except element access and iteration (section 4). Growing, shrinking,
  reordering or reserving moves its elements, so a pointer to one dangles as
  after a removal.

R1.2. A call through a handle: a removing function called on an iterator of the
collection, ``iEntry.f_Remove()``, also on a copy of it. A removing call
through a handle whose collection can't be told, a handle of the handle class
of an annotated member's type loaded from memory, is a removal from that
member: reported outside the functions of the member's phases,
``mp_iKept.f_Remove()`` in a normal function, also where the iterator was kept
by a function of the phases. In a function of its phases it is allowed, like
any removal.

.. Decided 2026-12-12 (C2), to be measured on the real tree before it is
   implemented. Not yet in the binary (NY5).

R1.3. An entry unlinked by another list: a function of
``EntryUnlinkingMethods`` given an entry of the collection removes it from the
collection that the entry is obtained from, in the same expression or through
unchanged locals: ``mp_Other.f_Remove(mp_Items.f_GetFirst())``,
``mp_Other.f_InsertAfter(pEntry, ...)``. Where that can't be told, a parameter
or a member, another list's function that unlinks the entry from whatever list
holds it (``f_InsertAfter``, ``f_InsertBefore``) removes it from every
collection of the receiving list's class but the receiving list itself when it
is a member of the own object. The receiving list's own removing function
(``f_Remove``, ``f_Extract``: a removal by its list fact on the list) removes it
from that list only. An entry unlinked into the same list is moved within it,
not removed.

R1.4. Replacing the collection: assigning it, moving out of it, swapping it
(``std::swap``, ``std::ranges::swap``, the collection's own swap), exchanging
it (``std::exchange(mp_Items, {})``), destroying it, making it again where it
is (placement ``new``, ``std::construct_at``). The same operations on a holder
remove from each collection it holds (R3).

R1.5. Writing the representation:

- a data member of the collection named from outside its member functions and
  written, ``mp_List.mp_pFirst = nullptr``. Only read, its value loaded or
  discarded, bound to a reference to const, a const member function called on
  it, or of a const type, it is a read;
- a write through a view of the representation (T4), also one that is neither
  given, kept nor returned, ``*mp_Map.f_Unlisted() = {}``, and through an
  entry's key that a function of the kind ``key`` gives,
  ``*mp_Subs.f_FindSmallestKey() = "x"`` (T2);
- a pointer to the collection given to ``delete``.

A pointer or reference member of the collection, only read, is followed to what
it refers to. To the collection itself, it is the collection. To anything else,
a node it links or another object, a change through it,
``mp_Coll.m_pSelf->f_Clear()`` or ``delete mp_Coll.m_pFirst``, can't be
followed and is reported as given away.

R1.6. A pointer to the collection as a data member taken,
``&CApp::mp_Items`` as a ``TCMap<...> CApp::*``: reported where it is formed,
whatever is done with it. A pointer to it as a const member only reads.

These don't lose entries: a lookup (``operator[]``, ``operator()``), an
addition, a value operator, a const function (also of a class with ``mutable``
members), making a handle (followed, R2), a function of ``FreshKeyFunctions``
(it only reads the collection), the set operations that the lists name as
reading their object, given an lvalue (``mp_Tags.f_Or(_Other)``), a standard
algorithm that the lists name as not modifying (``std::any_of`` over
``begin()`` and ``end()``), and every other function of a listed container
(the lists' trust, section 4).

Where it is reported: at the call, the operator or the write. The message
names the collection, its phases and the function:
"'mp_SyncVersionStates' is declared to lose entries only in Destroy, but is
changed here in 'fp_SyncOnVersionRemoved'; change it in a function of that
phase (DMibActorPhase)". ``Owner`` is no phase and isn't listed among them:
with ``Owner`` the message adds "or remove only the entry this call added, by
its fresh key". With no phase: "is declared to never lose entries ... remove
its entries only in its constructor or destructor". A function or a lambda in a
template argument is named by its line ("the lambda at line 61"), never by a
path.

.. example-before
   struct CSyncVersionKey
   {
     bool operator<(CSyncVersionKey const &_Other) const;
   };
   struct CSyncVersionState
   {
   };
   // (The model's actor with the phase flags.)
   #define CActor CPhaseActor

.. code-block:: c++

  struct CServer : CActor
  {
    DMibActorPhase(Destroy) TCFuture<void> fp_SyncDestroy();
    DMibActorPhase(Destroy) TCFuture<void> fp_SyncDestroyOther(CServer *_pOther);
    void fp_SyncOnVersionRemoved(CSyncVersionKey const &_Key);
    DMibActorEntries(Destroy) TCMap<CSyncVersionKey, CSyncVersionState> mp_SyncVersionStates;
  };

  void CServer::fp_SyncOnVersionRemoved(CSyncVersionKey const &_Key)
  {
    mp_SyncVersionStates.f_Remove(_Key); // warning: not in Destroy
    if (f_IsDestroyed())
      mp_SyncVersionStates.f_Clear(); // warning: a test of the flag allows nothing
  }

  TCFuture<void> CServer::fp_SyncDestroy()
  {
    mp_SyncVersionStates.f_Clear(); // fine: in Destroy, on its own object
    g_Dispatch / [this] { mp_SyncVersionStates.f_Clear(); }; // fine: a lambda made in Destroy
    co_return {};
  }

  TCFuture<void> CServer::fp_SyncDestroyOther(CServer *_pOther)
  {
    _pOther->mp_SyncVersionStates.f_Clear(); // warning: another object
    co_return {};
  }

**R2. Handing out.** Within a function the check follows every changeable view
and handle of the collection: local pointers and references, also initialized
or assigned by ``std::addressof`` or through a cast, iterators and their
copies, a structured binding, the values of a conditional and the last of a
comma, a copy of a pointer that a lambda captured, and a pointer assigned the
collection on some paths (``if (bActor) pItems = &mp_Items;``). What a function
with a body in the unit returns of its object and of what it is given is
followed. A call of a closure held in a local is a call of its body: what it
returns is what its body returns of what it captured (its ``this``, its copies,
what it refers to by reference). What a function without a body in the unit
returns, where it was given a changeable view of the collection, may be that
view, and is judged as it: ``fg_IdBodiless(mp_Items).f_ForEach(...)``.

A store that a closure called in the function makes into a local that it
captured by reference is a store of the function into that local, followed as
the function's own: what the closure stores there reaches the local at each
call of it, as a function's stores through a reference parameter do. This
holds while the closure, and each closure it is written in up to that
function, is only called directly or captured into a closure that is so;
a closure given, kept or copied stores into the local at a time the function
doesn't follow, and its store is a keeping where the closure makes it.

A local pointer pointed
elsewhere on every path is of something else. It is still of the collection
when it is pointed at what may be the collection, ``pItems = bChoose ? pItems
: &Local``, also through a copy kept before, and when a jump can pass the
assignment. Pointing a pointer to the collection elsewhere, also through a
reference to the pointer or a pointer to it, ``*ppItems = nullptr``, changes
nothing. A comparison of addresses is a read.

A changeable view or handle that leaves the function is a hand-out. A hand-out
is judged in one of two ways:

- **a change where it is made**: judged as a removal at that point. It is
  allowed where R1 allows a removal, and reported elsewhere. The message says
  how the view leaves, then the rule: "'mp_Items' is kept here in the member
  'mp_pKept', through which it can lose entries after 'f_Keep' returns; it is
  declared to lose entries only in Destroy, but is changed here in 'f_Keep' by
  this; do this only in a function of that phase (DMibActorPhase), or use a
  pointer or reference to const" (likewise "is kept here in memory that
  outlives", "is kept here by the 'CWalker' constructed from it", "is put here
  in 'p', which a lambda captures by reference", "is put here in 'p', whose
  address is given to 'fg_KeepPtr', which can keep it", "is captured here by
  the lambda at line 12" (by an Objective-C block: "by a block"), "is given
  here by non-const reference or pointer to
  'fg_Dump'", "is returned here by non-const reference or pointer", "has its
  address converted here to 'void *'"). Where the removal that such a view
  leads to is reported in the same function, the view put in the local the
  removal loads, or the conversion the removal is given (also through a cast
  back of the local it is put in), the hand-out is a note of the removal's
  report: one defect, one report;
- **given away**: reported in every function, with the message "is given away
  here where the check can't follow it, so removals from it can't be checked"
  (of a handle kept in a member: "is kept here in the member 'mp_iKept' by an
  iterator or a view of it, and so is given away here").

The closed list of the ways a changeable view or handle leaves a function:

H1. Given to a known function's parameter by a non-const reference or pointer,
also a constructor (``CRequestWalker Walker(mp_Requests)``), also past the
parameters of a C-variadic function: a change where it is given. This is
decided by the parameter's declaration, on purpose, whatever the body does,
also when the body is in the unit, and also when it has no body there. A
constructor or destructor may make this change: it is not given away there.
A holder given so is judged differently (R3).

Not a hand-out: a parameter by reference or pointer to const, a read; a
parameter of a listed container by value, a copy; a function of the collection
itself, whose list decides (section 4); a function of ``FreshKeyFunctions``; a
function that gives back what it is given (``MoveFunctions``,
``ForwardFunctions``, ``std::launder``, ``std::to_address``,
``std::assume_aligned``), whose result is followed; a standard function that
calls nothing it is given and gives back no reference or pointer; a standard
algorithm, by its listed effect.

The collection given to a move function, ``fg_Move(mp_Items)``, is passed on by
a non-const reference: a change where it is given. What the move gives, bound
to a parameter of rvalue-reference type, consumes it (R1.1).

H2. Kept: stored into memory where it outlives the function. That is a member,
also a member of a member held by value, an array element or a slot reached
through a member; a global or a static; what a pointer points to; a member of a
struct, also of a local struct, ``struct { CMap *m_p; } Kept{&mp_Items};``; an
object made from it, ``CHolder Holder(iEntry)``; a reference member's
initializer, ``mr_Items(mp_Items)``, also a default member initializer,
``TCMap<...> &mr_Items = mp_Items;``; the braces of a class that holds a
reference. A change where it is stored.

- In a constructor, a destructor or a default member initializer it is given
  away: what keeps it can use it after they end.
- In a function of the collection's phases it is allowed: the phases only
  begin.
- Kept in a member declared ``DMibActorEntries`` with the same phases, of the
  same object, it is allowed anywhere. Its uses are checked as the
  collection's, in every unit. Keeping another object's collection in it is a
  change of that collection where it is kept.
- A pointer to the collection put in an element of a local array,
  ``decltype(pItems) Aliases[] = {pItems}``, holds its value there. A read of
  that element, ``Aliases[0]``, or of one whose index isn't a constant, is the
  collection. The array given or kept whole is a change where the pointer was
  put in it. Put in a member of a record, or in a list of another kind, the
  pointer is a change where what holds it is written, given or kept, as
  ``{&mp_Items}`` is.

H3. Captured by a closure that leaves: a lambda that isn't called where it is
made, a coroutine lambda, an Objective-C block. A view captured by a closure
(the collection's or a holder's address, the object a member function was
called on, its ``this`` under any name, what the own object owns through a
unique owner or a pointer) is followed into the closure's body, never a
hand-out by itself: what the body does with it is judged there, by the body's
place (in the phases of the function that made the closure, T10; a removal
outside them, or giving it to code that isn't known, is reported in the body).
The capture is reported as a hand-out when the closure's body isn't analysed
(refused, past the budget, or never instantiated). A pointer to a holder
captured by copy is followed into the closure's body also when the closure
can't name what it points to (a pointer an enclosing closure made of its own
capture, a parameter's pointee): the body judges what it does with it by the
members it names. A pointer to the collection itself that the closure can't
name is judged at the capture. A handle captured by copy,
and an init-capture by reference, are followed so too; a handle captured by
reference is the function's own object when the closure doesn't leave (it is
only called directly), and is reported at the capture otherwise. What a local
pointer captured by reference holds is followed into the closure's body, but
not into a coroutine lambda's, whose ``co_return`` of a capture isn't judged:
there it is reported at the capture.

A closure that captures a local by reference (also by an init-capture by
reference bound to the local named whole, ``[&rp = p]``) leaves with what the
stores that reach the capture put into the local, also into an element of a
local array: a view of the collection there is kept where the closure is
made. A view stored
into a pointer local after the closure that captures it by reference captured
it is followed into the closure's body too, as what the local holds: the
closure's body is analysed with everything the maker stores into the local,
and what it does with it is judged there. Such a store is a change where it is
stored when the closure's body isn't analysed, when the closure is a coroutine
lambda, when more than one closure captures the local, or when the closure
can't name what is stored (another object's collection reached through a
parameter); so is a store into an element of a local array after the capture,
and a store into a member of a local struct always. A closure's captures are
what its maker gave them: a by-copy pointer's value, what a captured reference
designates, what a captured local holds anywhere in the maker. A local that a
closure only reads stays the maker's. What a by-reference capture refers to
after the frame of the function that made the closure ends isn't followed
(stated limit L12).

H4. Returned by a non-const reference or pointer, ``TCMap<...> &fp_Items() {
return mp_Items; }``: a change at the ``return``. Its caller can remove
anywhere. A ``co_return`` or ``co_yield`` is a return by the promise's value
type: the parameter of the promise's ``return_value`` or ``yield_value`` the
call is made to, or, of one that is a function template's (its parameter is
deduced from what it is given), of the promise's own functions of that name
that aren't templates and that the call could select for the operand's type
(their parameter takes that type, by reference or by copy, a base of its
class, a pointer to it, a number for a number). Of a reference (a future or
generator of a reference) the promise keeps a reference to what the operand
names, and of a pointer it takes by value the pointer: it is returned as by a
``return`` from a function with that result type, ``TCFuture<TCMap<...> &>
f_Items() { co_return mp_Items; }`` and ``co_yield &mp_Items`` into a
generator of ``TCMap<...> *`` a change at the ``co_return`` or ``co_yield``,
into one of a reference or a pointer to const a read, also of a holder given
to a generic ``return_value`` (R4 isn't asked of it there). Otherwise the
value is the promise's copy: what it refers or points to is returned, by the
type the call takes it as (a pointer given to a generic ``return_value`` as a
pointer to non-const is returned so, also into a future of a pointer to
const); a holder given to a generic ``return_value`` of a promise of a value
is given to that generic code (R4). When the value type can't be told (a
promise with only generic functions, or ones that disagree), the reference
the call takes decides. In a coroutine lambda
made in a constructor or destructor it is the closure's, which leaves: a
change there.

H5. Converted to bytes: the collection's address converted to ``void *``, to
another unrelated pointer, or to an integer is a view of its representation. A
change where the conversion is formed, also when the result is only kept in a
local and cast back. In a constructor, a destructor or a default member
initializer it is given away, as a keeping is (H2), also of a holder's address
(R3.1); in a function of the collection's phases it is allowed, as a keeping
is. Which casts make such a view is one closed list of clang's
cast kinds, whatever the cast is written as (implicit, C-style, functional,
``static_cast``, ``reinterpret_cast``, ``const_cast``, ``dynamic_cast``, an
address space cast, ``__builtin_bit_cast``):

- they make a view: a bit cast of a pointer, of an object's value or of a
  glvalue; a pointer to an integer; an address space conversion; to a union; to
  an Objective-C or block pointer; ``dynamic_cast<void *>``;
- they keep the address and are looked through: a no-op, to a base or derived
  class, ``dynamic_cast`` to a class, a load, an array's decay, atomic, ARC;
- they give no view: numbers, nulls, member pointers, tests, ``void``,
  conversions by a function.

``std::bit_cast`` is the builtin at its call. So is any function whose body
makes such a view of what it is given, judged at the call, of the argument.

H6. Given to code that isn't known (T13): given away, in every function, also
in a function of the phases. Such code may keep what it is given. So is a
member function of the collection, or of a handle, called through a pointer to
a member function that can be more than one function.

H7. Given to what the lists don't follow (section 4, table 4.2): a function of
the collection given a callable, ``f_ForEach(Lambda)``; a function of the
collection whose result is a pointer to a view, or a non-const reference or
pointer to a part it holds by value; a virtual function of the collection. Given
away.

H8. A pointer to the collection given by a reference to the pointer, or a
pointer to it, by which the callee can keep or re-point it (``T *&``, ``T *&&``,
``T *const &``, ``T **``, a generic ``T const &`` given the pointer,
``fg_Keep(T &&)`` given ``&mp_Items``): in a constructor or destructor, given
away; elsewhere, as H1, said so ("is given here by non-const reference or
pointer to 'fg_Keep'").

H9. Handles. A handle (T5) leaves as a view does: returned, kept, captured, or
given to code that isn't known. Given to a known function by value or by
reference, other than the handle's own member functions, a listed function or
a standard function that only reads it: a change where it is given. In a
constructor or destructor, a handle given to a function by value, or to one
whose body isn't in the unit, is given away: the function can keep it; given by
reference to a function whose body is in the unit, it is used there while the
object is made: a change where it is given. A standard function that calls what
it is given, like ``std::async``, or an algorithm given a function object, uses
the iterator it is given like that function object would; a standard algorithm
that the lists name as not modifying only reads.

.. TODO(decision): the head's narrowing of "hand-outs in constructors are
   given away" for a handle given by reference to a function whose body is in
   the unit (262285ade655); OPEN-2.md item 1.

Not hand-outs:

- a const view or handle;
- the hidden iterators of a range-based ``for`` over the collection, which the
  language only steps, compares and dereferences. Its loop variable is an
  entry;
- a copy (T7);
- an entry, and a pointer to an entry or its value (stated limit L7), or to its
  key that an iterator or a node gives (T2);
- the object of a member function with a body in the unit: that body judges
  its own ``this``;
- the object a member function was called on, returned by it: it is its
  caller's, judged at the caller;
- a result of a function without a body that isn't the collection's, and that
  wasn't given a changeable view of it (R2): it is judged at its ``return``, in
  the unit that has its body.

Where it is reported: where the view leaves, at the argument, the value
stored, the capture, the ``return`` or what a cast converts (``&mp_Map`` of
``mp_pKept = &mp_Map`` and of ``(char *)&mp_Map``).

.. example-before
   struct CSubscription
   {
   };

.. code-block:: c++

  struct CSyncActor : CActor
  {
    DMibActorEntries(Destroy) TCMap<CStr, CSubscription> mp_Subscriptions;
    void f_Dump();
    TCMap<CStr, CSubscription> &fp_Subscriptions();
  };

  struct CTaker { virtual void f_Take(TCMap<CStr, CSubscription> &_Subscriptions); };
  CTaker *g_pTaker;
  void fg_DumpSubscriptions(TCMap<CStr, CSubscription> &_Subscriptions);
  void fg_DumpSubscriptionsConst(TCMap<CStr, CSubscription> const &_Subscriptions);

  void CSyncActor::f_Dump()
  {
    fg_DumpSubscriptions(mp_Subscriptions); // warning: given by a non-const reference
    fg_DumpSubscriptionsConst(mp_Subscriptions); // fine: a const reference only reads
    g_pTaker->f_Take(mp_Subscriptions); // warning: given away to a virtual function
  }

  TCMap<CStr, CSubscription> &CSyncActor::fp_Subscriptions()
  {
    return mp_Subscriptions; // warning: returned by a non-const reference
  }

**R3. Holders.** What is done to a holder (T8) is done to each collection it
holds.

R3.1. Replacing or ending a holder is a removal from each collection it holds,
judged by R1:

- assigning it, also by a defaulted assignment, ``mp_State = CState()``;
- moving out of it: an rvalue of it bound to a parameter of rvalue-reference
  type by the callee's declaration (a move constructor, a move assignment, any
  function's ``&&`` parameter), ``CState Old = fg_Move(mp_State)``. That holds
  also for either value of a conditional, ``fg_Move(bChoose ? mp_First :
  mp_Second)``, through local references, an rvalue-reference local,
  ``auto &&rState = fg_Move(mp_State)``, an accessor, ``fg_Move(fp_State())``,
  an owning pointer, ``fg_Move(*mp_pState)``, ``fg_Move(*mp_pState.f_Get())``,
  or a local pointer to it. What a function's own rvalue-reference parameter
  refers to was given to be moved from: it is judged at the caller;
- swapping it, ``std::swap(mp_State, Other)``, ``std::ranges::swap``, also of an
  array of them, ``std::swap(mp_States, Empty)``;
- exchanging it, ``std::exchange(mp_State, CState{})``;
- destroying it, ``mp_State.~CState()``, ``std::destroy_at(&mp_State)``;
- making it again where it is, ``new (&mp_State) CState{}`` or
  ``std::construct_at(&mp_State)``. Their other arguments are given to the
  construction they make, as those of a function of ``ConstructionFunctions``
  are;
- writing its bytes or making an object there: its address, or what may be its
  address, reaching ``memset``, ``memcpy``, ``memmove``, ``bzero``,
  ``fg_MemClear``, ``fg_MemCopy``, ``fg_MemMove``, ``std::construct_at``,
  ``std::destroy_at``, placement ``new`` or ``delete``. It is reported at the
  call, not at a cast given to it;
- a view of its representation: a cast of its address to an unrelated object
  pointer that isn't to const (``void *``, ``unsigned char *``, ``char *``,
  ``std::byte *``, another class) or to an integer, or of the object to an
  unrelated type that isn't const, ``reinterpret_cast<CBytes &>(mp_State)``, by
  the cast kinds of H5;
- replacing, clearing, detaching or moving an owner of the ``shared`` or
  ``unique`` kind that owns a holder: ``mp_pState = nullptr``,
  ``mp_pState.f_Clear()``, ``reset()``, ``f_Detach()``, ``release()``. A shared
  owner may hold the last reference, so replacing it may destroy what it owns.
  This is so also for the actor's pimpl, ``mp_pInternal.f_Clear()``;
- a hand-written owner listed in ``OwnerTypes`` (``CRound149Owner=unique``):
  what it owns, also through its ``operator->``, is removed by its
  ``f_Reset()``. A class that isn't listed owns nothing that can be told;
- a member function of a holder that isn't an owner, isn't const, has no body
  in the unit and has one of the names ``f_Clear``, ``clear``, ``reset``,
  ``f_Reset``, ``f_Detach``, ``release``, ``f_CreateNew`` and ``emplace``:
  ``mp_State.f_CreateNew()`` of a ``TCOptional<CState>``. It can replace what
  that class holds by value, so it removes from what that holds, and from
  nothing that it only points to. One whose body is in the unit is judged by
  what it does.

.. TODO(decision 3): the owner's pending decision. Reading (b): any non-const
   member function of a holder without a body in the unit is a change at the
   call, whatever its name. Measured: widening to (b) adds 304 reports in 42
   real units, mostly the actor's own bodiless functions. Until the owner
   decides, the text is reading (a), these names only.

The address of a holder, ``&E``, ``std::addressof(E)``, ``this``, or what an
owning pointer gives of what it owns (``f_Get()``, ``*p``, ``p->``), is
followed as the collection's own aliases are: through the conversions that
keep it, a conditional, an offset (``p + 0``, the same object, also of the
collection itself), a local, also one pointed elsewhere on some paths only, a
pointer to that local, a local array's element, and a function given it that
gives back a pointer of its class (``std::to_address``, ``std::launder``).

Not a removal:

- ending or clearing a pointer of the ``pointer`` kind (``TCAutoClearPtr``);
- replacing a handle to an actor (``TCActor``);
- copying from a holder: a copy's source isn't changed;
- what the function's own copy or own owner holds (T7, T9). A local copy of a
  shared owner, ended or replaced, leaves what it refers to with the member it
  was copied from.

An implicit or defaulted copy or move constructor or assignment has no body
of its own here. What it does is judged at its call, as R3.1 says.

Assigning or moving a holder also overwrites the phase flags it holds. That is
the function phase rule's.

R3.2. Handing out a holder is handing out each collection it holds. Every
hand-out of R2 applies to a holder as to the collection, with these
differences:

- given to a known function by a non-const reference, H1 doesn't apply. The
  holder is followed into the callee's body: a use there of an annotated
  member through the parameter, ``_State.m_Items.f_Clear()``, is a removal from
  that member, judged in the callee as in any function, whatever object the
  holder is part of. The difference from H1 is deliberate;
- the callee without a body in the unit, and not generic: judged in the unit
  that has its body (stated limit L2);
- given to generic code: R4;
- a non-const member function called on a holder is judged in its own body.
  Without a body: R3.1's names.

These holders are handed out: the one the code names, its own; what a pointer
parameter points to; what an owner of ``OwnerTypes`` owns; an element of a
container of holders, ``mp_Plain[1]``, ``*mp_Plain.f_FindEqual(1)`` of a
``TCMap<int, CState>``. An owner of any kind that is handed out whole, kept,
given away or given to generic code, hands out what it refers to.

These are not handed out, as decided:

- a holder reached through a pointer loaded from memory (``mp_pOther->mp_H``,
  ``*mp_pRawH``), kept or returned: its address was judged where it was kept.
  Given to generic code, to code that isn't known or to other code, it is
  judged at that call like a named one;
- an entry of a collection the rule follows: an inner collection of a nested
  annotated collection (stated limit L5);
- the actor itself. A removal through a kept pointer to the actor names the
  annotated member and is judged where it is done, also in generic code;
- the object a member function was called on, returned by it: its caller's;
- what the object of a virtual call that isn't final reaches through pointers.
  The object itself is handed out as itself (H6). What it reaches through
  pointers was put there by a store judged where it was made.

.. example-before
   struct CAddress
   {
     bool operator<(CAddress const &_Other) const;
   };
   struct CListenState
   {
   };
   template <typename t_CType>
   struct TCUniquePointer
   {
     t_CType *m_p = nullptr;
     t_CType &operator*() const { return *m_p; }
     t_CType *operator->() const { return m_p; }
     void f_Clear();
   };
   // (The model's CActor has no virtual fp_Destroy.)
   #define override

.. code-block:: c++

  struct CTrustManager : CActor
  {
    struct CInternal : CActorInternal
    {
      DMibActorEntries(Destroy) TCMap<CAddress, CListenState> m_Listen;
    };
    TCUniquePointer<CInternal> mp_pInternal;

    void f_DropInternal()
    {
      mp_pInternal.f_Clear(); // warning: ending what mp_pInternal owns ends m_Listen
    }
    DMibActorPhase(Destroy) TCFuture<void> fp_Destroy() override
    {
      mp_pInternal.f_Clear(); // fine: in Destroy, the actor's own state
      co_return {};
    }
    void f_Copy()
    {
      auto Listen = mp_pInternal->m_Listen; // fine: a copy of its own
      Listen.f_Clear();
    }
  };

**R4. Generic code.** Generic code (T14) is judged at the call, not in its
body, for what it does to a holder or to the collection that entered it
generically. This is one rule, for every kind of template code.

- Each call of generic code given a changeable view of a holder by a generic
  parameter, at any depth (the object it is called on, an argument, a pointer
  to a pointer to the holder, an aggregate holding a pointer to it), with or
  without a body in the unit, is a change of the holder's collections at the
  call: ``mp_Optional.f_Emplace()``, ``std::ranges::destroy_at(&mp_State)``,
  ``g_Reset(mp_State)``. It is allowed where R1 allows a removal: a local
  generic lambda used on the own holder in a function of the phases,
  ``auto fReset = [](auto &_V) { _V = {}; }; fReset(mp_H);``, is allowed.

  .. decided 2026-12-12 (NY11), not yet in the binary: the local generic
     lambda's body is still judged.

  Outside the phases it is reported at the call. The collection itself given
  to generic code by a non-const reference is H1, a change at the call too. A
  holder in storage that can hold anything (T8), given so, is judged at the
  call alike.

  .. decided 2026-12-13, not yet in the binary: the eighth review's R3, a
     holder in raw storage given to generic code (the log of 2026-12-13 07:11:
     "the scoping uses layoutHolds").

- The body of the generic code isn't judged for it: not the instantiated call
  operator of a generic lambda, not a member function of a class template
  instantiated with the holder's class.
- A listed container's own function is what its list says (section 4).
- What generic code reaches otherwise is judged in its body, like any code: a
  global, a pointer stored in a type that isn't the template's,
  ``_Registry.m_pState`` of a ``CRegistry &``, a parameter of a type that
  doesn't depend on the template's parameters.
- An actor given whole to generic code: at the call, the members of the classes
  of its holders that the callee is generic in. A use of one of the actor's
  annotated members in the generic body, ``_App.mp_Items.f_Clear()``, is judged
  in its body, like in any function. What generic code does to the whole actor,
  ending, destroying or deleting it, is a stated limit (L6).

A local alias, iterator or view declared in a generic lambda is followed in
each instantiation's call operator.

.. example-before
   struct CEntry
   {
   };
   // (The model's CActor has no virtual fp_Destroy.)
   #define override

.. code-block:: c++

  template <typename t_CState>
  void g_Reset(t_CState &_State)
  {
    _State = {}; // not judged here: generic in CState
  }

  struct CApp : CActor
  {
    struct CState
    {
      DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items;
    };
    CState mp_State;

    void f_Reset()
    {
      g_Reset(mp_State); // warning: a change of m_Items at the call
    }
    DMibActorPhase(Destroy) TCFuture<void> fp_Destroy() override
    {
      g_Reset(mp_State); // fine: in Destroy, the own holder
      co_return {};
    }
  };

**R5. The Owner credit.** With ``Owner``, a function may remove an entry by a
key that it made fresh for the entry. All of these must hold:

1. Made. The key is the result of a function of ``FreshKeyFunctions``
   (``fg_RandomID``, ``fg_FastRandomID``) given the same collection of the same
   object as the removal.
2. Added with. The function added the entry by that key, with a function of
   ``EntryAddingMethods`` given the key for the key's parameter:
   ``mp_Downloads[DownloadID]``. ``f_InsertWithHint(Key, 0)``, whose key
   parameter is the second, isn't added with ``Key`` given first. A removal by
   a fresh key that was never added is reported.
3. Removed by it. The removal is a removing function given that key, of the
   same collection of the same object.
4. Unchanged. The key reaches the removal unchanged: itself, or a copy of it,
   assigned, copy-initialized, captured by copy, or copied into a member of a
   local struct the check follows (``CCleanupState State{fg_RandomID(...)}``
   then ``f_Remove(State.m_ID)``). This is proven by writes. A key that is never
   written after it is made, or that is const, stays unchanged through any
   lambda, also one that captures it by reference, also one called in place.
   A lambda that writes the key it captured by reference, or a ``mutable``
   lambda that changes its own copy, ends it.
5. In the call. The removal is in the function itself, or in a continuation or
   a lambda that it made, also when that runs after the function returned: a
   cleanup kept in a member, a continuation given to ``>``,
   ``g_OnScopeExitActor``.
6. The same object. The collection is reached the same way at the making and
   at the removal:

   - through ``this``, or the own object's pointer (T9) such as ``pThis``;
   - through a pointer member, ``mp_pCur->m_Owned``, only when the pointer is
     unchanged between the making and the removal. These may change it: a
     write of it; where the unit takes its address other than to load or store
     it, also in a default member initializer (``CState **mp_ppCur =
     &mp_pCur;``), a store of its type through what isn't known to be
     elsewhere, a non-const member function called on an object that can hold
     its address, and a call given what can hold it; and a suspension
     (``co_await``, ``co_yield``), where another call of the actor may run.
     A listed container's own function called between doesn't change it: the
     lists' trust. A suspension doesn't change a pointer member that is the
     own object's pointer (T9: the member ``m_pThis`` of
     ``DMibDelegatedActorImplementation``, a member declared ``DMibOwnActor``,
     or one that keeps that status by its name), read on the own object, nor a
     const one: a member that is the own actor read on the own object is the
     same object across suspensions. A write of it whose code the check sees
     ends that: a store, a call or a closure whose body writes it, a
     destructor run at an object's end, a scope's end among them, whose body
     writes it, and a function the lists say swaps or exchanges what it is
     given (``std::swap(m_pThis, _pOther)``), given it. The suspension's own
     machinery and a call of code whose body isn't seen, that the lists don't
     describe, don't. The own object's unique owner of its pimpl, read on the own object,
     ``mp_pInternal->m_Owned``, is the same object across suspensions alike;
     an owner's own function that isn't const, called on it (an assignment,
     a reset), is a write of it the check sees, whatever its body. A closure
     made with the own object (``[this, Key]``) is no write of the member: it
     reads the member when it runs, so the writes of the member on a way from
     its making count, and its own body where it writes the member;


   - in an element of a listed collection by a constant key,
     ``mp_Nodes[1].m_Owned``: the same element only when the keys are equal
     constants, compared as values whatever their written form, and the outer
     collection isn't changed between (an addition, a removal, or a call that
     may change it ends that);
   - through a loop's node: only while the loop variable is unchanged;
   - through an owner: what a function of ``OwnerAccessMethods``, or the
     owner's ``*`` and ``->``, gives is the owned object, one object however
     it is reached, with a body in the unit or not (an owner's own code is
     never walked, section 4). Any other function of an owner
     without a body gives what can't be told, ``f_GetFallback()``: no credit.

The credit is proven by what flows into the key and into the object and by
their writes, never by the form of a capture. These are the same key and the
same object: a pointer to the object the key was made through (``pThis =
&This`` of ``auto &This = *m_pThis``); a copy of the own actor pointer
(``[=, pThis = m_pThis]``); the key and the own actor pointer captured by
reference (``g_OnScopeExit / [&] { pThis->mp_Downloads.f_Remove(DeleteID);
}``) by closures that never write them and that the function doesn't write
after; and a removal in a lambda the call made that runs after it returned (a
``g_ActorSubscription`` cleanup).

The credit is decided for each removal. A removal that misses one condition is
reported by R1, with the ``Owner`` text of the message.

This rule follows the changes of a pointer member. The deliberate limit of the
other annotations, that a pointer or owner member isn't taken to be pointed
elsewhere within a body, isn't one of this rule.

.. example-before
   struct CDownload
   {
   };
   struct CAssetDownload
   {
     struct CResult
     {
     };
   };
   struct CDebugManagerApp : CDistributedAppActor
   {
     struct CServer : CActor
     {
       DMibDelegatedActorImplementation(CDebugManagerApp);
       TCFuture<CAssetDownload::CResult> f_DownloadAsset(CAssetDownload _Params);
       TCFuture<void> fp_Transfer();
     };
     DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();
     DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;
     void f_Cancel(CStr const &_DownloadID);
   };

.. code-block:: c++

  TCFuture<CAssetDownload::CResult> CDebugManagerApp::CServer::f_DownloadAsset(CAssetDownload _Params)
  {
    auto const pThis = m_pThis;
    auto const DownloadID = fg_RandomID(pThis->mp_Downloads);
    auto &Download = pThis->mp_Downloads[DownloadID];

    auto Cleanup = co_await fg_AsyncDestroy
      (
        [pThis, DownloadID]() -> TCFuture<void>
        {
          if (pThis->mp_Downloads.f_FindEqual(DownloadID))
            pThis->mp_Downloads.f_Remove(DownloadID); // fine: the entry of this call, in a lambda it made
          co_return {};
        }
      )
    ;
    CDownload *pDownload = nullptr;
    auto OnResume = co_await fg_OnResume
      (
        [&]() -> CExceptionPointer
        {
          pDownload = pThis->mp_Downloads.f_FindEqual(DownloadID); // reads the key: it stays unchanged
          return {};
        }
      )
    ;
    co_await fp_Transfer();
    pThis->mp_Downloads.f_Remove(DownloadID); // fine: the key and pThis are never written
    co_return {};
  }

  void CDebugManagerApp::f_Cancel(CStr const &_DownloadID)
  {
    mp_Downloads.f_Remove(_DownloadID); // warning: a key this call didn't make
  }

**R6. DMibActorEntryCleared.** ``DMibActorEntryCleared(Member)`` on a pointer
member says that it holds null or an entry of ``Member``. ``Member`` is a
collection member of the same class that may lose entries at any time. Every
removal from ``Member`` clears the pointer, in the same synchronous step, when
it pointed to the removed entry. ``Member`` needs no ``DMibActorEntries``. If it
has one, its phases still apply. The name is provisional.

R6.1. At each removal. Every removal from ``Member`` that R1 and R2 find is
checked: a removing function, a removal through an iterator, an assignment, a
move out, a swap, a change of what holds it, a hand-out that is a change. That
is so on any object, and in any function, lambda or coroutine, except the
constructor and destructor of its class acting on their own object. A removal
by a function that ``Member``'s class inherits is a removal of ``Member``
(``TCSet`` and ``TCMapWithPool`` remove by ``TCMap``'s functions).

The pointer of the same object must be set to null with nothing in between
that can disturb it, either before the removal on every way to it, or after it
on every way out of it. These disturb: what can suspend, call other code, write
memory, or end an object whose destructor isn't trivial. These don't:

- constructing or ending an object of ``Member``'s class, of a class it derives
  from, or of its element type: the temporary of ``Member = {}``, an element
  given to an insertion, ``m_Items.f_Insert(CEntry{})``;
- a move or forward function, ``fg_Move(Local)``;
- a function of ``Member``'s class called on the same object's ``Member`` that
  no list names as removing and that is given no callable: a lookup,
  ``operator[]``, ``operator()``, an insertion. Its code is the collection's,
  trusted by the lists:
  ``if (auto *p = I.m_Listen.f_FindEqual(Key)) I.m_Listen.f_Remove(p);``
  after the clearing;
- a store into a member of a number or enumeration type, also of an element
  that a lookup gives, ``I.m_Listen[Key].m_Value = 1``. Not a member of a
  union whose storage overlaps the pointer (a member of the union that holds
  the pointer, also one beside the anonymous struct the pointer is in): that
  writes the pointer's storage, so it disturbs and is reported; a member
  beside the pointer in its own struct doesn't overlap it;
- setting another pointer declared of the same ``Member``, on the same object,
  to null: two pointers cleared one after the other around one removal are
  each cleared.

Where the object that holds both ends as a whole, destroyed, by
``std::destroy_at``, made again by ``std::construct_at`` or placement ``new``,
or by what an owning pointer of it does, there is no removal.

A removal of one entry, given its pointer or a reference to it held in a local
that isn't changed between, may instead come after a test that the pointer
isn't that entry: ``==`` on the way where it is false, ``!=`` where it is true.
After the removal, a test of the pointer for null that ends where it is read
(``if (m_pPrimary)``, ``!= nullptr``) clears it on the way where it is null:
``if (m_pPrimary) m_pPrimary = nullptr;`` clears it on every way.

Anything else is reported at the removal: "'m_Listen' loses an entry here in
'f_AddListen', but 'm_pPrimaryListen', declared to be cleared with the entry
it points to (DMibActorEntryCleared), isn't cleared in the same synchronous
step; ...". A removal that the rules find but that no call or construction of
analysed code carries (a pointer to the member formed, code that isn't
analysed) is reported as "can lose an entry here in a way that isn't followed".

R6.2. At each store. What is put in the pointer is checked as for a pointer
declared ``DMibActorEntriesOf(Member)`` (R7). It must also have been looked up
in the same synchronous step as the store: an entry looked up before a
suspension may have been removed during it.

R6.3. At each read. What is read from the pointer is an entry of ``Member``
where it is read. Kept across a suspension, it is reported by
malterlib-coroutine-actor-reference, as any pointer into the actor's data.

R6.4. The class. A class that declares such a pointer has each copy and move
constructor and assignment deleted or written. A defaulted or implicit one is
reported, at it or at the class: a copy's pointer would point into the
source's member, which is cleared with the source's entries only.

R6.5. Misuses, each reported at the declaration and crediting nothing: on
anything but a non-static, non-``mutable`` pointer member; when the class
itself declares no one non-static data member named so; when the pointer's
type doesn't point to an element of it; together with ``DMibActorEntriesOf`` or
``DMibStaticStorage``; on a ``Member`` that isn't a listed container (T1).

A pointer declared in an anonymous struct or union of the class names a member
of the class around it, as a member of that class: it is credited, the class
rule (R6.4) is the class's (the anonymous union's own implicit operations are
no code of their own), and its clearing through the anonymous member is its
clearing.

A member that only ``DMibActorEntryCleared`` names, with no
``DMibActorEntries``, may lose entries anywhere. Only the clearing of its
pointers is verified at each removal.

.. example-before
   struct CAddress
   {
     bool operator<(CAddress const &_Other) const;
   };
   struct CListenState
   {
   };
   template <typename t_CType>
   struct TCUniquePointer
   {
     t_CType *m_p = nullptr;
     t_CType &operator*() const { return *m_p; }
     t_CType *operator->() const { return m_p; }
   };
   struct CInternal;
   struct CTrustManager : CActor
   {
     TCUniquePointer<CInternal> mp_pInternal;
     TCFuture<void> f_RemoveListen(CAddress _Address);
     TCFuture<void> f_AddListen(CAddress _Address);
     TCFuture<void> f_SetPrimaryListen(CAddress _Address);
     TCFuture<bool> fp_Save(CAddress _Address);
   };
   // (The model's CActorInternal has no f_WaitForInit.)
   struct CActorInternalWithInit : NMib::NConcurrency::CActorInternal
   {
     TCFuture<void> f_WaitForInit();
   };
   #define CActorInternal CActorInternalWithInit

.. code-block:: c++

  struct CInternal : CActorInternal
  {
    CInternal(CInternal const &) = delete;
    CInternal &operator=(CInternal const &) = delete;
    TCMap<CAddress, CListenState> m_Listen;
    DMibActorEntryCleared(m_Listen) CListenState *m_pPrimaryListen = nullptr;
  };

  TCFuture<void> CTrustManager::f_RemoveListen(CAddress _Address)
  {
    auto &Internal = *mp_pInternal;
    co_await Internal.f_WaitForInit();
    if (auto *pListen = Internal.m_Listen.f_FindEqual(_Address))
    {
      if (pListen == Internal.m_pPrimaryListen)
        Internal.m_pPrimaryListen = nullptr;
      Internal.m_Listen.f_Remove(pListen); // fine: cleared in the same step
    }
    co_return {};
  }

  TCFuture<void> CTrustManager::f_AddListen(CAddress _Address)
  {
    auto &Internal = *mp_pInternal;
    Internal.m_Listen[_Address];
    auto Result = co_await fp_Save(_Address).f_Wrap(); // f_SetPrimaryListen can run here
    if (!Result)
      Internal.m_Listen.f_Remove(_Address); // warning: m_pPrimaryListen isn't cleared
    co_return {};
  }

  TCFuture<void> CTrustManager::f_SetPrimaryListen(CAddress _Address)
  {
    auto &Internal = *mp_pInternal;
    co_await Internal.f_WaitForInit();
    Internal.m_pPrimaryListen = Internal.m_Listen.f_FindEqual(_Address); // fine: looked up in the same step
    co_return {};
  }

**R7. DMibActorEntriesOf.** ``DMibActorEntriesOf(Member)`` says that a
declaration holds entries of ``Member``, a ``DMibActorEntries`` member of the
same object. It is written on a collection member that holds such entries,
like an intrusive free list of the entries a pool owns; on a pointer member;
on a pointer or reference parameter of a member function; or on a member
function's result. What is taken from it is then an entry of ``Member``, which
malterlib-coroutine-actor-reference credits as such. It is verified function by
function, against declarations, as the section on ``DMibActorEntriesOf(Member)``
and ``DMibStaticStorage`` above says for both annotations. This rule adds what
is particular to entries.

.. example-skip a fragment; the example-check block after it is its compilable form

.. code-block:: c++

  struct CPostgresDatabaseBackend : CActor
  {
    auto fp_MakeReleaseSubscription(DMibActorEntriesOf(mp_ConnectionPool) CPostgresConnectionPoolEntry *_pEntry);
    DMibActorEntries() TCLinkedList<CPostgresConnectionPoolEntry> mp_ConnectionPool;
    DMibActorEntriesOf(mp_ConnectionPool) DMibListLinkDS_List(CPostgresConnectionPoolEntry, m_FreeLink) mp_FreeConnectionPoolEntries;
  };

  // In fp_CheckoutConnection:
  pEntry = mp_FreeConnectionPoolEntries.f_Pop(); // fine: a collection annotated with the same member
  pEntry = &mp_ConnectionPool.f_InsertLast(); // fine: an entry of mp_ConnectionPool
  mp_FreeConnectionPoolEntries.f_InsertLast(pEntry); // fine: a proven entry

.. example-check (the compilable form of the fragment above)

  namespace NDocPool
  {
    template <typename t_CValue>
    struct TCLinkedList
    {
      t_CValue &f_InsertLast();
      t_CValue *f_GetFirst();
      void f_Clear();
    };
    template <typename t_CValue>
    struct DMibIntrusiveCollection TCIntrusiveList
    {
      using value_type = t_CValue;
      t_CValue *f_Pop();
      void f_InsertLast(t_CValue *_pValue);
    };
  }
  struct CPostgresConnectionPoolEntry
  {
  };
  struct CPostgresDatabaseBackend : CActor
  {
    DMibActorEntries() NDocPool::TCLinkedList<CPostgresConnectionPoolEntry> mp_ConnectionPool;
    DMibActorEntriesOf(mp_ConnectionPool) NDocPool::TCIntrusiveList<CPostgresConnectionPoolEntry> mp_FreeConnectionPoolEntries;
    void fp_CheckoutConnection(bool _bNew)
    {
      CPostgresConnectionPoolEntry *pEntry = nullptr;
      pEntry = mp_FreeConnectionPoolEntries.f_Pop(); // fine: a collection annotated with the same member
      if (_bNew)
        pEntry = &mp_ConnectionPool.f_InsertLast(); // fine: an entry of mp_ConnectionPool
      mp_FreeConnectionPoolEntries.f_InsertLast(pEntry); // fine: a proven entry
    }
  };

Linking an entry into an intrusive collection, a call of a function of a class
declared ``DMibIntrusiveCollection`` (or of a base of it) on such a collection,
is an addition to that collection, not a change of the collection that owns the
entry: what its code does to the bytes of what it is given, finding their links
by their offset, only links them (the class's promise).

R7.1. Where. On members, and on parameters and results of member functions.
These are misuses, reported at the declaration and credited nowhere:

- on a local;
- on a function result of a collection's shape: collections are annotated as
  members only;
- on the result of a coroutine;
- when ``Member`` isn't declared ``DMibActorEntries``;
- a data member of a pointer form, a pointer, a reference or a collection of
  pointers, of a ``Member`` whose ``DMibActorEntries`` names ``Owner``: such a
  ``Member`` loses entries in normal operation, by the calls that added them,
  which leaves the pointer dangling. Only the intrusive form, whose links
  unlink themselves (``DMibListLinkDS_*``), may hold its entries. A parameter
  or a result of a pointer form of it is accepted, for now;
- the intrusive form, a collection whose element type is ``T`` itself, when
  the collection's class isn't declared ``DMibIntrusiveCollection``, a class
  annotation that says it links the objects it is given and never copies or
  owns them;
- the pointer form on a collection that holds copies of entries in its own
  storage. That is told by structure, never by a template parameter's name: a
  template type argument of its class that is, by value at the top level, the
  element type or related to it by inheritance is a key,
  ``TCMap<CEntry, CEntry *>``, unless the class declares that what it stores is
  a pointer to it (``value_type``, ``mapped_type`` or ``element_type``); a
  comparator or an allocator that mentions the element type isn't one; its
  fields and bases may hold no entry by value. Which argument is excepted is
  decided on the template as written: only the one given for a parameter that
  its own ``value_type``, ``mapped_type`` or ``element_type`` is written as a
  pointer to;
- the pointer form on a collection whose class, bases included, has a const
  member function or operator that gives a non-const slot, ``T *&`` or ``T **``
  of the element type. Real collections give ``T *const &`` from their const
  members.

A class that declares a ``DMibActorEntriesOf`` member must have each copy and
move constructor and copy and move assignment that it declares, every one of
each kind, deleted or user-provided: a copy's entries would be the source's
member's. An implicit one is reported at the class, a defaulted one at its
definition.

R7.2. What may be put in it. Only these, besides what the shared section
proves for both annotations (tracked locals, captures, conditionals, moves):

- null;
- an entry of ``Member`` on the destination's object path, obtained here: from
  an accessor of ``Member``, recognised by its declared result (a pointer or a
  reference to the element type, or an iterator of it) and given nothing that
  can give back what isn't an entry; its address or dereference; the loop
  variable of a range-for over ``Member`` bound to an element;
- a ``T *`` obtained the same way from a collection on that path annotated with
  the same member, ``mp_Free.f_Pop()``, a slot loaded at once;
- the loaded value of a declaration annotated alike: a member on that path, or
  a parameter of a member function whose ``this`` is that path; and the result
  of a call of a function annotated alike, called on that path.

What ``Member`` itself gives is an entry only when it is an element: by an
accessor, by dereferencing its iterator, or as a range-for element. A pointer
value that it stores and hands out, a ``T *&`` slot or a ``T *`` element by
value, isn't. From a collection of ``T *`` annotated with the member, only a
stored ``T *`` is an entry. Any other pointer or reference to ``T`` that it
gives is a lookup. A C-variadic accessor gives nothing. Never an entry: what a
callee declared ``DMibReturnsPart`` gives.

A key given to an accessor must be plain data that can't give an element back.
Of a listed container whose element is its key (its ``KeyTypeAliases`` alias,
or a template parameter named as a key), a key of that type is compared, not
given back: ``m_Set.f_FindEqual(Key)`` gives the set's own entry. A lookup whose
key parameter is declared ``DMibNotGivenBack`` is credited where it is called:
a key that holds or points to an element doesn't make what the lookup gives
unproven. ``DMibNotGivenBack`` on a parameter says that the function never gives
back what it is given there, a part of it, or what is reached through it, and
stores none of those where they can be read after the call: a member, a global,
the heap, an out parameter, a parameter declared ``DMibKeepsArgument``. It is
verified in the annotated function's own body, at each return and each such
store, and reported there. A callee given only a view to const that isn't
declared to keep it is trusted.

.. example-headers malterlib-actor-phase.h malterlib-concurrency-void.h malterlib-not-given-back.h

.. example-before
   struct CEntry
   {
   };

.. code-block:: c++

  struct CHint { CEntry *m_pEntry = nullptr; };
  CEntry *f_FindHinted(DMibNotGivenBack CHint const &_Hint)
  {
    return _Hint.m_pEntry; // reported: what it returns is reached through _Hint
  }
  template <typename tf_CKey>
  CEntry *f_FindEqual(DMibNotGivenBack tf_CKey &&_Key); // fine where its body only compares _Key

R7.3. Where it is asked: an assignment or initialization of an annotated
declaration on an object path; member and default member initializers;
aggregate initialization of a struct with an annotated member (a new object,
on no path: only null); an argument given to an annotated parameter of a
member function called on a path, default arguments and actor calls included;
a ``return`` of a function annotated on its result. A path that a function
declared ``DMibActorEntriesOf(Member)`` stands for goes through ``Member``.

For an annotated collection, at every argument given to one of its non-const
member functions, an insertion and a removal alike:

- a pointer or a reference to the element type must be a proven entry. So must
  an argument by reference or pointer whose own type is related to the element
  type by inheritance either way, ``CPlainBase &rLocal = Local``, whatever the
  parameter's type: it may be an element, never a key;
- anything else that can carry entries (the collection's own type, another
  collection, an iterator, a view, a record or a pointer that can refer to
  elements) must be a collection on the same path annotated with the same
  member. ``f_InsertAfter(_OtherList, _pAnchor)`` and ``f_Swap(_Foreign)`` are
  reported;
- a value that can't refer is fine.

A whole copy, move or assignment of it is accepted only from a collection on
the same path annotated with the same member; from a construction given nothing
written, however it is written (``{}``, ``T{}``, ``T()``, an aggregate with a
base) and using no defaulted argument, which is empty; or from one given
arguments that are each a proven entry. Anything else, a number, a callable, a
foreign pointer, a defaulted argument used, is reported. "Empty" is only of a
construction of the annotated collection's own type.

R7.4. Its member functions. A non-const member function of an annotated
collection must be:

- an insertion: a parameter declared a pointer or reference to the element type
  itself, or a reference to such a pointer, given an argument, each verified.
  An argument related to the element type by inheritance given to a parameter
  of another type, a base, must be a proven entry but makes no insertion,
  ``f_AddCopyOf(CPlainBase const &)``;
- a removal, of ``RemovingMethods``;
- or an accessor, with a declared, callable const twin.

Any other, like ``f_Emplace(1)``, could make entries of its own and is reported
at the call. It may give back nothing, a number, a ``T *``, a pointer or
reference to ``T``, or a reference to a slot that is loaded at once or assigned
what is proven. Anything else it gives back, a view, a proxy, a pointer to a
slot, an iterator outside a range-for whose loop variable is by value, is
reported at the call, and so is an argument of the element type by value. A
non-const reference or pointer to the collection's own type that it gives back
(``operator=``, a compound assignment, a fluent member function) gives the
collection back, judged as a use of it there. A const member function is a
read, also of a class with ``mutable`` members. A range-for over an annotated
collection is accepted only when its loop variable holds by value the stored
``T *``, or ``T`` of the intrusive form, not a proxy.

R7.5. The credits. The entry credits, a lookup's result, an iterator or handle
of ``Member``, a range-for element, and a lookup kept in a local that a closure
given to a ``DMibRunsGivenFunctionInPlace`` parameter uses, have no condition
on what is called between the lookup and the store. Every removal outside
``Member``'s phases is reported by R1 where it is made, in whatever translation
unit.

The in-place credit, a declared owner's iterator or handle, and a range-for
element require two more things of the function, with its in-place closures:

- it is not one where R1 accepts a removal from ``Member``: a function of its
  phases, a constructor or destructor of its class, a function that removes
  from it by its own fresh key;
- it gives no non-const view where the receiving declaration doesn't keep
  ``Member``'s annotation: the actor or a holder of ``Member`` on its path
  keeps it in its type, so given to code the checks verify (with its body
  here or elsewhere) its removals are reported where they are written; given
  to code no check verifies (a callee declared in a system header, with a
  body or not, or a call through a pointer to a function) it doesn't.
  ``Member`` itself, or a part of it, keeps it only as the object of its own
  class's member function (the lists decide those) or given to a parameter
  declared ``DMibActorEntries``.

The phases only begin. A phase that could end, like an ``Init`` that ends when
construction completes, would need its own rule first, and the pointer forms of
``DMibActorEntriesOf`` of a collection that loses entries in it would be a
misuse.

4. The lists
~~~~~~~~~~~~

The rule never reads the body of a listed container's function to decide what
it does to the container, with one exception: a body that calls a removing
function on its own object removes. What a listed container's own code, and
an owner's of ``OwnerTypes`` (their member functions, also static ones, and
the closures written in them), does to its own object is never walked: the
lists and the owner facts decide what its calls give, store and convert, and
the rule doesn't judge it there. What the user's code gives it is
judged at the user's call. Anything else such code is given, a holder or the actor by a
non-const reference or pointer as an argument of a function that isn't
generic, is given to code like any other: followed into its body (R3.2), and
what the body does to it is judged there. So is the code of the classes
related to a listed container: a class nested in it, one that a function of it
the lists say makes an iterator or a view gives, the class an entry-giving
function gives (its node), a class any function of such a class gives, and a
base of one; each in the container's own namespace, never a class of its
template arguments (the user's elements), and never a class that declares a
collection declared ``DMibActorEntries`` or a flag declared
``DMibActorPhaseFlag`` (also by a base or in a member it holds by value) or is
an actor, whatever returns it. Whether a class is related is decided from the
containers' templates, whatever the order of the code. An iterator's or a
node's access to the entry, its key or its value gives the container's entry,
no view of the collection and no handle; an iterator's removing function is
the removal; what makes another iterator or view makes a handle; what gives
the collection itself, is virtual or is given a callable is judged as the
handle's; everything else of them reads.

Everything else is the lists' data, in the
options file (:doc:`/clang-tidy/MalterlibOptionsFile`) or in the options of
section 7. An entry with a namespace, ``NMib::NContainer::TCMap``, names only
the class of that qualified name. One without, ``TCMap``, names a class of
that name in any namespace (stated limit L1). ``Class::Name`` names every
overload, ``Class::Name/Arity`` only those with that many parameters before a
trailing pack.

4.1. What each list says, and what the rule does with it:

==================================  ============================================  ==================================================
Key                                 An entry says                                 What the rule does with it
==================================  ============================================  ==================================================
``NodeStableContainers``            ``Name[=kind[,index]]``: a container whose    T1: ``DMibActorEntries`` may be written on it.
                                    entries stay where they are; the kind         T2: the kind tells the element.
                                    (``map``, ``set``, ``list``) and index say
                                    which template argument is the element
``OwnerTypes``                      ``Type=kind``: ``shared``, ``weak``,          T1: a ``buffer`` owner may be declared
                                    ``unique``, ``buffer``, ``sharedbuffer``,     ``DMibActorEntries`` (R1.1: it moves its
                                    ``pointer``                                   elements). T8, T9: what an owner owns or
                                                                                  refers to, by kind. R3.1: replacing it.
``RemovingMethods``                 a member function that removes entries;       R1.1: a removal. R7.4: a removal.
                                    ``*`` matches any end
``IteratorMethods``                 a member function that gives an iterator      T5: a handle. R1.2: its removing functions
                                                                                  remove.
``FreshKeyFunctions``               a function that makes a key no entry has      R5 (1). Given the collection: a read.
``EntryGivingMethods``              ``Class::Name[=key]``: a lookup whose         T2: its result is an entry, not a view;
                                    result is an entry; ``key`` when it is the    of ``key``, through a non-const pointer
                                    entry's key                                   or reference a view of the representation.
``EntryAddingMethods``              ``Class::Name=kind[,index]``: an adding       R5 (2): "added with" the key at ``index``.
                                    function; ``entry`` when it gives the         T2: of ``entry``, its result is an entry.
                                    entry; ``index`` is the key's parameter       A const member function never adds.
``EntryUnlinkingMethods``           ``Class::Name=Index,kind``: unlinks the       R1.3: a removal from the entry's
                                    entry given at ``Index`` from whatever        collection.
                                    list holds it
``OwnerAccessMethods``              ``Class::Name``: gives the owned object       T9, R5 (6): without a body, the owned
                                                                                  object. Any other bodiless function of an
                                                                                  owner gives what can't be told.
``ConstructionFunctions``           ``Name=kind[,skip]``: constructs a class      R3.1: placement functions' other
                                    with the arguments                            arguments. R4: generic only where a
                                                                                  constructor of the class is.
``MoveFunctions``,                  functions that give back what they are        R2 H1: followed, not a hand-out by
``ForwardFunctions``                given; matched as written                     themselves (but see H1 on the collection).
``ExchangeFunctions``,              functions that exchange or swap               R1.4, R3.1: a replacement.
``SwapFunctions``
``ElementTypeAliases``,             the aliases a collection names its element    T2, R7.2: the element; a key that can't give
``KeyTypeAliases``                  and key by                                    an element back.
``StandardAlgorithms`` TODO(name)   standard algorithms, by effect                R1, H9: a non-modifying one only reads.
``ReadingMethods`` TODO(name)       functions of a listed container that only     R1: a read, given an lvalue.
                                    read their object
==================================  ============================================  ==================================================

.. TODO(name): ``StandardAlgorithms`` and ``ReadingMethods`` are placeholders;
   the names of the two keys are the owner's.

4.2. A call on the collection. What a call on (or only naming) a function of
the collection does is decided by the lists and the callee's declaration
alone. The first row that applies decides:

========================  =============================================  ==================================================  ===================
Effect                    Decided by                                     Examples (Malterlib's containers)                   The rule
========================  =============================================  ==================================================  ===================
Consumes                  the explicit object parameter of rvalue-       ``fg_Move(mp_Map).f_Xor(Other)``,                   R1.1: a removal
                          reference type, or a ``&&`` qualifier, given   ``static_cast<CMap &&>(mp_Set).f_Difference(O)``,
                          an rvalue                                      ``fg_Move(mp_Set).f_GetIteratorDestructive()``
ConstObject               a const object                                 ``f_GetLen()``, ``f_FindEqual(Key) const``,         a read
                                                                         ``operator&(this CSet const &, ...)``
MovesElements             a buffer owner of OwnerTypes not of            ``TCVector::f_Insert``, ``f_SetLen``, ``+=``,       R1.1: a removal
                          NodeStableContainers: a non-const function     ``f_Remove(Index)``
                          but element access and iteration
Removes                   an operator that isn't a lookup, addition or   ``mp_Map = {}``, ``mp_Map -= Other``,               R1.1: a removal
                          value operator; the destructor; a function     ``mp_Map.~TCMap()``, ``f_Remove(Key)``,
                          RemovingMethods names or whose body calls one  ``f_Clear()``, ``TCLinkedList::f_Pop*``
                          on its object (given its key)
Lookup                    ``operator[]``, ``operator()``                 ``mp_Map[Key]``, ``mp_Map(Key)``                    a read; may add
Adds                      ``+=``, ``|=``                                 ``mp_Map += Other``                                 nothing
MakesValue                a binary value operator                        ``mp_Map - Other``, ``mp_Set == Other``             a read
MakesIterator             IteratorMethods                                ``f_GetIterator()``, ``begin()``                    a handle, followed
IsCollection              a result that is a non-const reference or      a function returning ``TCMap &``                    the collection,
                          pointer to the collection's class                                                                  followed
MakesView                 a result of a class that holds a non-const     ``f_Entries() &``, ``f_Keys() &``                   a handle, followed
                          reference or pointer to the collection's
                          class
GivesUnfollowed           a result that is a pointer to a view, or a     a function returning ``CEntries *`` or a            H7: given away
                          non-const reference or pointer to a part it    reference to a member it holds by value
                          holds by value; an undeduced result
Virtual                   virtual and not final                          (none of Malterlib's containers)                    H7: given away
GivenCallable             an argument that is a callable                 ``f_ForEach(Lambda)``                               H7: given away
NotListed                 called on what a pointer or reference data     ``mp_Coll.m_pFirst->f_Clear()``                     R1.5: given away
                          member of the collection refers to that
                          isn't the collection
ElementAccess             of a buffer owner, an element access name      ``TCVector::f_GetFirst``, ``f_GetArray``            gives an entry
Harmless                  anything else: the lists' trust                ``f_FindEqual(Key)``, ``f_Insert(...)`` of a        nothing
                                                                         ``TCMap``
========================  =============================================  ==================================================  ===================

Whether the result of a Lookup, ConstObject or Harmless function is an entry is
list data too: of ``EntryGivingMethods``, of ``EntryAddingMethods`` of the kind
``entry``, of ``IteratorMethods``, or a buffer owner's element access (its
names and ``operator[]`` / ``operator()``). Otherwise a reference or pointer
that it gives is a view of the representation (T4).

Only made, not called, a handle or the collection that a function would give
is given away: a pointer to the function formed.

A buffer owner's element access and iteration, which don't move its elements:
``operator[]``, ``operator()``, a value operator, the names of
``IteratorMethods``, and the built-in names ``f_GetFirst``, ``f_GetLast``,
``f_GetArray``, ``front``, ``back``, ``data`` and ``at``.

4.3. A call on a handle. A view's member function
(``mp_Map.f_Entries().f_GetIterator()``) is decided by MovesElements first,
then by the rows of 4.2 from Removes on, of a named function (a removing name,
or a body that calls one on its object). A view's destructor is Harmless. An
iterator's member function (``It.f_Remove()``) is a removal by a removing name,
another handle when it gives its own class by value, and Harmless otherwise.

4.4. A function given the collection as an argument:

- a function of ``EntryUnlinkingMethods`` given an entry: R1.3;
- a function of ``FreshKeyFunctions``: a read;
- a free ``begin(Container)``: a handle;
- a listed container's constructor or assignment given it as an lvalue for an
  lvalue reference, ``auto Copy = mp_Map``: a copy;
- a known function by a non-const reference: H1, a change where it is given;
- code that isn't known: H6, given away.

The lists decide only what a listed container's function does to the
container: its object, and a listed container that it is given. Anything else
it is given, a holder, is given to code like any other: to a member template
generic in it, a change at the call, ``mp_Pool.f_ResetOther(mp_State)`` (R4).

5. Stated limits
~~~~~~~~~~~~~~~~

What the rule doesn't report, and what to do instead. Each is also said at its
rule.

**L1. The lists' trust.** A function of a listed container that removes by a
name that ``RemovingMethods`` doesn't give isn't seen. A buffer owner's
function on the element access list that moves its elements isn't seen. An
unqualified entry, ``TCMap``, matches a user's ``NMine::TCMap`` too, which is
then trusted as the framework's. The same holds for an unqualified entry of
``MoveFunctions`` or ``ForwardFunctions``.

.. example-skip a fragment; the example-check block after it is its compilable form

.. code-block:: c++

  namespace NMine { template <typename K, typename V> struct TCMap { void f_Wipe(); }; }
  mp_Mine.f_Wipe(); // not reported: f_Wipe isn't a removing name

.. example-check (the compilable form of the fragment above)

  namespace NMine { template <typename K, typename V> struct TCMap { void f_Wipe(); }; }
  struct CMineEntry
  {
  };
  struct CApp : CDistributedAppActor
  {
    DMibActorEntries(Destroy) NMine::TCMap<CStr, CMineEntry> mp_Mine;
    void f_Wipe()
    {
      mp_Mine.f_Wipe(); // not reported: f_Wipe isn't a removing name
    }
  };

Instead: qualify the entries of the lists, and list each removing function.

**L2. A body that the checks never compile.** A holder given by a non-const
reference to a function that isn't generic and has no body in the unit is
judged in the unit that has its body (R3.2). When no unit compiled with the
checks has it, a removal there isn't seen. This is so for a body in a system
header and for a library compiled without the checks. The entry credits of R7.5
are given across such a removal.

.. example-skip a fragment; the example-check block after it is its compilable form

.. code-block:: c++

  void fg_ResetState(CState &_State); // its body: _State.m_Items.f_Clear();
  fg_ResetState(mp_State); // not reported here; reported where the body is compiled with the checks

.. example-check (the compilable form of the fragment above)

  struct CEntry
  {
  };
  struct CDocState
  {
    DMibActorEntries(Destroy) TCMap<CStr, CEntry> m_Items;
  };
  void fg_ResetState(CDocState &_State); // its body: _State.m_Items.f_Clear();
  struct CApp : CDistributedAppActor
  {
    CDocState mp_State;
    void f_Reset()
    {
      fg_ResetState(mp_State); // not reported here; reported where the body is compiled with the checks
    }
  };

Instead: compile the callee's unit with the checks, or give the holder by
reference to const where the callee only reads.

**L3. A generic lambda given to a template without a body.** Its call
operator is never instantiated in the unit, so its body isn't checked. A
generic lambda that nothing calls is never instantiated either, and never runs.

Instead: give the template a body in the unit, or write the lambda's parameter
type.

**L4. Bytes.** The bytes of a pointer copied, ``memcpy(&Kept, &pSelf,
sizeof pSelf)``, are no conversion of an address and aren't followed. A write
of an object's representation in another way than the views and functions of
H5 and R3.1 isn't followed. A conversion to a pointer to const only reads, so
the copy of the bytes that it makes, as ``memcpy``'s source, is outside this
rule.

Instead: copy the object, not its bytes.

**L5. An inner collection of a nested annotated collection.**
``mp_Nested["a"].f_Clear()`` is a use of a value of an entry, not a view of the
outer collection: its type can't refer to the outer class. It isn't followed,
and nothing credits an entry of the inner collection.

Instead: annotate the outer collection only, or hold the inner collections in
a holder that is annotated itself.

**L6. Generic code given a whole actor.** What generic code does to the whole
actor, ending, destroying or deleting it, is judged on neither side. That is
the framework's own lifetime of an actor, its deletion through the reference
count. A use of one of its annotated members in the generic body is judged
there (R4).

**L7. A pointer to an entry or its value** is not a view of the collection,
whatever is done with it (an entry's key that a function of the kind ``key``
gives is one, T2). Only the collection's own functions and
the lists can remove.

**L8. DMibActorEntryCleared.** The constructor and destructor of the member's
class, acting on their object, aren't checked: a pointer that the constructor
sets and a removal after it in the same constructor leave it dangling unseen.
These are reported though they are correct: a test kept in a local and checked
after the removal; a test after the removal; a removal by key after a test of
what the key finds; a clearing done by a function that the removing body calls;
an iterator's ``f_Remove()``; a removal through a local reference or pointer
alias of the holder whose clearing names the holder another way; a store from
an iterator or a range-for element.

A written copy constructor or assignment that looks the entry up again through
the source's pointer, ``m_pCur(_Other.m_pCur ?
m_Items.f_FindEqual(_Other.m_pCur->m_Key) : nullptr)``, is reported as a store
of what may not be an entry looked up in its step. Instead, copy the key into a
local first (``auto Key = _Other.m_pCur ? _Other.m_pCur->m_Key : ...;``, then
look it up), which is accepted.

**L9. DMibActorEntriesOf.**

- Linking an object into an intrusive collection through a link member
  directly, ``Other.m_Link.f_LinkAfter(&pEntry->m_Link)``, without naming the
  collection, isn't followed. Neither is an entry carrying its links when it is
  moved by its own move constructor.
- A member function of the annotated collection that destroys its entries
  isn't a removal from ``Member``.
- A collection made by its default constructor is taken to be empty.
- A flow into an annotated declaration through the body of a function in a
  system header, ``std::make_unique<CHolder>(&Local)``, ``emplace``,
  ``construct_at``, isn't verified. Malterlib's own helpers aren't system
  headers and are verified as instantiations.

**L10. EntryUnlinkingMethods by type.** Where the collection an unlinked entry
is obtained from can't be told, another list's unlinking function is taken as a
removal from every member of the receiving list's class, also when the entry is
in fact of a list that isn't annotated, but the receiving list itself when it
is a member of the own object (an entry unlinked into the same list is moved
within it). The receiving list's own removing function removes from that list
only. This reports more, never less.

Instead: unlink an entry that is obtained in the same expression, or through
unchanged locals.

**L11. A function wrapper.** A call through ``std::function`` or
``TCFunction`` is an indirect call: what the closure it holds returns isn't
followed. The closure is judged where it is given to the wrapper.

**L12. A by-reference capture after its maker's frame.** What a by-reference
capture refers to after the frame of the function that made the closure ends
isn't followed. A use of it then dangles, which is
malterlib-coroutine-reference-capture's domain.

**L13. A key used again after its entry is gone.** The Owner credit (R5) does
not look at whether the entry the key named was already removed, by the call's
own cleanup or directly: a key used again after its entry is gone is not
reported. The cleanup that removes "if it is still there" beside the call's own
removal, as in R5's example, is the idiom this allows.


These are allowed by the rules, not limits: a holder reached through a loaded
pointer, the actor, the object a member function was called on, and what the
object of a virtual call reaches through pointers, are no holders handed out
(R3.2). A pointer of the ``pointer`` kind owns nothing (T8). A local copy of an
owner, ended, leaves what it refers to with its source (R3.1).

6. When a function isn't analysed
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Where the rule can't analyse a function, it says so, at the function: "'f' is
not analysed by the malterlib checks because it uses <reason>; nothing in it is
verified or credited (DMibActorEntries)". The parenthesis lists the annotations
whose rules the function isn't analysed for, "(DMibActorEntriesOf,
DMibActorEntries)" where it is so for several. No credit is given in it. The
reasons that a programmer can meet:

**F1. Work.** "code whose solve exceeds the phase rule's work budget (the
option PhaseWorkBudget)". Instead: split the function, or raise the option.

**F2. Places.** "code whose solve exceeds the phase rule's place budget (the
option PhasePlaceBudget)". Instead: split the function, or raise the option.

**F3. A callee.** "a call of a function whose summary exceeds the phase rule's
budget (the options PhaseWorkBudget and PhasePlaceBudget)". Instead: split the
callee, or raise the options.

**F4. A long chain of pointers.** "a chain of pointers longer than the solver
follows into an object holding a collection the phase rule follows". Instead:
reach the holder through a local pointer, or through fewer pointers.

**F5. A view kept in an unnamed place.** "an object made or set by code that
keeps a view of a collection the phase rule follows in a form the solver
doesn't name (a union, a virtual or repeated base, an anonymous member)": an
object into which a constructor or a member function with a body in the unit
stores a view of the collection, of a class whose places don't each have one
name. Instead: give the place a name, a named member of a named class. "an
object made or set by code that keeps a view of a collection the phase rule
follows in an object too large for the solver's cells": a local object of a
class too large to name (more members, at any depth, than the solver names,
or nested deeper than it follows) into which such a constructor or
assignment, or the function itself, stores one. Instead: keep the view in a
smaller object.

**F6. A construct no check analyses.** "the address of a label" (a computed
``goto``) and "a variably modified type" (a variable-length array). Instead:
write the function without it. "a jump out of an @finally block" (a
``return``, ``co_return``, a ``break`` or ``continue`` of a statement around
the block, a ``goto`` to a label outside it). Instead: restructure it, with
no ``return``, ``break``, ``continue`` or ``goto`` out of the ``@finally``
block (set a flag in it and act on the flag after the ``@try``). "an
Objective-C property or subscript expression": such an expression as written,
outside the form clang gives it of message sends (every property and
subscript access in a function's code has that form, which is analysed: this
refusal is of code clang doesn't give so). Instead: write the message send.

The checks' other general refusals are documented with the checks. The other
rules of the checks analyse such a function as they do without this rule.

7. Options
~~~~~~~~~~

.. option:: RemovingMethods

   Semicolon-separated list of member functions that remove entries. A
   trailing `*` matches any end. Built in are those of the standard library, `erase;clear;pop_back;pop_front;swap;extract;resize;erase_after;remove;remove_if;unique;assign;splice;splice_after`, and the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds Malterlib's, like `f_Remove*` and `f_Clear*`.

.. option:: IteratorMethods

   Semicolon-separated list of member functions that give an iterator, whose
   removing member functions remove entries. Built in are `begin;end;rbegin;rend`, and the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds `f_GetIterator*`.

.. option:: FreshKeyFunctions

   Semicolon-separated list of functions that make a key that no other entry
   of a collection has. None are built in; the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds `fg_RandomID` and `fg_FastRandomID`.

.. option:: PhaseWorkBudget

   The work the rule may do for one function, or for the summary of one
   function it calls, its verification included, counted the same on every
   platform. Past it, the function isn't analysed for the rule, and the check
   says so (F1, F3). Default `250000000`, about ten times the most any
   function of Malterlib needs; `0` means no budget.

.. option:: PhasePlaceBudget

   The places, the objects, members and elements that the analysis names, that
   the rule may make for one function, as `PhaseWorkBudget` (F2, F3). Default
   `300000`, about twenty times the most any function of Malterlib makes; `0`
   means no budget.

.. option:: KeptConstParameters

   Whether parameters by reference or pointer to const are trusted by their
   declaration and checked in the callee. On: a local given to one is lent
   for the call by the callee's declaration alone (with a body or not), and
   in each function's own body what such a parameter not declared
   ``DMibKeepsArgument`` designates, stored where it can be read after the
   call (a member, a global, a capture of a closure that leaves), returned by
   reference or pointer, or given to a parameter declared
   ``DMibKeepsArgument``, is reported there. Off (the default): a local is
   lent only when no function the call can run has a body in the translation
   unit, and nothing is checked in the callee.

   A boolean, like clang-tidy's (``true``, ``False``, ``1``...; another value
   is a configuration error, and the option stays off), set in the check
   options or in the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`),
   as ``KeptConstParameters`` or ``malterlib-actor-phase.KeptConstParameters``:
   a value of the check options takes the place of the one of the file.

.. option:: DebugPhaseRows

   A debug option of the rule's analysis, the phase rows, which follow every
   place the collection is reached through.

   - `on`, the default: the rows report.
   - `dump`, for the checks' tests: as `on`, the lowering printed.
   - `reasons`, for the checks' tests: as `on`.
   - `ungated`, for the checks' tests: every gate in front of the rows open
     (slow): the rule runs in every translation unit, and the rows look at
     every function with a body. Its reports, and every other rule's, must be
     those of `on`.

   Its values are a closed set: the values `off`, `union` and `both` are
   reported as removed, any other value (also `on` in another case, `Off`)
   as none of `on`, `dump`, `reasons` and `ungated`, each as a configuration error
   naming the value and the option, and the check runs as with `on`. It is
   read from the check options only: set in the Malterlib options file it is
   an option no check reads there, reported as such. A misspelled option name
   under the check's prefix in the check options isn't reported, as of every
   Malterlib check (clang-tidy's ``--verify-config`` reports it).

   `dump` and `reasons` also list why each judgement of the rows that ends
   without a report ends so, one line each:
   ``silent-reason FILE:LINE:COL REASON bBLOCK.INDEX FUNCTION``. The reason is
   a name of the rows' closed list of silent outcomes, each with the proof its
   silence needs. They also list each exit of a gate in front of the rows
   (the rule not run in the translation unit, a function the rows don't look
   at, an operation that is no sink of a phase flag's holder), one line each:
   ``gate-reason FILE:LINE:COL END-LINE REASON FUNCTION`` (of the translation
   unit ``-`` for the place and the function), the reason a name of the
   gates' closed list.

The options `Engine` and `NewEngineRules`, which chose between the
annotation rules' old and new engines, were removed with the old engine: every
rule is verified by one engine. A configuration that still sets either is
reported as a configuration error naming the option, and the check runs as it
does without it; remove the option from the configuration.

Examples checked by the documentation test
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. example-headers malterlib-actor-phase.h malterlib-concurrency-void.h

.. example-check

  struct CDownload
  {
  };
  struct CItems
  {
    DMibActorEntries(Destroy) TCMap<CStr, CDownload> m_Items;
  };
  void fg_Read(TCMap<CStr, CDownload> const *_pItems);
  struct CApp : CDistributedAppActor
  {
    DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();
    DMibActorEntries(Destroy) TCMap<CStr, CDownload> mp_Items;
    DMibActorEntries(Destroy, Owner) TCMap<CStr, CDownload> mp_Owned;
    TCSharedPointer<CItems> mp_pState;
    CItems mp_ByValue;
    TCFunction<void ()> mp_fLater;

    void f_Remove() // warning: not in a function of Destroy
    {
      mp_Items.f_Clear();
    }
    DMibActorPhase(Destroy) TCFuture<void> fp_Clear() // fine: in Destroy
    {
      mp_Items.f_Clear();
      mp_ByValue.m_Items.f_Clear();
      co_return {};
    }
    CApp() // fine: the constructor of its class
    {
      mp_Items.f_Clear();
    }
    ~CApp() // fine: a lambda held in a local that is only called there
    {
      auto fClear = [this] { mp_Items.f_Clear(); };
      fClear();
    }
    void f_Later() // warning: a lambda that is kept can run later
    {
      mp_fLater = [this] { mp_Items.f_Clear(); };
    }
    void f_ClearFlag() // warning: a flag is only ever set to true
    {
      mp_State.m_bStoppingApp = false;
    }
    void f_SetFlag(bool _bOther) // fine: set, or or-ed
    {
      mp_State.m_bStoppingApp = true;
      mp_State.m_bStoppingApp |= _bOther;
      mp_State.m_bStoppingApp = mp_State.m_bStoppingApp || _bOther;
    }
    TCFuture<void> f_OrSuspended() // warning: or-ed with what suspends
    {
      mp_State.m_bStoppingApp = mp_State.m_bStoppingApp || co_await TCFuture<bool>();
      co_return {};
    }
    void f_Phase() // warning: a function of the phases used outside of them
    {
      (void)fp_DestroyAll();
    }
    void f_PhaseLater() // warning: a pointer to a member function of the phases
    {
      auto pMember = &CApp::fp_DestroyAll;
      (void)pMember;
    }
    void f_Read() // fine: given as a pointer to const
    {
      fg_Read(&mp_Items);
    }
    void f_NotRun() // fine: what doesn't run, or isn't evaluated
    {
      TCMap<CStr, CDownload> Local;
      (false ? mp_Items : Local).f_Clear();
      if (false)
        mp_Items.f_Clear();
      while (false)
        mp_Items.f_Clear();
      (void)noexcept(mp_Items.f_Clear());
    }
    void f_SomePaths(bool _bActor) // warning: a pointer assigned the collection on some paths
    {
      TCMap<CStr, CDownload> Local;
      TCMap<CStr, CDownload> *pItems = &Local;
      if (_bActor)
        pItems = &mp_Items;
      pItems->f_Clear();
    }
    void f_Elsewhere() // fine: a pointer pointed elsewhere on every path
    {
      TCMap<CStr, CDownload> Local;
      TCMap<CStr, CDownload> *pItems = &mp_Items;
      pItems = &Local;
      pItems->f_Clear();
    }
    void f_Replace() // warning: replacing an owner destroys what it owns
    {
      mp_pState = nullptr;
    }
    void f_Assign() // warning: assigning an object that holds the collection
    {
      mp_ByValue = CItems();
    }
    void f_Copy() // fine: a local copy has collections of its own
    {
      auto Copy = mp_ByValue;
      Copy.m_Items.f_Clear();
    }
    void f_Fresh() // fine: the entry this call added, by its fresh key
    {
      auto ID = fg_RandomID(mp_Owned);
      mp_Owned[ID];
      mp_Owned.f_Remove(ID);
    }
    void f_NotFresh(CStr const &_ID) // warning: a key the call didn't make
    {
      mp_Owned.f_Remove(_ID);
    }
    void f_InArray() // warning: an element of an array holds the pointer
    {
      auto *pItems = &mp_Items;
      decltype(pItems) Aliases[] = {pItems};
      Aliases[0]->f_Clear();
    }
    void f_InArrayRead() // fine: the element is only read
    {
      auto *pItems = &mp_Items;
      decltype(pItems) Aliases[] = {pItems};
      (void)Aliases[0];
    }
  };
