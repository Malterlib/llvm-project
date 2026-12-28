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
  function gives back of it, ``fg_Const(m_bDestroyed)``, and what a getter
  gives whose const is cast away, ``const_cast<bool &>(f_IsDestroyed())``: by
  the declaration, ``DMibReturnsPart(m_bDestroyed)``, or where the function
  isn't declared so by its body, where that can be seen; what is declared
  ``DMibReturnsPart()``, a part that isn't named, can be any flag in the object,
  or in what the function is given, whatever the type of the result is; naming
  the member, ``DMibReturnsPart(m_bOther)``, tells that it is none, and so does a
  member named of what it gives, ``const_cast<CState &>(f_Get()).m_nOther = 3``.
  Not followed: a member written in a flag of a class, by its name too,
  ``m_Flag.m_bValue = false``; a flag reached by a member of another class or of a
  union laid over it, by a reference member bound to it, past the end of an
  array beside it, or by the address of another member that is cast or stepped to
  it), and no pointer to
  it as a non-const member, like ``&CApp::m_bDestroyed``, is taken: by
  assignment of what is true, also a constant, ``bFlag = c_bYes``, by or-ing,
  ``bFlag |= bOther``, also in the value, ``bFlag = bFlag || bOther`` or
  ``bFlag = bOther || true`` (not when what is or-ed after the flag suspends,
  ``bFlag = bFlag || co_await fg_Work()``, which assigns what the flag was
  before it was set while suspended, nor when it calls a function, ``bFlag =
  bFlag || f_Begin()``, which can set the flag before it is assigned what it
  was: no declaration says that one doesn't; a closure that is called where
  it is written is judged by its body; ``bFlag |= f_Begin()``, ``if
  (f_Begin()) bFlag = true;`` and a call before the assignment are fine), or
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
  made with the holder's class whose layout can hold one, it may be one),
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
a pointer to it can't be verified. A cast that only selects an overload of the
member function named in an actor call, ``Actor(static_cast<TCFuture<void>
(C::*)(char const *)>(&C::f), ...)``, is looked through: the selected overload
is the member function called. An argument that is a recognised move of what
is proven is proven. Such a bound call holds REFERENCES to its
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
a member of a temporary, nor a local's current value; ``f_BindByValue<&C::f>`` copies them at the bind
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
  lambda that leaves the body. At a use of such a local, the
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
  A closure in place, also a named, a generic or an awaited coroutine one,
  is no boundary: its body is analysed as part of the body it is written in,
  its captures, its parameters and its result with the values they have
  there. The instantiated call operator of a generic
  lambda that leaves is verified as a body of its own, also for what it does to a holder of a collection declared ``DMibActorEntries`` (section 5 of "Collections declared DMibActorEntries" below). An Objective-C block is a closure
  that leaves, never called in place: its body is verified as part of the
  function, a return in it is the block's, and what it captures is judged
  like a capture by a lambda that leaves, by copy, or by reference for a
  ``__block`` variable, which is then untracked. A reference that extends a
  temporary's lifetime is a local of the temporary's type made with its
  value, in every list: what is assigned to it reaches its uses, and its
  address or a non-const reference to it untracks it.
- ``DMibKeepsGivenFunction``, ``DMibReturnsThreadLocal`` and
  ``DMibReturnsGivenThreadLocal`` on a lambda or a lambda's parameter, and
  ``DMibReturnsPart`` on a lambda's call operator (its object is the closure,
  which no caller gives), are a misuse, reported at the lambda and credited
  nowhere. ``DMibReturnsPart()`` on a lambda's parameter is a declaration like
  a function's: the lambda's body is verified against it, and its callers'
  results designate the argument. Whether a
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
  declaration; but a ``DMibReturnsPart()`` parameter by value whose written
  type names a template parameter is no misuse of either kind (by value, its
  function's result) in any instantiation: the declaration is of every
  instantiation (a closure moved into the result it returns,
  ``fg_GetLambdaExpression(DMibReturnsPart() tf_CType _Type)``), and an
  instantiation of a type that carries nothing gives nothing back.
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
  of a class template are verified like any other, also for what they do to a holder of a collection declared ``DMibActorEntries`` (section 5 of "Collections declared DMibActorEntries" below). A report is made once for
  each place and message, whatever number of instantiations make it. Code
  that can't run, a branch an ``if constexpr`` discards or a constant
  condition never takes, isn't verified. Nothing is verified in a translation
  unit that doesn't compile.

A result annotation on a coroutine, a function whose body is a coroutine (it
has a ``co_await``, ``co_yield`` or ``co_return``; of a template, as its
pattern is written), is a
misuse reported at the declaration and credited nowhere: ``DMibReturnsPart``
(on the function, with or without a member, or on a parameter) and
``DMibActorEntriesOf``, like ``DMibReturnsThreadLocal`` and
``DMibReturnsGivenThreadLocal`` (:doc:`malterlib-thread-local-storage
<thread-local-storage>`). What a future gives crosses a suspension, and
possibly a thread, before the caller sees it; an awaited call gives nothing
by these annotations and no ``co_return`` is verified for them.
``DMibStaticStorage`` on a coroutine's result is the one exception. That
misuse is decided by the body alone, where it is. What is credited is decided
by the declaration alone, whether the body is seen or not: a function whose
declared result type is one the language finds a promise for (a future of
:option:`FutureTypes`, a class that declares or inherits ``promise_type``, or
one a specialization of ``std::coroutine_traits`` is declared for, partial ones
included, as Malterlib's ``TCAsyncGenerator`` and ``TCWrapped``; not a
reference to one) may be a coroutine, and nothing is credited of it that says
what its result is or what it does with an argument before it returns: the
result annotations above, ``DMibReturnsReachable``, ``DMibReturnsPartOrStatic``,
``DMibFreshStorage``,
``DMibNotGivenBack``, ``DMibAdvancesWithin``, ``DMibResultHoldsCopyOfArgument``,
``DMibRunsGivenFunctionInPlace`` and ``DMibRunsHeldFunctionsInPlace``. Each of
them on such a function is reported where it is written, by the check that
reports its misuse on a coroutine: it is wrong, or the function lacks
``DMibNotCoroutine``. Where a rule asks whether a callee's body may run after the
call returns (a view given to it), the question is the same one of the result
type.

**DMibNotCoroutine** (``[[clang::annotate("malterlib-not-coroutine")]]``; on a
function whose result type has a promise): the function is no coroutine, it only
gives a future, so that what it and its parameters are declared is credited.
Its body is held to it where the function is defined: a ``co_await``,
``co_yield`` or ``co_return`` in it is reported at the function. On a function
whose result type has no promise it says nothing, on a later declaration only
the callers that see the first don't know it, and an override of a function
declared so is declared so too; each is reported.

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
there and that is reported. Defaulted is an operation that is so where it is
first declared: one that is defaulted outside its class is judged, and
reported, in its own body, as a written one is. At each level the operation clang selects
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

- null (a null pointer constant, a value-initialized pointer): a proof of a
  pointer, never of a reference made from it (``*p`` of a ``p`` that is null);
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
- (``DMibStaticStorage`` also stands on an ARRAY of pointers, a member or a
  parameter that is an lvalue reference to one: what each element points to
  has static storage. Each element is a slot declared so: every store into
  one, each element an aggregate initialization gives and what the parameter
  is given are verified; the parameter is given an array declared so; a
  constant array of static storage, each pointer of its initializer static or
  null (``static constexpr char const *c_Names[] = {"a", "b"};``; also an arm
  of a conditional, a row of an array of them, a member of a constant object
  or of its base, by its name, a reference, a binding or a pointer to it;
  an element, and one constant pointer, are proven alike, a weak constant
  isn't); or a temporary or local array into whose elements every store that
  reaches the call is proven and which is otherwise only lent to calls, as a
  tracked pointer is (elements from index 8 up aren't told apart). The array
  itself is where it is: a pointer to an element that isn't to const is a view
  of the slot);
- (an atomic pointer, ``std::atomic<T *>`` or ``T *_Atomic``, is a pointer
  slot and may be declared as one: ``store``, an assignment and the ``__atomic``
  and ``__c11_atomic`` stores are stores into it, ``load``, a conversion and the
  builtin loads load it, an exchange is a store that gives what it held, and a
  comparing exchange is a store into it, or one of what it held into the
  expected value; a step of it is a step of a pointer)
- the loaded value of a declaration annotated alike (of
  ``DMibActorEntriesOf``: a member on that path, or a parameter of a member
  function whose ``this`` is that path), and the result of a call of a
  function annotated alike (a member function called on that path);
- a tracked local each of whose reaching values is proven (a local assigned
  inside a lambda that isn't called where it is written is untracked; what
  reaches a read in the same expression is told by the order C++17 gives the
  operands: the right side of an assignment, also a compound one, before the
  left, ``Values[fg_Read(p)] += bLocal ? (p = &Local, 1) : 2`` reads what the
  right side gave; an object, what is called and the left of ``<<``, ``>>``,
  ``[]``, ``.*``, ``->*`` and a comma before what follows; braces in order; a
  placement argument before the initializer; operands in no order, the arguments
  of a call or an atomic builtin, also an explicit object, which clang for Windows
  runs after them, a placement argument and the size of an array,
  the captures of a lambda, may each run before the other), and a
  by-copy capture or by-copy init capture of a lambda that isn't ``mutable``, of
  what was proven where the lambda is made; a read of a local captured by
  reference by a lambda that is a part of the body (kept in a local that is only
  called, given to a parameter declared ``DMibRunsGivenFunctionInPlace``, called
  where it is written with an annotated result, a coroutine lambda awaited where
  it is made) is a read of the local, proven when the local has its value where
  the lambda is made, every value stored into it is proven and no lambda that
  captures it changes it; a by-reference init capture,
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
are verified as instantiations. A changeable view of an annotated declaration
formed in a template argument, ``*fg_System<&g_pName>() = &Local``, is formed in
user code: it is reported where user code names the specialization of a
function, whose body is another function's and never read there; of a class or
a variable template only when that is written in a system header, as its
instantiation is verified otherwise. Code in an operand that isn't
evaluated (``sizeof``, ``noexcept``, ``__builtin_assume``, ``[[assume]]``) never
runs and isn't judged, a lambda written in it neither; a lambda written in a
``decltype`` is judged, since its type can be used elsewhere.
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
``DMibReturnsPart``. What ``DMibReturnsPart`` returns may be converted by a
cast that keeps the object: to a base or a derived class, adding or
removing const (this verification doesn't judge const: a removal is
reported by :doc:`cast-away-const` where it is written), or to its own bytes (a pointer to a
character type, ``std::byte`` or ``void``: of the character types the one byte
ones, ``char``, ``signed char``, ``unsigned char`` and ``char8_t``, not
``char16_t``, ``char32_t`` or ``wchar_t``); not to another type's bytes. A cursor declared
``DMibAdvancesWithin`` read through another character type and stored back with
the cast back (``(unsigned char const *)_pParse`` ... ``(char const *)pParse``)
is a value within what it held: the verification of its stores asks the same
cast.
The value a reference-to-pointer slot declared so holds (``void * const
&_pContext``) may be returned as any pointer to the same address
(``static_cast<CCtx const *>(_pContext)``): what it designates doesn't
change with the type it is read as. A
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
or a member initializer; one made in a function of a collection's phases runs in those phases (section 4 of "Collections declared DMibActorEntries" below). The object a member function is called on is a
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
or null; a result by value CONTAINS or HOLDS A VIEW OF it; of a coroutine, what its future gives; ``DMibReturnsPart(Member)`` on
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
``this->Member``; a part of one by containment: a by-value member that isn't a
reference (a ``mutable`` one too, which ends with the object as any other; not what
a pointer in it points to, nor what a function of a class that holds a pointer gives
of it: that can be another's), an element of a built-in array, ``_p[i]`` of a
pointer as ``*(_p + i)``, an entry an accessor of a declared owner gives
(recognised by its declared result, given nothing it can give back, by the
credit side's test as in B), the loop variable of a range-for over
such a part (only of a built-in or fixed array, or of a declared owner by the
``begin`` and ``end`` it selects, as above; a declared owner is the exclusive
buffer kind of OwnerTypes laid out on the heap, NodeStableContainers and
FixedArrayTypes), what a callee declared ``DMibReturnsPart`` gives given such
parts, a pointer stepped by a number; a tracked local each of whose reaching
values is one of those, also stepped by ``++``, ``--`` or ``+=``, both arms of
a conditional, the conversions above, and the object that is made in a buffer of
bytes: a pointer or reference to an array of ``unsigned char`` or ``std::byte``, to
what a pointer declared to point to those points to, or to what an owner of them owns,
converted to one to another type, not after a step by a number nor before one; no other
object is read as one of an unrelated type; a copy or a move is looked through only
of an iterator or a handle, never of an owner, a new object; the root
parameter itself, an iterator or a handle by value or by reference to const
that the body neither changes nor gives where it can be, returned as it is or
copied; of a class result by value, an object the function makes for its
result (the result object itself, or a temporary copied or moved into it)
whose constructor keeps, by its parameters declared ``DMibKeepsArgument``,
only such parts or views, what has static storage, or the parameter declared
so taken by value (unchanged in the body, copied or moved into it), at least
one; an aggregate whose members are such, beside the name of a function or a member
(what a call holds beside its object, its arguments, needs the word on those
parameters too, which are taken by reference: one by value ends with the call), where a
member that is made by a written constructor is such by what that is declared to keep, one
of the standard library by what it is given, and an aggregate with a member that has a
written copy or move constructor isn't followed through a copy; a
closure given to a parameter declared so of a function that puts it into its result,
whose captures are such, whatever an aggregate made in a capture holds too; or a copy or
move of that by-value parameter itself (a new node that
refers to ``*this``: ``return TCOp<...>(*this, _Other);`` with ``_Other``
declared so too). Several roots may be declared (parameters and the object):
each ``return`` gives a part or view of one of them, and the caller's result
designates every argument so declared.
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
a raw pointer slot while the result's referent isn't the slot type is a
misuse at the declaration, credited nowhere: what a slot points to is never a
part of it; owners are not slots (a slot of class type given back by
reference is of both readings, no misuse, round 347). A slot's iterator or
handle returned by value is no misuse, since a result by value can hold a
view of the slot itself; it is verified in the body, where a copy of the
position the slot holds, ``DMibReturnsPart(m_It) CIt f_It() const { return
m_It; }``, is no part, view or container of it and is reported.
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

What has static storage is no part of anything (a default where the object has none,
``return m_pValue ? *m_pValue : gc_Empty;``): the function is declared
``DMibReturnsPartOrStatic()``.

Reported though the word is true (known): what a function of a ``mutable`` member gives,
where its class holds a pointer or a reference (an entry of a ``mutable`` container, a
cached value of a ``mutable`` helper that refers to something else); a result made by a
constructor that keeps nothing (``return CAwaiter();``) beside others; one element after
another of objects made in a buffer of bytes (``((T *)m_Bytes)[i]``); a closure captured by
another; a class captured by value that holds a pointer.

**DMibReturnsPartOrStatic()**
(``[[clang::annotate("malterlib-returns-part-or-static")]]``; on a parameter, or on a
non-static member function for the object it is called on): what the function returns is
that argument or object, a part of it by containment, or an object with static storage.
Each ``return`` is held to it: null, a part by the rules of ``DMibReturnsPart()``, or
what has static storage: a variable that isn't a thread's, a static local, a string
literal, a member, base or element that is in one by value, what is declared
``DMibStaticStorage``, and what a function declared to give a part gives of one that
holds everything it has by value, or of one it gives itself (``m_Value.f_Get(s_Default)``).
Not an entry of a container with static storage, which ends when that changes, nor what a
pointer or a reference with static storage leads to. What a function declared
``DMibReturnsPartOrStatic()`` gives of such a source is one or the other too.
Reported although right (known): what a function declared so, or declared
``DMibReturnsPart()``, gives of an object with static storage whose class holds a pointer
that could lead to its own type (``return fg_Self(g_Node);``): what the pointer leads to
is no part, but that nothing of the class says otherwise isn't told.

For who calls it the result CAN be a part of the source, and can be an object that is
nobody's. So it is taken for a part wherever a part ends, changes or becomes invalid, and
for nothing of the source wherever being a part permits something; what is put into it is
put where it can stay. The two words side by side with ``DMibReturnsReachable()``:

.. list-table::
   :header-rows: 1
   :widths: 40 20 20 20

   * - The result, for who calls
     - ``DMibReturnsPart()``
     - ``DMibReturnsPartOrStatic()``
     - ``DMibReturnsReachable()``
   * - kept beyond the source, which ends or is a temporary (:option:`KeptConstParameters`)
     - reported
     - reported
     - reported
   * - of a thread's data: kept, or used after a suspension
     - reported
     - reported
     - only as its body tells
   * - changed, with a flag of a phase in the source
     - reported
     - reported
     - not told
   * - moved from, into an object whose assignment ends the source first
     - reported
     - reported
     - not told
   * - entries of a collection removed through it, outside of the collection's phase
     - reported
     - reported
     - reported
   * - the same in the phase, of the actor's own collection
     - permitted
     - reported
     - reported
   * - an address of a local, or of a thread's data, put into it
     - as put into the source
     - reported
     - as put into the source
   * - its const taken away (:doc:`malterlib-cast-away-const <cast-away-const>`)
     - judged by the source
     - reported
     - reported
   * - an element of an owner, given by its accessor
     - yes
     - no
     - no
   * - awaited, for a future that the function was given
     - that one
     - none
     - of the object form that one

A function that declares more than one source of its result, on itself and on
parameters, can return either: who calls it is permitted what EACH source permits, and
no more. Of several ``DMibReturnsPart()`` sources a phase has authority over the result's
entries where it has over those of each, and of a forwarded source where what is given
is the phase's own too; beside one that is declared ``DMibReturnsReachable()`` a part
permits no authority. Beside either of the two it permits neither another
``DMibReturnsPart()`` function to return the result, nor what
:doc:`malterlib-cast-away-const <cast-away-const>` credits (known: reported though right
where the forwarded argument is a part of the same object).

None of the three makes a reference to an entry invalid where the entry is removed: such a
use in one function isn't told of any part (known). With :option:`KeptConstParameters` a
result that is returned needs the caller's own declaration,
``DMibReturnsPartOrStatic()`` or ``DMibReturnsReachable()``; a ``DMibReturnsPart()``
function that returns it is reported.

On a function with one source declared so, every source declared
``DMibReturnsPart()`` is read as declared so too: each result can be none of it. The
misuses are those of ``DMibReturnsPart()``: on a variable, a member, a function called on no
object, a closure's call operator, a parameter by value that can't refer to anything, a
result that can't, a function with no body of its own, only on a later declaration, beside
``DMibNotGivenBack``, on a function that may be a coroutine, and an override declared
otherwise than what it overrides.

**DMibReturnsReachable()** (``[[clang::annotate("malterlib-returns-reachable")]]``;
on a parameter, or on a non-static member function for the object it is
called on): what the function returns is REACHABLE from what it is given,
through any members, raw pointers and references included, and is valid
while the argument is. Which to use: ``DMibReturnsPart()`` when the result
belongs to the argument; ``DMibReturnsReachable()`` when the argument only
leads to it (a lookup through a context's reference member and the parent
links of a tree it doesn't own). It is for lifetime only, never a part: in
the function each return is null, has static storage, or is reached from a
source declared so by any chain of member loads and dereferences, also
through the result of a call whose declaration says its result is a part of,
or reachable from, an argument that is itself reached so (composition by
declaration, never a callee's body); a function may declare both kinds on
different sources, and each return is then answered by one of them (a value
merged from both, a local stored from each, too). At the caller
(:option:`KeptConstParameters`) the result designates the argument exactly
as a ``DMibReturnsPart()`` result does: used in the full expression it keeps
nothing, stored past the argument it keeps it, returned it needs the
caller's own declaration, where ``DMibReturnsReachable()`` suffices. No part
notion reads it: a ``DMibReturnsPart()`` function returning what is only
reachable is reported, the own object of a phase function is never credited
through it, and ``DMibReturnsPart``'s verification, the collection rule and
the const rules don't read it. On a variable, a member, a function called on
no object or a lambda's call operator it is a misuse; on a coroutine it
credits nothing. Also reached: what a member function that declares nowhere
what its result comes from gives, called on the source (an external
library's ``FirstChild()``: the rule reads such a result as designating its
object); a pointer the source holds, reached through a forwarding reference
(``*(*_pToRet)``); what a function gives of a local pointer declared const that it is given
by reference to const to a parameter declared so (``T *const p``, ``T *const &_p``), by
what the pointer holds, where it is of a type that the pointer leads to (the result of
such a call is never taken for the pointer itself, which ends here: its address, its
bytes, a reference to it are reported, and in the function that is given it reading its
bytes as another type is; one that isn't const can be pointed elsewhere by the call);
a result written through ``TCRemoveReference<T> *`` of a
parameter an instantiation binds to a reference, which is what the stored
reference refers to (the one ``DMibReturnsPart()`` declaration, read as
reachable there; also where the result type is an alias of the class that
removes the reference of a value type named through a trait,
``TCMapUserData<K, V>::CType``: the alias of the instantiation says whether it
removes it from a reference). A reference member of the by-value result of a
call declared ``DMibReturnsPart()`` (``operator ()(...).m_Value`` of a result
struct that refers into the object's arrays) designates a part when every
source the call is declared to give a part of is one. A round trip through a
base class gives back the same designation: an element of an array stays one.
An `#embed` is an array of numbers and is analysed. A pointer to a function
is code with static storage duration, never a view of an object: returning one
read from what a parameter given by pointer to const designates is no return of
the argument. The address of a local pointer given to a pointer-to-pointer
parameter comes back, as a result of the pointer's own type, as a pointer of
that type (what the local holds or another one), never as the address of the
local. A shared owner copied into an element of a container reached through a
member, a pointer or a reference (``_pNotification->m_Watches[Id] = pWatch``)
leaves with the copy: what it owns doesn't end with the local. A class with a
member declared ``DMibOwnedPart`` is an owner of what that member points to
whatever its shape: a member function of it declared ``DMibReleasesOwned``
gives up what it owned, which no longer ends with the owner.

A closure given (written there or by name) to a parameter of a LOCAL
closure's call operator, generic or not, is in place when that local closure is
and its body only calls the parameter, or gives it to a parameter that runs it in
place: the body is a part of the function. A named closure converted to a
function object (a temporary holder made at the argument) for a parameter that
runs it in place is in place, whether the holder's converting constructor
declares that it keeps the argument or says nothing. What a LOCAL keeps is kept
until it ends: a closure kept by a local object that is destroyed no later than
what the closure captures (a local declared after it in the same scope, or in a
scope nested in it) doesn't keep it beyond, through a closure it captures by
reference and for one given by name; not when the holder is declared before, is
in an enclosing scope, a global, a parameter's referent, or is returned,
moved from, copied into another object, assigned or has its address stored.
A pointer result of a call isn't a view of an integer, bool or enumeration
given by reference or pointer (an in/out size or status), a whole local (not a
member, an element or a decayed array of one), when it points to another object
type that can't be that integer nor carry a pointer to it: not ``void``, a
character or byte type, the same integer type up to signedness (an enumeration
as its underlying type, an ``_Atomic`` as its value), a pointer, a class with a
virtual function or virtual base, a class that holds such a pointer or a
type-erased callable, or a class that can't be told. A carrier one pointer
further away and a ``uintptr_t *`` result aren't seen. A declaration that the
call gives the argument back decides first. A
pointer to a function whose parameters are declared ``DMibStaticStorage`` is
carried by a member named in a designated initializer, and a lambda declared the
same converted to a pointer is judged as a function is; a static parameter
stored into a member declared so of another object, through a pointer, is no
keep. A class declared ``DMibEntryIterator`` gives, by ``operator *``,
``operator ->`` and its conversion operators, the entry it designates (what a
range-for over an iterator object takes). At the caller, a local POINTER given to such a parameter
by reference designates what it points to reaches, never the local itself
(a result that isn't a pointer of the local's own type). Of a class declared
``DMibEntryIterator`` or a view type, a member declared
``DMibReturnsReachable()`` or ``DMibReturnsPart()`` gives what the iterator
VIEWS, the collection: a pointer to the current entry kept beyond the
iterator's scope is no report. ``DMibReturnsPart()``'s verification also
follows a cast from a pointer to ``void`` to an object pointer type
(``static_cast<CContext const *>(_pContext)``): void carries no type of its
own, the address is what was given; a cast from one object type to an
unrelated one stays another type's bytes.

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
``DMibActorEntries``, which follows a pointer member's changes (section 6 of
"Collections declared DMibActorEntries" below).

Each rule is verified on its own: what a rule reports never depends on
whether another rule is declared in the translation unit or looks at the
function. The value rules (``DMibStaticStorage``, ``DMibActorEntriesOf``,
``DMibReturnsPart``) judge every function by their own closed list above, also
one that the rule of ``DMibActorEntries`` looks at: what that rule's R2 says of
a local a closure only reads is its own.

``const`` on a member function says of the object it is called on what a parameter to
const says of its argument (:option:`KeptConstParameters`), and the function's own body
is held to it: neither the object's address nor that of a part of it is kept beyond the
call, or given back but by a result that is declared so, ``DMibReturnsPart()``,
``DMibReturnsPartOrStatic()`` where it can have static storage instead, or
``DMibReturnsReachable()`` where it is of what the object leads to. The object can hold
its own address by a store into a member that is written as one, by value all the way
(``m_Holder.m_pOwner = this``). Given to a member that keeps it
(``m_Holder.f_Set(this)``), it is reported also where that member stays in the object:
whether it leaves, by a copy, with what is around it or by its bytes, isn't followed.
So is a store into such a member that is reached by a pointer or by another name than a
local reference, though the address stays in the object (known, false reports): by a
local pointer, a range-``for`` over a built-in array, a structured binding, a parameter
of a closure that runs in place, or behind a comma.
Not reported yet: an address that a store has put into a member that then leaves by a
copy, or a call into an element of a local vector that is returned; one kept through a
copy of a shared pointer; in a closure that calls itself the object by another name
(``[p = this]``, a local, what the closure gives). An explicit object parameter to const is held to the same, by the
words on that parameter. What the object holds, what a pointer member points to, isn't
asked. At the call nothing changes: what a member function gives that doesn't declare
where it comes from is taken to designate its object.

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
and what the call gives isn't followed. What a parameter declared
``DMibStaticStorage`` designates has static storage and never ends: wherever
it is kept, given on or returned, it is no lifetime question of
``KeptConstParameters`` (also a closure's parameter,
``[&](DMibStaticStorage auto const &..._Names)``, verified at the calls of the
closure). Of an array of pointers declared so that is what the elements point
to; the array itself ends as any other. A pointer to
a function or to a member function carries the declaration on the parameter of
its own declarator (``void (*)(DMibStaticStorage char const *)``): a pointer
to such a function is reported where the function is formed unless it is
converted to a pointer, reference, member (also of an aggregate it initializes)
or parameter that carries the declaration, giving it to a function declared
``DMibDropsAnnotation`` is the explicit drop, and a call through the pointer
verifies its argument as a declared function's. What is given to a
``DMibStaticStorage`` parameter and is null on every path that reaches the
call (assigned null before it is read) satisfies it. A function template that
only passes its arguments on (every use of a forwarding-reference parameter is
`fg_Forward` given as an argument of a call, a construction or a `new`) keeps an
argument exactly when the parameter it is given to keeps it, per instantiation:
the forwarder needs no declaration, its callers are judged as calling the
target, and nothing in it is reported.

The opt-outs, each explicit: ``fg_Unannotated`` (a function declared
``DMibDropsAnnotation``) above, also at a ``return`` of a function declared
``DMibReturnsPart()``, ``return fg_Unannotated(s_SafeWrite);`` (an
out-of-range write sink), which says that path is outside its declaration; ``DMibUnverified`` on a function, below; and
``DMibUncheckedAddress`` on a parameter (:doc:`malterlib-cast-away-const
<cast-away-const>`).

**DMibUnverified** (on a function; elsewhere a misuse): the framework's few
primitives no check can follow by construction (a cast past a header,
``(T *)(this + 1)``; a tagged link, ``(CLink *)((umint)_p & ~umint(1))``; an
integer link; container_of, ``(CNode *)((uint8 *)_pLink - Offset)``;
placement storage reinterpreted as the alternative's type). Its declarations
are taken as given: its BODY is not verified against them. Its callers are
checked against its declarations exactly as for any function, so the
accessors above the primitives verify by composition (``return
fs_NodeFromLink(fs_GetPtr(m_pRoot));``, with container_of's result
containing the link it is given). In its body, of the flow rows (one switch
over the row kinds, unverifiedSkips):

- skipped, the body against its OWN declarations: the result's annotations at
  each ``return`` and ``co_return`` (``DMibReturnsPart``'s verification,
  ``DMibStaticStorage``, the thread-local and the entries results); its
  parameters' ``DMibNotGivenBack`` (what it writes where the caller can read
  it); its ``DMibKeepsGivenFunction`` parameter (the source, and the vouched,
  awaited, in-place and let-go uses) and ``DMibRunsGivenFunctionInPlace``
  (the in-place calls); and of KeptConstParameters, the findings about its
  own parameters (the callee side);
- kept, everything else: the sources read; what it stores into annotated
  members and gives to the parameters of what it calls; the collection, phase
  and never-changing member rows; the views and function pointers that leave;
  KeptConstParameters' findings about its locals. With one exception: an object
  with a collection or a phase flag that a placement ``new`` in it makes isn't
  reported as made again (names rule N2). Whether the storage holds such an
  object already is a contract with the caller, which the body can't show, and no
  rule judges the callers against it yet: say in the function's comment what the
  storage must be. What else it does to that object, or to the pointer it is
  given, is judged as any.

The word is read where the function is first declared; an explicit specialization
has only its own. On a later declaration alone it credits nothing and is reported
there. A constructor's initializers, and a member's default one, are not its body:
an object made again there is reported.

A closure that runs in place in it is part of its body; one that is kept or
leaves is a body of its own, judged as any. (An object made again in a closure
that is called by its name, or given to what is declared to run it in place, is
still reported: only one that is called where it is written is excepted.)

And :doc:`malterlib-cast-away-const <cast-away-const>` reports no site in its
body (a constructor's initializers are not its body). Naming, the
declaration-level misuses and the other checks are untouched.

**DMibOwnedPart** (on a data member of pointer type, or an array of
pointers; on anything else a misuse, credited nowhere: what a member holds by
value is a part already, and an owner is one by OwnerTypes): what it points
to (of a buffer every element, of a node pointer the node) belongs to the
object, living at least as long as the object holds it (unique or shared
ownership: a string's shared buffer counts), and is a part of the object for
every rule: ``DMibReturnsPart``'s verification (``return m_pData[_i];``,
``return &pNode->m_Value;`` through a local pointer walked along such
members), the parts of KeptConstParameters (what such a member of a
parameter points to is kept when it is stored), and the collection rule's own
object (what such a member of it points to). Reaching continues through
such members of what was reached (a container's root, then the nodes'
links). The one predicate is memberPointeeIsPart: a member declared so, or
one whose type is an owner of OwnerTypes of the shared, unique or buffer
kind. An undeclared raw pointer member's pointee stays another object. A
pointer a function's body stores into such a member of a part (a local
holding a new buffer, ``mp_pData = pArray; return pArray + PrevLen;``) is a
part from the store on: of the returns the store runs before on every way,
after every store into the local; a return before it is still reported.

**DMibReleasesOwned** (``[[clang::annotate("malterlib-releases-owned")]]``;
on a member function of an owner, a shared, unique or buffer owner of
``OwnerTypes``; on a parameter, a variable or a data member a misuse,
credited nowhere): the object gives up what it owns, which it no longer
owns after the call (``f_Detach``; a standard unique owner's ``release`` is
known without it). With :option:`KeptConstParameters`, what a local owner
owns ends with the local only if the local still owns it when its scope
ends: not when, on some way of the function, a function declared so is
called on it, it is moved from, or, of a shared owner, it is copied into
what leaves the function (a member, a global, what is returned); then a view
of what it owns kept beyond it is not reported. A copy of a shared owner that a
closure captures, or that a member function of it makes, excuses only a pointer
the same closure captures beside it, to the shared object itself or a member,
base or array element that is part of it by value, taken from the object the
owner still owns. A pointer kept anywhere else, to an element of a container
member, to what a unique owner or pointer member designates or to what an
accessor gives (declared ``DMibReturnsPart`` or not), or taken from an owner
that may own another object since, is reported.

**DMibOwnsLinked** (``[[clang::annotate("malterlib-owns-linked")]]``; on a
data member of a class type held by value that is an intrusive collection,
one that links objects and doesn't own them; on anything else a misuse,
credited nowhere): what is linked in that member belongs to the object. The
same intrusive classes serve owning containers and users that only link, so
their accessors are declared ``DMibReturnsReachable()`` in the object form
(true for every user); the owning container's member says the rest. The
result of such an accessor called on a member declared so that is a part is
a part of the object (``DMibReturnsPart``'s verification); and a pointer or
reference given to a linking parameter of a function called on it (the
parameter of ``EntryUnlinkingMethods``, which unlinks the entry from whatever
list holds it and links it there) is a part from that call on, of the
returns the call runs before on every way, after every store into the local
that holds it (``mp_Data.m_List.f_Insert(pData); return pData->mp_Object;``;
the same return before the insert is reported). A linking parameter is one
declared ``DMibUnlinksEntry`` (``[[clang::annotate("malterlib-unlinks-entry")]]``,
the framework's own declaration) or named by ``EntryUnlinkingMethods`` (an
external library's). Without the declaration the accessor's result is only
reachable.

``DMibReturnsPart()`` on a member function of a VIEW type (``ViewTypes``,
``TCStr<CStrTraitsPtr_*>``) gives what the view designates, as a copy of the
view does: a return through the view's own pointer member, reached by value
from the object, is as declared, so one template accessor's declaration is
true of owning and viewing instantiations alike; at the caller
(:option:`KeptConstParameters`) the result designates what the view keeps,
not the view object. What is reachable from the view's own subobjects is
what it designates too: a view's part accessor may return what its base's
``DMibReturnsReachable()`` accessor gives (``return CImp::f_GetStr();``),
which an owning type's may not.

More shapes of a ``DMibReturnsPart()`` or ``DMibReturnsReachable()`` result
are verified by their declarations. Of ``DMibReturnsReachable()``: the value a
reference-to-pointer parameter declared so holds is reachable from it (the
incoming value, or any store into it that reaches the load, proven in turn),
and a value stored into a place reached from a source (the slot itself, a
member of what it points to) is reachable from the store on, of the returns
it runs before on every way, after every store into the local that holds it:
a find-or-insert returns the node it walked to or the new node it linked into
the slot, and a store into static storage names no source. Of
``DMibReturnsPart()``: a braced AGGREGATE result (also through a named local
that nothing else names or changes after) holds parts or views of parts when
every member that can refer is bound to one (``return {m_pKeys[i],
m_pValues[i], true};`` of a struct of references into owned arrays); a call
of the object's own, a base's or a by-value member's accessor declared in the
object form, on ``this``, gives a part of the object by its declaration
alone; and of an instantiation of a class template whose accessor is written
to return ``T``, ``T &`` or ``T *`` of a parameter the instantiation binds to
a reference (``TCMapNode<int const &>``), the declaration means what the
member refers to there: it is verified as ``DMibReturnsReachable()`` and its
callers get that, never a part. On a template member whose result is ``void``
in an instantiation either declaration means nothing there and is no misuse;
written ``void``, it is one.

A local pointer whose address a closure has is proven by the stores that this body
makes only where the closure can do nothing to it. One held by a SCOPE GUARD
can't: the guard's end is in this body, and what the closure does with the pointer
is judged as a part of it. That is told by declarations alone. The closure is
written where it is given to a parameter declared
``DMibResultHoldsCopyOfArgument``; the call gives a local variable, by value, of a
class declared ``DMibKeepsContentWithin`` and ``DMibEndRunsContent`` (below);
nothing is done with that variable but to call member functions of its class that
give nothing, or a number; and every member and every base of the class is a
number, or is of the closure's own type, of a class that is declared both, or of a
class without any function written in it (declared or defined, a constructor or a
friend too; ``= default`` is none), and of the last two the same is true. (What
any other class does with a closure that is put into it, in its call operator, its
copies or its end, is declared nowhere, and a function of a base, or of a member
that holds a number alone, can get at the object around it by a cast of ``this``.
So a class that holds a function wrapper, a pointer beside the closure or a helper
object, or that has a base with a function, is no such guard.) A guard that is
moved, assigned to another one, given to a function, captured, or whose address or
public member is taken, is none; nor is one that is a static variable, on the
heap, or a temporary that a reference extends, one of a class that is derived from
such a class, or one whose closure has a name.

- *The closure's body* hands nothing on that can refer to anything, whether it is
  made of the pointer or not: it may read, step, compare and test pointers, also as
  ``void *``, keep
  them in variables of its own whose end does nothing, store NUMBERS anywhere (not
  through a cast or into a member of a union), end an object, and call functions
  that it gives numbers, by value. A pointer that is stored, returned, thrown,
  made a number, or given to any other call, a member function of what it points
  to too, is reported, whatever that call declares: a parameter to const can be
  kept. So is a closure that is made in it. An END, ``pKeys[i].~CKey()``, is the
  one call that is accepted though what it calls declares nothing: an object that
  has ended is no thing that can be kept, and an end can't give the pointer
  another value. (A destructor that puts the address of its object somewhere is a
  defect of that class.) The pointer itself can't be given another value: a value
  that is returned is read before the guard ends, so ``return p;`` gives what
  ``p`` held then, but a closure that steps ``p`` can have run before that.
- *What ends first.* The guard has to have ended, on every way out of the
  function, before the pointer does. Where both end together (they are variables
  of one scope, or a jump leaves the scopes of both), the guard ends first: its
  closure refers to the pointer, so the guard was made while the pointer was
  there, and automatic variables end in the reverse order of that. The other
  order, a guard that is declared before the pointer or around the loop that
  declares it, needs the closure to be put into a guard that is there already, by
  an assignment, which isn't followed: it is reported.

The pointer is then judged by each value that the function itself stores in it.
Not of a reference, a parameter, a structured binding or a static variable.

**DMibKeepsContentWithin**
(``[[clang::annotate("malterlib-keeps-content-within")]]``; on a class): what an
object of the class holds stays in it. No member function hands that on, or an
address of the object or of a part of it: by its result, a store, a throw, a
closure, or an argument. Each member function that isn't static is held to it in
its own body, whatever the options are, its constructors, operators and destructor
too, as each is instantiated. It may put things into the object, run what a member
holds (a call of the member), call other member functions of the class on the
object, replace what a member holds by one declared ``DMibReplacesHeldValue``,
each with nothing of the object as an argument, copy or move into another member,
and return the object itself by reference. A constructor and an assignment are
held to it for what they are given too: it goes into the object and nowhere else.
They may give it to another constructor or assignment of the class, or to a
function whose result keeps it within itself (below), but to no other function of
the class or of a member: that is held to the word for its object alone. A copy or
move into a local variable of a class that says nothing of it is allowed only
where the compiler makes that copy. An address made a number is handed on, by a
cast, by ``__builtin_bit_cast`` or by an atomic. One that is converted to ``void *``, or to
another pointer, only to be compared or tested, ``mp_pOwner == this``, isn't. Everything that isn't shown to do
that is reported, also a call of the member through a pointer to it,
``CFunction *pFunction = &mp_fFunction; (*pFunction)();``. A copy or move of the
object by its constructor makes another holder: who does that has to follow it.

The word is of the one class. What the class of a member does with what is put
into it isn't asked here: who relies on the word asks for every member and base
that it is of a class that is declared so or that has no function, or is what is
held itself. A base that isn't declared so has to be, where it is given something
or a function of it, its call operator too, is called: that call is reported as
any other function's. A class derived from a declared one isn't covered: its own
functions can reach what the base protects, so an object of it is no holder until
it is declared so itself. A friend, or a static member function, is no member
function of an object: it can hand on what it is given an object of, and a call
that gives it the object is a way out, reported in a member function and not
credited anywhere else.

**DMibEndRunsContent** (``[[clang::annotate("malterlib-end-runs-content")]]``; on
a class): the end of an object runs what the object still holds, and is done with
it when it returns. What that refers to has to be there until then, and not
longer. It is held to in the destructor's own body: each member that can be called
(a callable, a pointer to a function) is called there on every way, but where the
member itself was null, or where a member declared ``DMibTellsContentHeld`` said
that nothing is held any more, as they were when the destructor began. A member or
a base whose class is declared so needs no call: its own end does it. A member
that can hold a callable without being one (a container) is reported, and so is a
class without a written destructor that a member would need, or with nothing that
can be called. Handing the member to something else isn't running it. The
destructor has to call the member itself: one that does so by another function of
the class, or in a loop, which can run no round, is reported too. A class whose
end lets go of what it runs, a thread that is detached, isn't declared so.

**DMibTellsContentHeld** (``[[clang::annotate("malterlib-tells-content-held")]]``;
on a ``bool`` data member of a class with one of the two words, else it is
reported as misplaced; in a template the type can be one that is ``bool`` only in
an instantiation): it is true while the object holds what its end has to run. The
destructor may go by it. Each function that puts what it is given into the object
is held to it: on every way on which it does, it sets the member to true, or to
what the same member of the object it is moved out of was; and one that does so
puts something into the object. Setting it to false anywhere else gives up what is
held: the end doesn't run that, whether it is still in the object or not, so
nothing it refers to is read any more. The member speaks of the whole object: of
two such members each is set, and either gives up.

A function whose parameter is declared ``DMibResultHoldsCopyOfArgument`` and whose
result is an object of a class declared ``DMibKeepsContentWithin`` is held to that
in its own body, whatever the options are: the argument goes into the result, by a
constructor of the class or by another function declared the same way, and nowhere
else.

.. code-block:: c++

  template <typename t_FFunction>
  struct DMibKeepsContentWithin DMibEndRunsContent TCOnScopeExit
  {
    TCOnScopeExit(t_FFunction &&_fFunction)
      : mp_fFunction(fg_Move(_fFunction)), mp_bIsValid(true) {}
    ~TCOnScopeExit() { if (mp_bIsValid) mp_fFunction(); }
    void f_Clear() { mp_bIsValid = false; }
    t_FFunction *f_Get() { return &mp_fFunction; } // Reported: it gives it out
  private:
    t_FFunction mp_fFunction;
    DMibTellsContentHeld bool mp_bIsValid;
  };

  DMibReturnsPart() CKey *f_Insert(int _iSlot)
  {
    CKey *pKeys = mp_pKeys;
    auto Cleanup = g_OnScopeExit / [&] { pKeys[_iSlot].~CKey(); };
    auto Logged = g_OnScopeExit / [&] { fg_Log(pKeys); }; // Not this: pKeys is given on
    f_Construct(_iSlot);
    Cleanup.f_Clear();
    return pKeys + _iSlot;
  }

**DMibAdvancesWithin** (``[[clang::annotate("malterlib-advances-within")]]``;
on a parameter that is a reference, or a pointer, to a pointer that isn't
const, of a function that isn't a coroutine or a lambda): what the function
leaves in that pointer is a part of what it held when the function was
called, a parse step advancing a cursor. At the caller the pointer variable
designates after the call what it designated before, so a cursor made from a
parameter declared ``DMibReturnsPart()`` and advanced by such a call is still
a part of it when returned, and is still kept as the argument when stored
(:option:`KeptConstParameters`); given to a call that isn't declared so, the
variable holds what can't be told, as for any call. In the function every
store into the pointer is verified, where ``DMibReturnsPart()``'s is: null,
the value it held (a load of it), a step of one (pointer arithmetic), the
address of a part of what one points to, a conversion of one to a base or
adding const, the arms of a conditional of such, a local pointer all of whose
stores are, or the result of a function declared to give a part of what it is
given, given one. Otherwise it is reported: "what is stored into it here may
not be within what it held". It may be given on only to a parameter declared
``DMibAdvancesWithin`` or to one that only reads it (a pointer to const
pointer), and nothing may keep its address (a store of it, a closure's
capture, a return): reported too. On a parameter that is another type, in a
coroutine, on a lambda's parameter, or on a variable, a member or a function,
it is a misuse and credits nothing. A cursor declared ``DMibAdvancesWithin``
that is also the source of the result (``DMibReturnsPart()``) holds only
pointers within the text it held when called, so a load of it, a local copy
advanced from it and what is returned from them are a part of what the
argument designates; a variable given to such a cursor by reference is still a
part afterwards (a parse function returning the advanced cursor).

**DMibFreshStorage** (``[[clang::annotate("malterlib-fresh-storage")]]``; on a
function that isn't a coroutine or a lambda's call operator): its result is
newly obtained storage (an allocator that takes a size in and out by
reference) and designates nothing of any argument or of the object it is
called on. At the caller (:option:`KeptConstParameters`) a call of it gives
back nothing of what it is given, so a local passed as the size, by reference
or by address, isn't a view the result keeps; without it the result may
designate it. In the function each return that provably is a part of a
parameter or of the object (a parameter itself, a step of it, a member of the
object) is reported: "is declared to give new storage (DMibFreshStorage), but
what it returns here may be a part of what it is given or of the object"; what
it loads through them, or finds, can't be told and is trusted, and null and
what has static storage are fine. On a parameter, a variable or a member it is
a misuse and credits nothing.

A parameter that is a reference to a
pointer declared ``DMibStaticStorage``, ``void fg_Set(DMibStaticStorage
CPlain const *&_rp)``, refers to a pointer declared so: it is bound only to
one (``fg_Set(m_pStatic)``; ``fg_Set(pPlain)`` is reported at the call), and
in the callee what is stored through it is judged, and what is loaded from it
credited, as of its own annotated pointer. It credits nothing to the checks
that credit static data: the pointer it refers to needn't have static storage
duration itself. (On a reference variable, a member or a result such a
reference is still the misuse it was.)

A closure that leaves (given to a call that can keep it, stored, returned,
captured by another closure that leaves) is a boundary: what its body may rely on of what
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
written, kept in a local of that body whose every name is called (never
given, stored or returned), or given to a parameter declared
``DMibRunsGivenFunctionInPlace``. In place is transitive: a name of the
local may also be in the body of a closure written there that is itself in
place, called there or captured by it (not by an init capture, which makes a
new variable); a closure calling itself through the local that holds it (a
local ``TCFunction``) is in place when the whole cycle is. A lambda with an
explicit object parameter (``this auto &&_fSelf``) is in place like any
other, that parameter one more name of it. What is let across the boundary of a closure
because it is in place is judged on the other side by what it is bound to there:
a by-reference capture is the variable, a by-copy or init capture what the
variable holds, also what the function points it to before the closure is
called; a parameter is what each call gives it, also a call through the
parameter of another local closure the closure is given to; the result is what
the returns give to that call, also to a call of a function of
``InPlaceCallees`` that gives back what the callable does (``std::invoke``);
a variable given to a reference parameter holds afterwards what the closure
left in it. Where the bindings don't tell that a collection is named on the
other side, the crossing is reported as at any boundary; and where one of the
values given can't be told, the collection named is one of any object, which
the authority of a phase function doesn't cover. What a variable of the
function holds when a closure reads it is what reaches the closure's call
along the function's control flow; a value replaced on every way to it isn't
judged. Where every run of a closure in place is a call
that names it or a function it is given to, its body is analysed at each of
those runs as if it were written there: a statement in it has the verdict the
same statement has in the function itself. What it captured by copy is a
variable of the closure. A function that runs it can do so any number of times,
with parameters nothing is known of. One that is awaited can run after other
code has. A function object that holds a closure and is only ever called, a
local or a parameter of a closure in place, runs that closure. A closure that
calls itself, one that carries an annotation of these checks, and one whose
runs would add more to the function than a limit are bound as described above
instead. A closure held by an
init capture lives in the closure that captures it, and is in place only when
that one is. A coroutine lambda is in place
only where it is awaited to completion where it is called: its frame
otherwise outlives the call that starts it. This is the one notion of "runs
in place": ``malterlib-coroutine-lambda-call``'s verification of a
``DMibRunsGivenFunctionInPlace`` parameter asks it too (the callable captured,
by reference or by copy, by a local closure that is only called is in place;
testing the callable, a const member function or conversion that gives a number,
keeps nothing; what is given to a function of ``InPlaceCallees``, at its
parameters, runs there). A closure kept in a local and given BY NAME to a
parameter that runs it in place or to completion (declared, or of
``InPlaceCallees``) is in place when every use of the local is a call, such a
giving or a capture by another closure in place; one use that keeps or returns
it makes it leave. The callable converted to a temporary of a type-erased class
made at the argument and bound to a parameter that runs it in place lives only
for the call; what the class declares for that to be read is its converting
constructor keeping the callable (``DMibKeepsArgument`` on the parameter, as
for any holder); a local closure given by name to such a holder is in place as
one given to the parameter itself. A closure written AT an argument bound to a
parameter that runs it in place or to completion, by reference or by value, is
in place like one kept in a local: its body is the body of the function that
gives it, so ``malterlib-coroutine-lambda-call``'s verification judges every
use of the callable captured by it, by reference, by copy or by init capture,
as the same use written in that body (called, or given to a parameter declared
so: clean; kept, moved out, thrown, stored: reported), also through a closure
in place written in it. A closure given to a parameter whose result refers to
it (``DMibReturnsPart``, ``DMibForwardsArgument``) doesn't leave by that giving:
the result may hold a view of it, which is the local-lifetime rule's question of
the result. A closure copied into a parameter that takes it by value and runs it
in place is the parameter's own copy, in place.

Collections declared DMibActorEntries
-------------------------------------

1. The property
~~~~~~~~~~~~~~~

``DMibActorEntries(Destroy, StopApp, Owner)`` on a collection member of an actor
(or of a class the actor holds) promises that the collection loses entries only
in code that runs once one of the named phases has begun, on its own object, or
while its object is made or ended. Losing entries is removing or moving them
out, replacing the collection (an assignment, a swap, an exchange, a move out),
ending it (ending what holds it), or unlinking one of its entries into another
list. ``DMibActorEntries()`` names no phase: the collection loses entries only
in its object's constructor and destructor. ``Owner`` adds the call that added
an entry (section 6). On a static data member the annotation is a misuse,
reported at the declaration: the phases are an object's, and a static member
belongs to none.

The phases only begin, so code outside them can keep a pointer to an entry
across a suspension: :doc:`malterlib-coroutine-actor-reference
<coroutine-actor-reference>` credits that while a guard of the phases is alive.

The rule is checked locally, like Rust's borrow checker: each function body is
checked on its own, following values only within it. At every boundary only the
declaration on the other side decides, never a body. A changeable reference or
pointer to the collection that crosses into a declaration without
``DMibActorEntries`` loses the annotation, which is reported there, unless it is
dropped explicitly (section 8). What the rule can't tell from the body and the
declarations is reported: the answer is a declaration, a ``const``, or plainer
code.

.. code-block:: c++

  struct CDebugManagerApp : CDistributedAppActor
  {
    DMibActorPhase(Destroy, StopApp) TCFuture<void> fp_DestroyAll();
    DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;
    DMibActorEntries() TCLinkedList<CConnection> mp_ConnectionPool; // until the actor ends
  };

.. example-headers malterlib-actor-phase.h malterlib-concurrency-void.h

2. Names of the collection
~~~~~~~~~~~~~~~~~~~~~~~~~~

A name of the collection is the member named on an object (``mp_Items``,
``pThis->mp_Items``, ``State.m_Items``); a parameter, variable or function result
declared ``DMibActorEntries``; and a local made from a name: a reference, a
pointer (also stepped by pointer arithmetic), an iterator, a view, a structured
binding, the loop variable over an array of collections, also through moves,
swaps and exchanges. A lambda called where it is written, a local closure that
is only called in the function, and a closure given to a parameter declared
``DMibRunsGivenFunctionInPlace`` are part of the body: their captures and their
undeclared parameters are names of what the maker gives them, and their results
are the names they return. A capture by copy of the collection is the closure's
own copy. Code that can't run (a constant false condition, a discarded
``if constexpr`` branch, an unevaluated operand) isn't judged.

Each use of a name is judged by one closed list; a use not on it is reported:
a member function call by the container's declaration (section 7), a removal or
an undeclared non-const function needing authority (section 4); a copy, lookup,
addition, const function, element access or range-for allowed; an assignment,
swap, exchange or move out (``fg_Move(x)`` alone moves nothing) needing
authority; a boundary (section 3); and reported: a cast other than to a const
view, const cast away, its bytes written or converted to an integer, a data
member of the collection named, a pointer to the member formed.

Const is taken away by a cast and by giving the collection to a parameter
declared ``DMibCastsAwayConst`` (or calling a const member function declared so
on it), ``fg_RemoveQualifiers(Object.f_List()).f_Clear()``: the same thing, told
by the declaration, whether the body is in sight or not. It is reported by the
type, a listed container or a class that declares its element, also where no
name is followed to the collection, and in generic code too, where the template
writes a bare parameter, a dependent name or a ``decltype``: there it is judged in
each instantiation, whose types are known, since no caller is judged for a cast
that its declarations don't tell. A parameter that is declared
``DMibCastsAwayConst`` itself is the function's contract: its const can be taken
away in the body, and each call of the function is judged. (Not judged yet: a
call that can't see the word, through a pointer or a reference to the function, a
pointer to a member function, a base's virtual function whose overrider alone has
it, an inherited constructor; an object of a class derived from a collection given
to such a parameter; and a parameter of the function's own that isn't declared so
and is given to a function that gives it back.) Code
that means it, a key moved out of a map that is given away, says so with a local
reference: ``DMibCastsAwayConst auto &Key = Entry.f_Key();`` and then
``const_cast<CKey &>(Key)`` or ``fg_RemoveQualifiers(Key)``, or ``&Key`` where a
pointer is asked for, ``Keys.f_Extract(&Key)``. The word excuses
only that reference, named in a closure too where that captures it by reference.
Not another one bound to it, a closure's own copy of it, a pointer, a reference to
a pointer, which can point elsewhere, or a value; and, in any body, not one whose
initializer names a collection declared ``DMibActorEntries``, itself or through
other local references and pointers. One got through an accessor that gives such a
collection, ``DMibCastsAwayConst auto &List = f_List();``, does excuse: the names
rule can't tell what an accessor gives, and the word there is the explicit
opt-out. On a reference whose const
nothing takes away it is reported.

3. Boundaries
~~~~~~~~~~~~~

A changeable reference, pointer, iterator or view of the collection given to a
parameter, returned (``return``, ``co_return``, ``co_yield``; also a lambda's
result, unless the lambda runs in place), stored into a member, a global, a
static local or an aggregate's member, or captured by reference or pointer by a
closure that leaves (one passed, stored, returned, captured by another closure,
or a coroutine lambda, also when it is called where it is written) is allowed
only when the receiving declaration carries ``DMibActorEntries`` itself (the
parameter, the function, the member, the variable, the captured local).
Otherwise it is reported there, naming that declaration. A const reference to
an iterator or view is a boundary too: a copy of it can remove. Giving the
collection to a phase function's parameter that doesn't carry the annotation is
a boundary as well (D12).

4. Authority and the own object
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Code has the authority of the phases over a collection when it is a function
declared ``DMibActorPhase`` of one of them, or a lambda made in one (also one
that leaves: the phases only begin), and the collection's object is its own
object:

- ``this``, what it holds by value, what an owner member owns (the pimpl), what
  a pointer member declared ``DMibOwnedPart`` (or an element of an array of
  such pointers) points to, and on through such members of what was reached,
  the result of a function declared ``DMibReturnsPart`` called on it, what a
  ``DMibReturnsReachable()`` accessor (the object form) called on a member
  declared ``DMibOwnsLinked`` gives (an intrusive collection whose linked
  entries belong to the object; any other ``DMibReturnsReachable()`` result is
  no part), and a reference or a never repointed pointer made from them (also
  captured by a closure);
- of a static or free phase function, its actor parameter.

A phase function's parameter of collection or holder type may be acted on in
its body; each call must give it the caller's own object, else it is reported
there, as is a call from outside the phases. What may be either of two objects
(a conditional's arms, a pointer given several values) is judged by the stricter:
the function's own storage with another is that other.

A constructor or destructor has authority over its own object and what that
holds by value, except in a closure that can run later. The function's own
storage is always allowed: its locals, temporaries and by-value parameters (an
owner with what it owns), what it makes with ``new``, an object a call or a
``co_await`` gives by value, what a non-const rvalue-reference parameter refers
to, storage from a function declared ``DMibFreshStorage``.

Anything else is any object: a call's result by reference or pointer, a global,
a raw pointer member's pointee (not declared ``DMibOwnedPart``), a capture that
isn't made from ``this``, a
pointer parameter the body points elsewhere. A removal through it is reported,
also in a phase function.

.. example-before
   struct CItems
   {
     DMibActorEntries(Destroy) TCMap<CStr, int> m_Items;
   };
   struct CApp : CDistributedAppActor
   {
     DMibActorEntries(Destroy) TCMap<CStr, int> mp_Items;
     CItems mp_ByValue;
     CItems *mp_pOther = nullptr;

.. example-after
   };

.. code-block:: c++

  DMibActorPhase(Destroy) TCFuture<void> fp_Clear()
  {
    mp_Items.f_Clear(); // fine: in Destroy, on its own object
    mp_ByValue.m_Items.f_Clear(); // fine: held by value
    mp_pOther->m_Items.f_Clear(); // warning: a pointer member's pointee can be any object
    co_return {};
  }
  void f_Remove()
  {
    mp_Items.f_Clear(); // warning: not in a function of Destroy
  }

5. Holders
~~~~~~~~~~

A class that holds an annotated member (or a phase flag) by value, in a base,
through an owner, or as a template argument of a class template made with it, is
a holder. A holder replaced, moved out, swapped, exchanged, ended (an explicit
destructor, ``delete``, an owner's reset or assignment, a removal from a
container of holders), made again in place, reinterpreted as another class
(also by its address's bits, ``__builtin_bit_cast(COther *, &mp_State)``), or
its address converted to no class needs authority, unless it is the function's
own storage. A local pointer that is null on every way to the event (each store
reaching it puts null there) designates no holder: nothing is judged. The
helpers of section 7 (``std::construct_at``, ``std::destroy_at``) are judged
at each call, not in their bodies; a pointer a function gives as ``void *`` is
judged where its holder's address is converted, not where its bytes are
written. Passing a holder by reference, returning it, keeping its address or
capturing it by reference is free: it keeps its member's annotation, and what
the receiver does is judged where it is written. A user-written constructor or
assignment is judged in its own body; an implicit or defaulted one at the call,
member by member. In generic code a whole-object operation is judged when its
operand was given (reached from a parameter) or is neither given nor the code's
own storage; a container's own code (a class declaring its element, section 7)
is judged at the call of its declared function instead.

6. Owner and its key
~~~~~~~~~~~~~~~~~~~~

With ``Owner``, a function may remove one entry by a key that it made fresh (a
``FreshKeyFunctions`` call given the collection) and added the entry by, to the
same collection of the same object, with nothing between the addition and the
removal that can change the key or how the collection is reached, in its own
body or a closure that runs in place. The addition
comes first on every way to the removal. An addition is a function declared
``DMibAddsEntry``, or, for one not declared, by the lists an addition,
``operator []`` or ``operator ()`` (which insert what they don't find), or one
of ``EntryAddingMethods``. A lookup (``f_FindEqual``) or anything else that only
gives an entry or a key adds nothing. The key added by must be the one made
fresh: nothing between may change it or how the collection is reached. By
declarations only, a call given an object changeably (a non-const member
function on it, a non-const reference or pointer or a copy of it, a closure
called) or the end of such an object by a destructor that isn't trivial changes
what the object's declared type reaches through its pointer and reference
members: a helper holding a pointer to the actor, called between, breaks the
proof. A const member function, or the object given by reference to const,
doesn't. Where the key crosses a boundary (a
closure that leaves, a member, a parameter), the receiving declaration must say
it is that collection's key: ``DMibActorEntryKey(mp_Downloads)``.

.. example-before
   struct CDownload
   {
   };
   struct CApp : CDistributedAppActor
   {
     DMibActorEntries(Destroy, StopApp, Owner) TCMap<CStr, CDownload> mp_Downloads;

.. example-after
   };

.. code-block:: c++

  TCFuture<void> f_Download()
  {
    auto DownloadID = fg_RandomID(mp_Downloads);
    mp_Downloads[DownloadID];
    mp_Downloads.f_Remove(DownloadID); // fine: the entry this call added
    auto LookedUpID = fg_RandomID(mp_Downloads);
    (void)mp_Downloads.f_FindEqual(LookedUpID);
    mp_Downloads.f_Remove(LookedUpID); // warning: a lookup adds nothing
    mp_Downloads.f_Clear(); // warning: not in Destroy or StopApp
    co_return {};
  }

7. Containers and helpers are declared
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A function that is given what it compares entries by has ``DMibGivenEntryComparer`` on
that parameter. No address of what such a class, or closure, is given to compare may be
kept: not in its object, a global or a static, nor by giving it to a parameter that
isn't to const and declares nothing. It may return a part of it, a key. Every call
operator of the class is asked, so one that is a handler too is reported at its handler.
What is only run in place is no comparer.

Limits: a function that takes what is compared by a reference or a pointer to const is
taken at its word at the default options; whether its own body keeps it is asked with
``KeptConstParameters``. A pointer to a function isn't asked, nor a function object that
runs any function. A call operator that is a template, or a member of a class template,
is asked where something instantiates it.

A container class declares its element, ``DMibEntryContainer(Parameter)``
naming the template parameter, an iterator class ``DMibEntryIterator``, and each
member function what it does to the entries: ``DMibRemovesEntries`` (an entry
may be destroyed or moved), ``DMibGivesEntry`` (its result refers to an entry),
``DMibGivesEntryKey``, ``DMibGivesView``, ``DMibAddsEntry`` (adds, keeping every
entry in place), ``DMibKeepsEntries``. A parameter given an entry of another list
that the function unlinks: ``DMibUnlinksEntry``; a parameter given a collection
that loses entries: ``DMibRemovesEntries``. ``DMibKeepsEntries`` can be on a
reference parameter too, of a free function that is given a container, as the
``begin`` and ``end`` of a range loop are: the call is then judged as one of a
member function of that container that is declared so, for whether what the
container keeps stays in it. It isn't read on a parameter by value or by a
pointer. The body of a function whose parameter, a reference
or a pointer to a container or to a class derived from one, is declared so is
held to the word, also a lambda's and an override's of a function declared so. On
any other parameter nothing holds a body to it: it is reported there, and credits
nothing at a call (in a template, only the latter). In the body the container is a
collection that never loses entries, in no phase, nor is one ended by hand, by its
destructor or a ``delete``, and it gets none either
(``operator []`` of a map adds what it doesn't find: look it up by
``f_FindEqual``). And nothing that an entry holds is copied or moved out, nor its
address, when that can hold or lead to something: a pointer, a view, a function
object, an owner, a number that an address fits in; not a smaller number or a
text, nor a number that the container tells of itself, its length. It may go into the function's own result, and to what the function is given
and declares to run, in place or before its completion; what that gives back is
followed. An entry given changeably to a function that declares nothing, or an
entry's own function that isn't const and declares nothing, can hand it on. A closure that is dispatched stays when it is awaited
in its full expression, or by a guard, in a function that runs to completion; a
join by another way can't be told, and needs ``DMibUnverified`` with the reason
beside it. What a member function declared so is held to is told below.

.. example-before
   using CKey = int;
   struct CItem { int m_nCount; int *m_pOwner; };
   extern CKey Key;
   extern int g_nTotal;
   extern CItem g_Last;

.. code-block:: c++

  void fg_Count(DMibKeepsEntries TCMap<CKey, CItem> &_Items)
  {
    for (auto &Item : _Items)
      g_nTotal += Item.m_nCount; // fine: a number
    g_Last = *_Items.f_FindEqual(Key); // reported: copied out
    _Items[Key]; // reported: it can add one
  }

On an object declared so, a call of a member function that isn't const and declares
nothing of the entries is reported, whether its body is seen or not: a function of the
object's class, or of any base of it, also one that is no container, which can have a way
to the entries by a cast, a template argument or an override. One that keeps the entries
declares ``DMibKeepsEntries``. A function that declares that it keeps the entries, gives or
adds one, is held to it in its own body for what it calls on its own object: one that
removes, one that adds where that isn't declared, and one that isn't const and declares
nothing are reported there, and so is assigning the object as a whole, moving from it or
ending it. In that body ``this`` is followed as a parameter declared so is, also by what a
function gives that is called on it or given it and returns a pointer or reference to a
class of its line that isn't const. What a call on it gives that isn't it, an entry, an
iterator or a view, isn't followed there (``f_GetIterator().f_Remove()`` isn't reported in
the body, but is from outside). Where the object only goes out of sight, given to a
constructor or another function or stored elsewhere, it isn't reported there. A function
that gives its object away (``return {fg_Move(*this)};``) keeps no entries, also one called
on an rvalue: it is declared ``DMibRemovesEntries``. One that does either, by what it is
called on, an operator with an explicit object parameter that takes the entries out of an
rvalue only, is declared ``DMibKeepsEntriesIf(Condition)``: in each instantiation where the
constant condition is true it is as one declared ``DMibKeepsEntries``, held to it in its own
body too, and where it is false as one that declares nothing, which is reported at a call on
an object that is kept. (Of an actor's collection, an operator that declares nothing isn't
reported, ``mp_Set | x``, and so not one whose condition is false.) The conditional word on
a later declaration only, or there with another condition, is reported where it is written,
and credits nothing; a condition that isn't constant doesn't compile.
Two words that can't both be true are reported on the declaration that has them, and neither
is credited: ``DMibRemovesEntries`` with ``DMibKeepsEntries``, ``DMibKeepsEntriesIf`` or
``DMibAddsEntry``, ``DMibAddsEntry`` with either word that keeps, and
``DMibKeepsEntriesIf`` twice. A call is then judged as one that can remove, or as one of a
function that declares nothing. ``DMibGivesEntry`` with ``DMibRemovesEntries`` is no misuse:
the call removes.
``fg_Forward<tf_CThis>(_This)`` and ``static_cast<tf_CThis &&>(_This)`` are the object.

The options' lists name the functions of a container's own class, and are a declaration of
it: such a function without a word is held to it in its own body too. ``f_GetIterator`` of
a class that is derived from a container declares nothing until it has a word.

A const member function keeps
entries unless declared otherwise; a non-const one that neither a declaration nor
a list classifies needs authority, also on a listed container (declare it or
list it). A helper declares what it does to what a
parameter (on a member function: its object) designates:
``DMibEndsArgument``, ``DMibMovesFromArgument``, ``DMibConstructsInPlace``; its
body isn't judged for that, each call is. ``DMibFreshStorage`` on a function: its
result is storage that holds no object yet. ``DMibReplacesHeldValue`` on a member
function: it ends or replaces a value its object holds by value (an optional's,
an array's or a storage's reset); called on a class that is no container and
holds a holder by value (not through a pointer), it ends that holder at the call,
with its body here or not. It says nothing of what the function gives: one whose
result is the value now held declares ``DMibReturnsPart()`` too, and its body is
verified against that. For a class that can't be annotated the names
``f_Reset``, ``f_Clear``, ``f_CreateNew``, ``reset``, ``clear``, ``f_Detach``,
``release`` and ``emplace`` say the same. The replacement is seen only by
declaration: an undeclared member function that replaces what its object holds
isn't reported, at its call or in its body (a class template's own body acts on
its own storage). An assignment, an explicit destructor call and a placement
new are events by their kind, with no declaration.

``DMibEndReadsNothing`` on a destructor: it reads nothing through the pointers,
references and views of its object. Where a view is kept in an object that ends
after what it views, such a destructor is taken as one that is defaulted; one
that is written and declares nothing can read it, whatever its body does, which
isn't looked at there. It is written on the first declaration; on a later one
only, it credits nothing. The word is of one body: of an object that is reached
through a pointer or an owner, a virtual destructor's isn't believed unless the
class is ``final``, since the object can be of a derived class whose destructor
reads. The body is held to it where it is defined: the object's address may be
compared, a pointer member tested, compared and given another value, and a member
that can refer to nothing used in any way; everything else done with the object
or such a member (read or written through, ended, given to a call, copied,
captured) is reported there. An array of bytes and a member of a union beside one
that can refer can hold an address: they may only be given another value. A
number may be used, but nothing in the body may make a pointer of one. It
covers that destructor's own body: the ends of the members and bases are asked as
before, each by its own destructor. A destructor that reaches its own object
through something else, a global that points to it, is believed: nothing in its
body names the object. So is one that gives the address of a number to a function
that copies it into a pointer (``__builtin_memcpy(&pObject, &m_Address, 8)``):
nothing there makes a pointer of a number.

Unlinking is declared too. A parameter declared ``DMibUnlinksEntry`` (an
intrusive list's linking functions, insert and insert after; ``EntryUnlinkingMethods``
for lists that can't be annotated) unlinks what it is given from whatever list it is
in. Given an entry of a ``DMibActorEntries`` collection that is an intrusive
collection (its class is declared ``DMibIntrusiveCollection``), the call is that
collection's removal, judged by the caller's authority: the example below. So
is linking an entry of a collection that owns its nodes into another collection
of its own kind (two ``TCLinkedList``: the function unlinks the node from
whichever it is in). A list declared ``DMibActorEntriesOf`` such a collection
doesn't change that: an entry linked into it is out of the collection. A
collection that owns its entries (a map, a pool) keeps an entry that is linked
into a list of another kind: that list then holds a view of the entry, and is
reported when it isn't declared ``DMibActorEntriesOf`` of the collection
(section 11): "'mp_Idle' is given an entry of 'mp_Pool' but isn't declared
DMibActorEntriesOf(mp_Pool)". A parameter of the
function (by reference or pointer) given to it must be declared
``DMibUnlinksEntry`` itself, so that its callers are judged in turn; else it is
reported there. A parameter declared ``DMibActorEntriesOf(Member)`` needs no
such declaration: it is an entry of that member of the own object, as is what a
member function's result or a pointer member declared so gives. An entry linked
again by a function of the collection object it was taken from, or of a member
of the same object declared ``DMibActorEntriesOf`` that collection (its entries
are the collection's), stays in it: no removal.

.. example-before
   namespace NDocLink
   {
     template <typename t_CValue>
     struct DMibIntrusiveCollection TCLinkedList
     {
       DMibGivesEntry t_CValue &f_GetFirst();
       DMibGivesEntry t_CValue &f_GetLast();
       DMibAddsEntry t_CValue &f_InsertAfter(DMibUnlinksEntry t_CValue *_pEntry, t_CValue &_After);
     };
   }
   struct CConnection
   {
   };
   struct CApp : CDistributedAppActor
   {
     DMibActorEntries(Destroy) NDocLink::TCLinkedList<CConnection> mp_Connections;
     NDocLink::TCLinkedList<CConnection> mp_Idle;

.. example-after
   };

.. code-block:: c++

  void f_Retire()
  {
    mp_Idle.f_InsertAfter(&mp_Connections.f_GetFirst(), mp_Idle.f_GetFirst()); // warning: removed from mp_Connections
    mp_Connections.f_InsertAfter(&mp_Connections.f_GetLast(), mp_Connections.f_GetFirst()); // fine: within the same list
  }
  void f_Park(CConnection *_pConnection)
  {
    mp_Idle.f_InsertAfter(_pConnection, mp_Idle.f_GetFirst()); // warning: '_pConnection' isn't declared DMibUnlinksEntry
  }
  void f_ParkDeclared(DMibUnlinksEntry CConnection *_pConnection)
  {
    mp_Idle.f_InsertAfter(_pConnection, mp_Idle.f_GetFirst()); // fine: its callers are judged
  }

The options' lists (section 13, :doc:`/clang-tidy/MalterlibOptionsFile`:
`RemovingMethods`, `IteratorMethods`, `EntryGivingMethods`, `EntryAddingMethods`, `EntryUnlinkingMethods`,
`FreshKeyFunctions`, `NodeStableContainers`, `OwnerTypes`) describe code that
can't be annotated; a declaration and a list entry that disagree on removing are
a configuration error, reported at the declaration.

8. Dropping the annotation
~~~~~~~~~~~~~~~~~~~~~~~~~~

A function declared ``DMibDropsAnnotation`` (``fg_Unannotated``, an identity
function) hands the collection on without its annotation: given to it as an
argument, an initializer, a return or a capture, it isn't reported, and what is
done through its result isn't judged. On a holder it means nothing.

.. example-before
   void fg_Take(TCMap<CStr, int> &_Items);
   struct CApp : CDistributedAppActor
   {
     DMibActorEntries(Destroy) TCMap<CStr, int> mp_Items;

.. example-after
   };

.. code-block:: c++

  void f_Give()
  {
    fg_Take(mp_Items); // warning: '_Items' doesn't declare it DMibActorEntries
    fg_Take(fg_Unannotated(mp_Items)); // fine: dropped explicitly
  }

9. DMibActorEntryCleared at each removal
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``DMibActorEntryCleared(Member)`` on a pointer member says it holds null or an
entry of ``Member``, one member: a second one on the same pointer is reported,
and only the first is judged. ``Member`` is the object's own collection: one that
is a reference is reported, as what removes from the collection it names doesn't
know the pointer. Every removal from ``Member``, with or without
``DMibActorEntries``, has the pointer of the same object set to null on every
way to it with nothing between that can set it again, or on every way from it
before anything can read it. A chain of assignments (``m_pA = m_pB = nullptr``)
sets both, and another value put there after the removal that is set to null
again before anything reads it doesn't matter. A test of the pointer for null
settles its way, and so does one against the removed entry, unless the variable
the entry is removed by is pointed elsewhere between the two, and the end of the
object that holds the pointer. Of a removal that is given several entries (by
pointers, references or iterators) the test must be against each of them, by
variables; of one that unlinks an entry (``DMibUnlinksEntry``) against that one,
not the place it goes to. In a collection that isn't node-stable (one the options
file lists as a buffer, not in ``NodeStableContainers``) a removal or an insertion
can move every entry, so only a test for null settles a way. After the removal that holds of a test that only
guards the clearing (``if (m_p) m_p = nullptr;``); any other test of the pointer
there reads it (``bool b = m_p != nullptr;``). Else the removal is reported, naming the pointer.
A removal in a closure that runs where it is called is judged by what lies
around each of its runs. Between, any call but the collection's own functions,
its iterators', an owner's access and moves disturbs. (An iterator's function,
its making and its end are the collection's own code only where neither the
iterator nor what it is given can lead to the pointer by its type: untyped
storage, a function, a closure, a reference to the object or to such a pointer
can. What the collection stores isn't followed from its iterator.) So do a
suspension, a default member initializer that has side effects, and a store
into what isn't a local (a number member outside a union doesn't). A
construction disturbs unless it runs no written code: a trivial one, or one the
compiler makes of only such ones, where no initializer, also of an element that
a list leaves out, calls, stores or makes a temporary with a destructor that
isn't trivial. After the removal a construction also disturbs when what it is
made of can read the pointer: an initializer that loads anything but a variable,
another member or a number, or a copy of what can hold the pointer. The
constructor and destructor on their own object are exempt.

A removal is also:

- ``Member`` ended, moved out, assigned, exchanged or made again, also given
  to a parameter declared to end it, move from it or make an object in it
  (``std::destroy_at``);
- what holds both ``Member`` and the pointer moved out (the source's pointer
  stays), or assigned or exchanged memberwise (the pointer is given another
  value, so only a clearing after it counts);
- every place where a changeable reference, pointer, iterator or view of
  ``Member`` leaves the body's sight. That is: given to a parameter (also one
  declared ``DMibActorEntries`` or of a phase function), stored, returned,
  captured by a closure that leaves, given to a function the container
  doesn't declare or the lists don't name, or a pointer to the member formed.

What holds both ended, made again, or swapped as a whole takes the pointer
along with the entries, so it isn't a removal. A swap of the two ``Member``
collections alone is a removal on both sides. A closure called in place and
``fg_Unannotated`` are no boundary.

10. DMibActorEntryCleared: stores, reads and the class
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

10.1. At each store. What is put in the pointer is checked as for a pointer
declared ``DMibActorEntriesOf(Member)`` (section 11). It must also have been looked up
in the same synchronous step as the store: an entry looked up before a
suspension may have been removed during it.

10.2. At each read. What is read from the pointer is an entry of ``Member``
where it is read. Kept across a suspension, it is reported by
malterlib-coroutine-actor-reference, as any pointer into the actor's data.

10.3. The class. A class that declares such a pointer has each copy and move
constructor and assignment deleted or written. A defaulted or implicit one is
reported, at it or at the class: a copy's pointer would point into the
source's member, which is cleared with the source's entries only.

10.4. Misuses, each reported at the declaration and crediting nothing: on
anything but a non-static, non-``mutable`` pointer member; when the class
itself declares no one non-static data member named so; when the pointer's
type doesn't point to an element of it; together with ``DMibActorEntriesOf`` or
``DMibStaticStorage``; on a ``Member`` that isn't a listed container.

A pointer declared in an anonymous struct or union of the class names a member
of the class around it, as a member of that class: it is credited, the class
rule (10.3) is the class's (the anonymous union's own implicit operations are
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

11. DMibActorEntriesOf
~~~~~~~~~~~~~~~~~~~~~~

``DMibActorEntriesOf(Member)`` says that a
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

11.1. Where. On members, and on parameters and results of member functions.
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

11.2. What may be put in it. Only these, besides what the shared section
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
declared to keep it is trusted. On a reference or pointer to an object that
isn't const and can hold a closure, it is the declaration that lets a local
holder be given to the function: what the object holds isn't handed on. Each
call in the body that is given it is judged as for a local holder: calling its
member functions, running what it holds, comparing and reading it are fine.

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

11.3. Where it is asked: an assignment or initialization of an annotated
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

11.4. Its member functions. A non-const member function of an annotated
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

11.5. The credits. The entry credits, a lookup's result, an iterator or handle
of ``Member``, a range-for element, and a lookup kept in a local that a closure
given to a ``DMibRunsGivenFunctionInPlace`` parameter uses, have no condition
on what is called between the lookup and the store. Every removal outside
``Member``'s phases is reported by the collection rule where it is made, in whatever translation
unit.

The in-place credit, a declared owner's iterator or handle, and a range-for
element require two more things of the function, with its in-place closures:

- it is not one where the collection rule accepts a removal from ``Member``: a function of its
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

12. When a function isn't analysed
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Where the rule can't analyse a function, it says so, at the function: "'f' is
not analysed by the malterlib checks because it uses <reason>; nothing in it is
verified or credited (DMibActorEntries)". The parenthesis lists the annotations
whose rules the function isn't analysed for. The reasons that a programmer can
meet are the checks' general refusals:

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

13. Options
~~~~~~~~~~~

.. option:: RemovingMethods

   Semicolon-separated list of member functions that remove entries. A
   trailing `*` matches any end. Built in are those of the standard library, `erase;clear;pop_back;pop_front;swap;extract;resize;erase_after;remove;remove_if;unique;assign;splice;splice_after`, and the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds Malterlib's, like `f_Remove*` and `f_Clear*`.

.. option:: IteratorMethods

   Semicolon-separated list of member functions that give an iterator, whose
   removing member functions remove entries. Built in are `begin;end;rbegin;rend`, and the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds `f_GetIterator*`.

.. option:: FreshKeyFunctions

   Semicolon-separated list of functions that make a key that no other entry
   of a collection has. None are built in; the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds `fg_RandomID` and `fg_FastRandomID`.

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

   With the option on, a local of the function (a variable that ends with
   its scope, a parameter by value) is checked by the same rule in its own
   body (local lifetime): what refers to it (its address, a reference to it
   or to a part of it, what a call gives back of it by its declaration, a
   closure that captures it by reference, an object that keeps it) is
   reported where it is held so that it can be read after the local ended.
   That is outside the function's own storage (a member, a global, what a
   parameter refers to or a pointer points to, what a shared or weak owner
   owns, which others may own too, what a unique owner reached through a
   member or a parameter owns, a capture of a closure that leaves; what a
   local unique owner owns that it keeps to its scope's end is the local's),
   returned, or a local of the function declared in a scope
   that encloses the viewed local's (``p = &Local;`` with ``p`` declared
   outside the block of ``Local``). A local declared in the same scope,
   before or after it, or in an inner one ends no later: only its
   destructor runs after a local declared after it ends. A pointer to a part
   of an object stored into a part of that same object keeps nothing beyond
   it. The result of a member function that doesn't declare where it comes
   from designates its object (``&Local.f_Get()`` refers to ``Local``; a
   store through ``Map[Key]`` is a store into ``Map``). A copy of a holder
   (an object copied or moved whole) carries what it holds. A closure of a
   coroutine given to the cleanup of an async destroy whose awaiter is
   awaited is run and awaited when the scope ends: it doesn't leave. A
   call's result by value that can't carry a view (a number, an
   enumeration, a class holding none, by the type the call is instantiated
   with) designates nothing, whatever the callee declares of its parameters
   (``fg_Min(NewLen, CurrentLength)``), and an argument of such a type given
   by value is never given back; a pointer by value given of a reference to
   a pointer of that type (``fg_Min(pA, pB)``) is what that pointer points
   to. A local owner whose ownership leaves before its scope ends
   (``DMibReleasesOwned``) doesn't end what it owned.

   A temporary ends with its full expression, and a view of it, or of a part of
   it held by value, is reported as a local's is where it is returned, stored
   outside the function's own storage, given to what keeps it, or held by a
   local that can be read after that expression: ``g_p =
   fg_Part(fg_Make());``, ``char const *pStr = fg_GetName().f_GetStr();``,
   ``CIterator i = fg_MakeList().begin();``, ``CKeeper Keeper{CObject()};``.
   One that a variable extends (a reference bound to it or to a member of it, a
   reference member of an aggregate made in braces) ends with that variable:
   ``CObject const &r = fg_Make(); return &r.m_Member;`` is reported. In the
   initializer of a range-based ``for``'s range every temporary lives to the
   loop's end from C++23 on; before that only the one the range is bound to
   does. A temporary that a default argument makes ends with the expression of
   the call. A view is what the function forms: the temporary's address, or
   what a call gives back of it by its declaration (``DMibReturnsPart()``);
   what a member function of it gives that doesn't declare where that comes
   from is no view of it. Not reported either: what it only points to or owns, a
   copy of a part of it, a shared owner (its copies keep what it owns), and a
   function object, or a value given by rvalue reference, given to what keeps
   it, which takes its value; nor a pointer or reference to a string (an owner
   of characters of ``OwnerTypes``, ``sharedbuffer``) that the temporary has
   none of, what a class that only refers to a value gives of that
   (``fg_Comment(Value.f_Yaml())``): only of a class that is seen whole and owns
   nothing (no destructor that does anything, no virtual function, no call
   operator, no storage, no pointer to a string or to what isn't seen), made of
   what is known to live on. The array behind a ``std::initializer_list`` that
   is copied, and a temporary used in a closure that is run by its name, aren't
   followed.

   The initializer of a variable, a default argument and a default member
   initializer are judged as a function's body is: ``int const *g_p = [] { int
   Local = 1; return &Local; }();`` is reported. A temporary that a default
   argument gives its parameter a view of ends with the call.

   An Objective-C method and a block are judged as a function and a closure
   are, their parameters to const and their locals. A message send is a call of
   the method that it names: an argument is kept or given back as that method's
   declaration says, in the interface, a category, a protocol or a method that
   it overrides (``- (void)keep:(int const &) DMibKeepsArgument _r;``), and a
   property keeps what it is set to. What a block captures leaves with it, a
   view of a local that it has a copy of too, unless the block is called where
   it is written, given to a parameter that is declared to run it in place (of a
   system header ``noescape`` says so), or held by locals of which nothing else
   is done. A block has a copy of its own of each variable that it captures, as
   a closure that captures it by value: the variable isn't kept, and of a shared
   owner the copy holds a share. Of a variable that is a reference it has the
   reference, and of one that a closure around the block captured by reference
   the variable itself. What a ``__block`` variable holds leaves with the block,
   the variable itself and what it owns is the block's. A block that is the value
   of a statement expression, or that a closure in place returns, is given on
   where that is.

   With the option on, what a function RETURNS of such a parameter (a
   reference or pointer to it or to a part of it, through any chain the body
   follows, or an object that holds it) is given back as declared when the
   parameter is declared ``DMibReturnsPart()`` or ``DMibForwardsArgument``
   (the same for this rule: the result designates what the argument does,
   whether it is a part of the argument or contains it), or the function is
   a move or forward (the standard
   ones, ``MoveFunctions``, ``ForwardFunctions``: those need no annotation);
   without that it is reported as returned, the answer being
   ``DMibReturnsPart()`` on the parameter. A copy returned by value returns
   nothing of it. Stored, it still needs ``DMibKeepsArgument``.

   A function that ``MoveFunctions`` or ``ForwardFunctions`` lists is held to
   that where it is defined, at the default options too: a free function of one
   parameter may only have static assertions, names of types,
   using-declarations, empty statements and one ``return`` of its parameter
   through casts to a reference or a pointer, or through a call of another
   listed function. A template is judged by its instantiations, each unit's
   own, and reported once, naming one that does more; one that an ``extern
   template`` declares isn't instantiated in the unit: its callers there believe
   the list, and it is reported in the unit that defines the instantiation, not
   in this one, also with the template's body in sight. Its callers, also in the
   coroutine checks and ``malterlib-actor-dispatch-this``, take it for a cast
   whether its body is in sight or not.

   A result by value of a call given an argument at a parameter declared
   ``DMibReturnsPart()`` or ``DMibForwardsArgument`` (or of the object form,
   the object) contains it or holds a view of it: the result object keeps
   the argument (of a reference or pointer, what it designates; of an object
   by value, what that object designates, a closure what it captures). A
   temporary result used within the full expression keeps it no longer; a
   local holder is judged by what is done with it; stored, returned or given
   to a keeping parameter, the argument is kept there. The holder keeps
   it local while it is only called on, compared, read, swapped with another
   local that does, or given to a parameter that runs it in place or is
   declared ``DMibNotGivenBack``, and ends before what the argument refers to;
   given to any other parameter, to const too, what it holds can be taken out. A closure given so
   doesn't leave by that alone: ``fg_GetLambdaExpression([&] { ... })`` used
   in the assertion's full expression keeps nothing. A result awaited
   (``auto Scope = co_await fg_OnResume([&] { ... });``) is followed into
   the value the ``co_await`` gives by declarations only: the promise's
   ``await_transform`` declared ``DMibForwardsArgument`` (or
   ``DMibReturnsPart()``), an ``operator co_await`` and the awaiter's
   ``await_resume`` declared ``DMibReturnsPart()`` in the object form (an
   ``await_resume`` giving ``void`` gives nothing); the awaited value then
   holds the closure, and is judged as any holder. Otherwise the closure
   leaves.

   At the caller the same declarations decide what a call gives back, no
   body read: the result of a call refers to an argument given to a
   parameter by reference or pointer to const only when that parameter is
   declared ``DMibReturnsPart()`` (or the callee is a move or forward); then
   the result is followed as the argument: reading through it is free,
   keeping it keeps the argument (of the caller's own parameter its own case
   above; of a local that ends with its scope, reported at the caller). Of
   any other such parameter, declared ``DMibKeepsArgument`` or not, the
   result is not the argument, whatever its type can refer to. The object a
   member function declared ``DMibReturnsPart()`` (the object form) is
   called on is given back by the same path (``g_p = &Local.f_Part();``
   keeps the local). A callee that declares where its result comes from
   (the object form, a parameter declared ``DMibReturnsPart()`` or
   ``DMibForwardsArgument``), whose body is verified against that, gives
   back nothing of an argument it doesn't name, of any parameter type: a
   map's key, forwarded or converted (``&Map.f_Get(CKey(_pName))``), or the
   object of a function that names only a parameter.

   A call through a value, a function pointer, a pointer to member function
   or a block, names no function, and a type carries no such declaration: its
   result designates nothing it was given. So a function whose declaration
   carries what its callers rely on (``DMibReturnsPart()``,
   ``DMibReturnsReachable()``, ``DMibReturnsPartOrStatic()``,
   ``DMibForwardsArgument``, ``DMibKeepsArgument``, ``DMibKeepsGivenFunction`` and the ``DMibRunsGivenFunction`` family, on it or
   on a parameter) loses it when converted to a plain function pointer or a
   pointer to member function, or bound to a type-erased callable, and that is
   reported at the conversion as every lost annotation is, unless the
   receiving declaration (a parameter) carries the same annotation or the
   conversion goes through a function declared ``DMibDropsAnnotation``
   (``fg_Unannotated``); a function with no such declaration needs nothing.
   The parameters written in a function pointer's own declaration (a
   variable, data member or alias of pointer-to-function or
   pointer-to-member-function type) carry the parameter annotations,
   parameter by parameter: the conversion loses nothing when each annotation of
   the function's parameters is repeated on the same parameter there
   (``void (*m_fAlloc)(DMibKeepsArgument char const *_pFile, int _Line)``).
   A call through such a pointer reads only ``DMibKeepsArgument`` and
   ``DMibStaticStorage`` of them as a declared function's (an argument given to
   a parameter declared ``DMibKeepsArgument`` is kept), whatever else the
   function does. The pointer is the one the callee is read out of: a variable,
   a parameter or a data member, also through a reference, an element of an
   array or a pointer to it (of one declared ``auto`` what it is made of), and
   of a conditional each arm, through every cast. Where that declares nothing,
   the type that the value is written with is read: an alias, a function's
   result, a cast. The others, and any of
   them on the pointer itself, aren't read there, so such a function is called
   directly or handed on through ``fg_Unannotated``. A
   result annotation can't be written on a pointer: ``DMibReturnsPart()`` and
   the others on a variable are a misuse of their own (an attribute on the
   declarator would name the variable, not the function type, and clang's
   ``annotate`` can't be applied to a function type); such a function is
   converted only through the explicit drop.

   A parameter declared ``DMibKeepsArgument`` whose type names a template
   parameter (``T const &`` of a generic container) keeps, at the caller,
   only what a copy of its instantiated value can refer to (a pointer, a
   reference, a view of ``ViewTypes``, an iterator, or a class holding one):
   of ``TCContainer<CPlain>`` nothing; of ``TCContainer<CD const *>`` what
   the pointer points to: the caller's own parameter or a local whose address
   it is is then kept (reported at the caller). One written without a
   template parameter keeps the object its argument designates itself, and so
   does a ``T &`` that isn't to const (a guard's constructor,
   ``TCLock(DMibKeepsArgument t_CType &_ToLock)``), which isn't given to be
   copied.

   What is kept of a parameter is a part of it: the object itself, its
   subobjects held by value, and what an owner member of it owns (of a
   reference to a pointer, what the pointer points to); not what a raw
   pointer or reference member of it points to, nor what a pointer element
   of a container (a buffer owner) points to: the element is a part, what
   it points to isn't. Stored into what can't carry
   a view (a number, a ``bool``, an enumeration, a class holding none: by the
   type an assignment's left side is written as, or of what it designates),
   a value read out of or computed from it is a copy and keeps nothing,
   unless it is an address made an integer by a cast written there; the same
   of a local that ends with its scope (``o_Map[i] = nBatch;``, a count a
   call gives of it). A store into a part of a local of what designates a
   part of that local (through accessors that declare where their result
   comes from, which give that or null and nothing else) keeps nothing
   beyond it. The body of a closure in place is the function's: what it
   keeps of a parameter or a local of the function that it captures, is given
   or gives back is reported there, as the same code written in the function
   would be. A name bound to a part of a local is another name of that local:
   ``auto &[a, b] = Local``, the element of ``for (auto &Each : Local)``, a
   reference to an array, ``Local.*pMember``.
   Of two locals of one scope the one declared first ends last: a view of the
   later one that is put in it is reported when its end can read or run it, as
   told below for members, and it isn't taken out again on every way before
   the later one ends (another value is assigned to the same place, or a
   function declared ``DMibReplacesHeldValue`` is called on it). Of a local function
   object that is only given closures written in the function, or other such
   function objects, the end is that of
   what they capture: a captured reference or pointer is read by nothing there.
   Not where something that ends later can still call it, a scope guard whose
   closure captures it.
   What a closure captures by copy is a part of the closure and ends with it. A
   view of a part of such a copy that is put in the same copy is kept nowhere
   beyond it; put in another copy of the same closure it is reported when the
   end of that one can read it, since the order the copies end in isn't
   specified. Kept anywhere else, read out of the copy or copied with it, it is
   reported there. Where the closure itself is given to what can hold a copy of
   it longer (a function object that is assigned, a result), or the copy, a part
   of it or a pointer read out of it to a function or a constructor, the view is
   reported where it is put in the copy, unless that only looks at it (it takes
   it as const, and nothing it is given or gives back can refer to anything);
   and so is one in a copy whose members aren't followed (an owner, a class that
   writes a destructor) that is used otherwise too.
   Of two members of one object the order they are declared in
   decides, as it does of locals: the later one ends first, and a member of a
   derived class before those of its bases. A view of a member put in a member
   declared before it is reported when the end of that one can read or run it:
   a class around the view writes a destructor (what that reads isn't known: a
   guard, a function object) or keeps a callable by a parameter declared
   ``DMibKeepsArgument``; of an owner or a container, what it owns or its
   element does. Only what is on a way to a place that can hold the view is
   asked, not what is beside it: the key of a map, a text or a container of
   numbers next to the pointer. A pointer in a struct that writes no
   destructor, or in a container of pointers, is read by nothing at its end.
   Nor is one that is given another value before every way out of the function,
   an exception's and a suspension's too, when only a test, a number read
   through it or a call that just looks at it comes between: not a copy of the
   holder or the pointer, nor another name of the holder. A view that is put in
   an array or a container through a pointer that was stepped, indexed or offset
   is reported also where the same pointer takes it out again before every way
   out (known, a false report): which element that is at isn't told. It is
   reported where it is put there (``m_fOnChange = [&r = m_Data] { ... };``
   with ``m_fOnChange`` declared before ``m_Data``), in a member function, a
   constructor's initializer or body, a default member initializer, and
   through another path to the object (``_p->m_f = ... _p->m_Data``). A
   pointer, a reference or a trivially destroyed holder reads nothing at its
   end. A closure that captures ``this`` views the whole object, not a later
   member. Not reported: the order of two bases, and of the elements of one
   array. A closure that
   captures it keeps it only when it leaves: one called where it is written,
   kept in a local and only called there (also from a closure that is itself
   in place, also through its call operator named, ``f.operator ()(...)``;
   a local it is assigned to, ``fRecursive = fFind;`` with a local
   ``TCFunction fRecursive``, as a statement, is a local that holds it, whose
   uses decide alike), given to a parameter declared
   ``DMibRunsGivenFunctionInPlace``, or run by a scope exit when the scope
   ends doesn't; a coroutine closure leaves unless it is awaited to
   completion where it is called (called where written, or kept in a local
   whose every call's result is the operand of a ``co_await`` there, the
   calls from inside the body of another such closure included, which is
   decided over the function's local closures as one fixpoint: a closure
   called from inside one that leaves leaves too). A
   closure given to a parameter declared
   ``DMibRunsGivenFunctionBeforeCompletion`` (the function uses it only until
   the future it returns has completed) doesn't leave when the call's result
   is the operand of a ``co_await`` where it is made, or has a member function
   declared ``DMibWaitsForCompletion`` called on it in the same full expression
   (the member returns only after its object has completed, directly or
   through a member that gives a view of its object); stored, returned or
   dropped, or waited on in a later statement, it leaves. Only this rule reads
   that declaration, and the callee side of it is trusted, not verified. A closure given to a parameter
   declared ``DMibRunsGivenFunctionToCompletion`` (the function calls what it
   is given and, when that is a coroutine or gives a future, waits for it to
   finish before it returns: the test framework's ``f_ProcessAsyncCategory``)
   doesn't leave, whatever is done with the call's result: an ordinary
   closure is in place, a coroutine closure is finished when the function
   returns. That differs from ``DMibRunsGivenFunctionInPlace``, where a
   coroutine closure still leaves (its frame outlives the call), and from
   ``DMibRunsGivenFunctionBeforeCompletion``, which has a result to await; a
   parameter may carry this declaration beside
   ``DMibRunsGivenFunctionInPlace``. Every rule that asks whether a closure
   leaves reads these declarations in one place. The callee side is
   trusted too.

   A function object whose converting constructor is declared
   ``DMibKeepsArgument`` and that is made as a temporary and given to a
   keeping parameter of a local object (a vector's insert, a parameters
   object's constructor) is kept by that local, which ends no later than what
   the closure captures when it is declared after it. A free function with
   such a parameter whose result (a class by value) can hold a view gives the
   argument to the result: a result that is a temporary the same full
   expression consumes (given to a parameter that runs it in place, or
   discarded) ends with the expression. With this option the
   address of a closure given to a parameter by pointer or reference to const
   that isn't declared to keep it is a use that keeps nothing: the callee's
   body is checked not to keep it. With the option off nothing checks that, and
   the closure leaves. A closure given to a local closure's parameter of a declared
   function-object type that the local closure only tests and calls is in
   place. A lambda whose closure type only a template's type makes (an alias
   template, a default template argument, one a precompiled header
   instantiated) is analysed like the same body in a plain function: clang's
   parent map is given what lies within it.

   ``DMibKeepsArgument`` on a parameter of a constructor or a non-static
   member function means the object (the one constructed, the one it is
   called on) keeps the argument for as long as it lives. At the caller, an
   object in the function's own storage (a local, a temporary) keeps nothing
   beyond the function: reading through it is free, and what is done with
   that object is judged as done with the argument (stored, or a pointer
   read out of it stored: kept; returned: a returned part, answered by
   ``DMibReturnsPart()`` on the caller's parameter; given on: by the
   receiving declaration); the function's result object: returned; any other
   object (a member of ``this``, a global): kept there, when the parameter is
   a pointer. A local given to it by reference isn't told there: take what the
   object keeps by pointer. What such a function keeps outside its object no
   declaration tells its callers. A static or
   ``thread_local`` local variable never ends: what it keeps, a local given to
   its constructor by reference too, is kept beyond the call. A copy or move the
   compiler makes copies what the object designates. A closure given to such
   a parameter of an object that is a local variable (or a member or an array
   element of one, also named through a local reference or through a local
   pointer that is never changed) doesn't leave as long as it stays in that
   local. A use that isn't reachable from where the closure is given to the
   local (a swap before it) takes nothing of it out. It leaves when the local, a part of it, or what a call gives of it
   by its declaration is returned, thrown, moved, copied into anything but a
   local that ends no later, or kept by a call, when a call that is given the
   local by a member function or a swap is given something outside the
   function by a reference or pointer that isn't to const, and when any of that is done
   through another name of it (a reference, a pointer, a structured binding,
   the parameter of a closure of the function that is given it); of the object
   of a const member function too, which can write what it holds into what it
   is given; and when it is given to a call that doesn't declare what it does
   with it, by a changeable reference or pointer, or to const, where what it
   holds can be copied out: a function, a constructor (what is made of it can
   use it as long as it lives), a call through a function pointer or a pointer
   to member. In a function that calls one that can return twice (``setjmp``)
   every use counts as reachable. A base of it, its bytes or its address as an
   integer is the local. What is called on it can hand what it holds to what
   it is given: a closure's parameters are followed; anything else that can
   hold it must be a local that stays, and point at nothing outside. Its
   address put into an object with a destructor or member functions of its own
   leaves by that object, also before anything is given to the local. It stays
   while it is only read, compared, called, swapped with a local that stays,
   or given to a parameter that runs it in place or is declared
   ``DMibNotGivenBack``. An array of pointers isn't what its elements point to. A
   pointer variable isn't the object it points to: a closure kept through a
   pointer to anything but a local leaves.

   A parameter of a FREE function declared ``DMibKeepsArgument`` and written
   without a template parameter keeps the argument itself, kept beyond the
   call where the caller can't see: a local given to it by address or by
   reference is reported at the call as ending before what keeps it (a result
   that holds it declares so with ``DMibReturnsPart()``, and is judged where
   it goes). A parameter written with a template parameter keeps what a copy
   of the value refers to.

   A parameter declared ``DMibResultHoldsCopyOfArgument`` says that the
   function's result holds the argument's VALUE, copied from an lvalue or moved
   from an rvalue, like the parameters object that a factory makes of a function
   it is given, and nothing of the argument object. The caller is judged by what
   the argument holds and how long the result lives: a closure over a local, or
   a view of one, given to such a factory is fine while the result, or the local
   made of it, stays in the function, and is reported where the result is kept
   beyond it, also where no local is made of it: a member of it that is stored
   (``g_fTask = fg_MakeParams([&] { ++nLocal; }).m_fTask;``), or the result
   given on to what can keep it, put into an aggregate or a container, or given
   by a closure that is called; a named function or a closure that captures
   nothing can go anywhere, and so can the result of a local that holds one. A
   pointer to new storage that holds the value is judged alike. The declaration
   speaks of its own argument only: a caller is judged for the other arguments,
   and for the object, as if it weren't there. In the function's own body the
   argument's address, or a reference to it, in the result is reported, and so
   are another parameter, or the object, that the result refers to and that
   nothing declares. ``DMibReturnsPart()`` is for a
   result that holds a view of the argument object. The declaration is a misuse
   on a lambda, on a coroutine and where the result can hold nothing, has to be
   the same on an override, and is lost at a conversion to a pointer that
   doesn't declare it.

   How often something is done with such a result, or how large the function is,
   changes no answer. A function in which what a result holds can't be followed
   to the end in a number of steps that grows with the function is reported
   once, as too large to verify, and what leaves beyond that isn't reported.

   The rule takes only a function or lambda with such a parameter, or one
   that calls a function that gives back or keeps what it is given; any other
   root (a variable's initializer) is neither judged nor refused for it.

   A boolean, like clang-tidy's (``true``, ``False``, ``1``...; another value
   is a configuration error, and the option stays off), set in the check
   options or in the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`),
   as ``KeptConstParameters`` or ``malterlib-actor-phase.KeptConstParameters``:
   a value of the check options takes the place of the one of the file.

.. option:: DebugPhaseRows

   A debug option of the collection rule.

   - `on`, the default: the rule reports.
   - `dump`, for the checks' tests: as `on`, and the lowering of each function
     of the main file printed.

   Its values are a closed set: the values of the rule's earlier
   implementations (`off`, `union`, `both`, `ungated`, `reasons`, `names`,
   `names-nolists`, `local`, `local-nolists`) are reported as removed, any
   other value (also `on` in another case, `Off`) as none of `on` and `dump`,
   each as a configuration error naming the value and the option, and the
   check runs as with `on`. It is read from the check options only: set in the
   Malterlib options file it is an option no check reads there, reported as
   such. The options `PhaseWorkBudget`, `PhasePlaceBudget` and
   `DebugBodilessHolders` of the earlier implementation are removed: a
   configuration that still sets one is reported as a configuration error
   naming the option, and the check runs as it does without it.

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
    void f_InArrayRead() // warning: an element of a local array isn't followed: a boundary
    {
      auto *pItems = &mp_Items;
      decltype(pItems) Aliases[] = {pItems};
      (void)Aliases[0];
    }
  };
