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
  ``this``.) Also a parameter of a static or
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
  it to a non-const reference or pointer, can clear it.
- A ``DMibActorEntries`` collection only loses entries in a function of its
  phases, on its own object, or in the constructor or destructor of its
  class (not in a lambda made there that can run after it returns, like a
  callback kept in a member, also one a default member initializer keeps, or a
  scope guard that is shared or whose value is moved away, nor a coroutine
  lambda, which goes on after it suspends; but one only called there, held in
  a local that is only called, given to what only calls it, ``fg_CallSafe``, or
  to a local scope guard, ``g_OnScopeExit / [this] { ... }`` or
  ``fg_OnScopeExit([this] { ... })``, is), or of a class derived from it, of the object being constructed or
  destroyed, also in what it holds by value, ``mp_State.m_Items`` (a default member initializer of another class, or the
  initializer of a variable, runs outside of any phase). What loses entries is a member function of ``RemovingMethods``, also
  through an iterator of ``IteratorMethods`` (also of a free ``begin``, and
  copies of the iterator, also assigned or moved ones, or chosen by a
  conditional; returning one, keeping it in another object, calling a member
  function of it through a pointer to it, or giving it to a function other
  than one of the standard library that doesn't call what it is given, like
  ``std::invoke``, lets that remove anywhere), taking a pointer to it as a non-const
  member,
  assigning the collection, also by name with ``operator=``, a member operator
  of it that can change it, ``mp_Items -= Other`` (not a const one, nor one
  whose explicit object is a reference to const or a copy, ``operator&(this
  CSet const &_Self, CSet const &_Other)``, nor a lookup or one that adds),
  any member function or operator that consumes it by its declaration, an
  explicit object parameter of rvalue-reference type or a ``&&``
  ref-qualifier, given it as an rvalue however the rvalue is made,
  ``static_cast<CMap &&>(mp_Items).f_Xor(Other)``, ``((CMap &&)mp_Items)``,
  ``fg_Move(mp_State).m_Items.f_Difference(Other)``, a destructive iterator
  or view, ``f_GetIteratorDestructive() &&``, ``f_Entries() &&``,
  calling a member
  function of it through a pointer to it, passing it on by
  a non-const reference, like to
  ``fg_Move`` (not as an lvalue to a constructor or an assignment operator of
  a listed container, ``auto Copy = mp_Items``, ``Out = mp_Items`` or a
  parameter by value, whose overload taking a non-const reference copies it:
  the lists' trust), or a non-const pointer or reference to it that does so (also
  what a function given it by a const reference gives back of it,
  ``const_cast<TCMap<int, int> &>(fg_Const(mp_Items)).f_Clear()``), also a
  const one that is cast to a non-const one, ``const_cast<TCMap<int, int>
  &>(Items)``, also by a C-style cast, ``(TCMap<int, int> &)Items``, also of
  what a pointer to const points to, ``const_cast<TCMap<int, int>
  &>(*pItems)``, also one a getter gives, ``*f_Items()``, also kept in a local,
  ``auto pItems = f_Items()``, like a flag, ``const_cast<bool &>(bStopping) = false``, also
  through a local pointer to const, ``*const_cast<bool *>(pStopping) =
  false`` or ``const_cast<bool &>(pStopping[0]) = false``, also a reference bound to what it points to, ``bool const &bAlias
  = *pStopping``, and copies of it, ``bool const *pCopy = pStopping``, also a
  reference to it, ``bool const *&pAlias = pStopping``, also as a
  value of a conditional or the last of a comma, ``bChoose ? pStopping :
  &bLocal``, where it still points there (one cast to a pointer that isn't const and kept is
  reported where it is cast), and of a collection,
  ``const_cast<TCMap<int, int> *>(pItems)->f_Clear()``, also through another
  const alias made of one, ``auto const &Second = First``, but not where it
  doesn't run, ``sizeof(...)`` (not
  its address given as a pointer to const, ``fg_Read(&mp_Items)`` of
  ``fg_Read(TCMap<int, int> const *_pItems)``), which
  keeps the object of what it was made from, also through a structured
  binding, a pointer it is assigned to, or a copy of a pointer to it that a
  lambda captured (a pointer, until a statement before the use points it
  elsewhere on every path). Templates are checked in their
  instantiations. With ``Owner``, a function may
  also remove an entry by a key that it made with a function of
  ``FreshKeyFunctions`` from the same collection of the same object, like
  ``fg_RandomID(mp_Downloads)``, and added the entry with (by a function of
  ``EntryAddingMethods``, given it for the key's parameter), also through
  unchanged copies of the key and in a lambda it made, like a cleanup. Of a
  collection reached through a pointer member (``mp_pCur->m_Owned``), the
  pointer must be unchanged between the key's making and the removal; where
  the unit takes that member's address other than to load or store it (also
  in a default member initializer, ``CState **mp_ppCur = &mp_pCur;``), a store
  of its type through what isn't known to be elsewhere, a non-const member
  function called on an object that can hold its address and a call given
  what can hold it may change it. Of a collection in an element of a listed
  collection by a constant key (``mp_Nodes[1].m_Owned``), the element is the
  same only when the keys are equal constants (compared as values, whatever
  their written form) and the outer collection isn't changed between (an add,
  a removal or a call that may change it ends that). The credit is
  proven by what flows into the key and the object and by their writes,
  never by the form of a capture: a pointer to the object the key was made
  through (``pThis = &This`` of ``auto &This = *m_pThis``), a copy of the own
  actor pointer (``[=, pThis = m_pThis]``), the key and the own actor pointer
  captured by reference (``g_OnScopeExit / [&] { pThis->mp_Downloads.f_Remove(
  DeleteID); }``) by closures that never write them and that the function
  doesn't write after, and a removal in a lambda the call made that runs
  after it returned (a ``g_ActorSubscription`` cleanup) are the same key
  and the same object; a member that is the own actor read on the own
  object is the same object across suspensions.
  Assigning an object that holds annotated collections or a phase flag
  replaces each of them, and is checked the same way, and so is moving it
  out, like ``CState Old = fg_Move(mp_State)``: an rvalue of it bound to a
  parameter of rvalue-reference type by the callee's declaration (a move
  constructor, a move assignment or any function's ``&&`` parameter), found
  by the holder's own walk with its addresses, also either of a conditional,
  ``fg_Move(bChoose ? mp_First : mp_Second)``, or through any number of local
  references to it, an rvalue-reference local, ``auto &&rState =
  fg_Move(mp_State)``, an accessor, ``fg_Move(fp_State())``, also through an
  owning pointer, ``fg_Move(*mp_pState)`` or ``fg_Move(*mp_pState.f_Get())``,
  or a local pointer to it, ``fg_Move(*pState)`` of ``auto *pState =
  &mp_State`` or of ``auto *pState = mp_pState.f_Get()``, which takes the
  phase flags it holds, also through an owning pointer (not what an
  rvalue-reference parameter refers to, which its caller gave to be moved
  from, judged at the caller); a local copy of it, ``auto Copy =
  mp_State``, has collections of its own (a copy by value of the holder:
  through a local owner of the ``shared``, ``weak`` or ``pointer`` kind of
  ``OwnerTypes``, ``auto pLocal = mp_pState``, also one assigned from another,
  a weak one locked, the object is the one the owner it was made from
  refers to, here the actor's own; a local ``unique`` owner, or one made in
  the function from a new object (a ``new`` expression, a function of
  ``ConstructionFunctions``), owns its own, where it is used only while
  nothing else may have given it a value on a way from its making there (a
  call given it by a changeable reference or pointer, an assignment, its
  address kept where it isn't followed); a shared, weak or ``pointer`` one
  set any other way, by a call's result, filled through an out-parameter, a
  by-value parameter, refers to what can't be told: it may be the actor's own
  state, so a removal through it is reported in every function); so is replacing or moving out
  an owning pointer, like ``mp_pState = nullptr`` of a
  ``TCSharedPointer<CState>`` (an owner of ``OwnerTypes`` of the ``shared`` or
  ``unique`` kind: a shared one may hold the last reference, so replacing it
  may destroy what it owns, reported as a removal; any other class holds only its by-value members, whatever
  its destructor does, so clearing a ``TCAutoClearPtr<CState>`` destroys
  nothing of the ``CState``), which destroys the collections and the phase
  flags of what it owns, but not a handle to an actor, and so is swapping, like
  ``std::swap(mp_State, Other)``, also ``std::ranges::swap``, also of an array
  of them,
  ``std::swap(mp_States, Empty)``, destroying it, ``mp_State.~CState()``, also
  ``std::destroy_at(&mp_State)``, making it again where it is, ``new
  (&mp_State) CState{}`` or ``std::construct_at(&mp_State)`` (whose other
  arguments are given to the construction it makes, as those of a function
  of ``ConstructionFunctions`` are), also
  a collection itself, ``mp_Items.~TCMap()``, and exchanging, like
  ``std::exchange(mp_State, CState{})``. A function of the standard library that calls
  what it is given, like ``std::async``, or an algorithm given a function
  object, can use an iterator it is given like that function. Pointing a
  pointer to it elsewhere, also through a reference to the pointer or a
  pointer to it, ``*ppItems = nullptr``, doesn't change it. A local pointer pointed elsewhere on
  every path is of something else, but not when it is pointed at what may
  still be the collection, like ``pItems = bChoose ? pItems : &Local``, also
through a copy of it kept before, nor
  when a jump can pass the assignment. An iterator made from an
  iterator, like ``iEntry.f_GetIterator()``, is of the same collection, and
  so is what an exchange of it returns, ``std::exchange(iEntry, {})``, one
  given to another object, ``CHolder Holder(iEntry)``, is kept there, where it
  can remove the entry, and a binding of a copy, ``auto [Items] = mp_State``,
  is of the copy. Clearing an owner of ``OwnerTypes`` that owns an object
  holding annotated collections, like ``mp_pState.f_Clear()`` or ``reset()``,
  or detaching what it owns, ``f_Detach()`` or ``release()``, removes their
  entries, like assigning it; a member function of the same name of another
  class that isn't const and whose body can't be seen,
  ``mp_State.f_CreateNew()`` of a ``TCOptional<CState>``, can replace what
  that class holds by value, so it removes the entries and overwrites the
  phase flags that holds, like assigning it, and nothing of what it only
  points to; one whose body can be seen is told by what it does. A hand-written owner is one where it is listed in
  ``OwnerTypes``, ``CRound149Owner=unique``: what it owns, also through its
  ``operator->``, is then removed by its ``f_Reset()``; one that isn't listed
  owns nothing that can be told.
  Generic code is exempt by how the holder entered it: what a template (a
  function template, a member function of a class template, a generic
  lambda's or a function object's call operator, a constructor) does to what
  it is given by a parameter, or as its object, whose declared type depends
  on the template's parameters and is made of the holder's class (``T &``,
  ``T *``, ``TCVector<T> &``, the object of ``TCMyOptional<T>``, at any depth
  of template arguments, ``TCStorage<TCSharedPointer<T>>``, the storage of a
  future's result; a closure written in a template's instantiation is made of
  what it captures, not its ``this``), reached
  along that type's own structure, isn't judged in it: each call of it given
  a view of the holder that can change it by such a parameter, at any depth
  (the object it is called on, an argument, a pointer to a pointer to the
  holder, an aggregate holding a pointer to it), with or without a body in the
  unit, is a
  change of the holder's collections at the call,
  ``mp_Optional.f_Emplace()``, ``std::ranges::destroy_at(&mp_State)``,
  ``g_Reset(mp_State)``; a listed container's own function is what its list
  says. What generic code reaches otherwise (a global, a pointer stored in a
  type that isn't the template's, ``_Registry.m_pState`` of a ``CRegistry &``,
  a parameter of a type that doesn't depend on the template's parameters) is
  judged in its body like any code. The code of the actor's own class or of
  the holder's own class, and a closure written in it, is never generic code:
  it is judged in its body. A call of code that isn't known, through a pointer
  to a function or a member function (unless it can only be one function: then
  a call of that function) or a virtual call that isn't final, gives away the
  holders it is given that can be changed, as the collection (the object of a
  virtual call as itself: what it holds was kept by a store judged where it
  was made); so does keeping a holder's address in memory, also a member of a
  local struct, or returning it by a reference or pointer that can change it
  (not the object a member function was called on, its caller's). A view
  captured by a closure (the collection's or a holder's address, the object
  a member function was called on, its `this` under any name, what the own
  object owns through a unique owner or a pointer) is followed into the
  closure's body, never a hand-out by itself: what the body does with it is
  judged there, by the body's place (in the phases of the function that made
  the closure; a removal outside them, or giving it to code that isn't known,
  is reported in the body). The capture is reported as a hand-out when the
  closure's body isn't analysed (refused, past the budget, or never
  instantiated). A call of
  a closure held in a local is a call of its body: what it returns is what its
  body returns of what it captured (its ``this``, its copies, what it refers
  to by reference). A call
  through a function wrapper (``std::function``, the framework's
  ``TCFunction``) is an indirect call (a stated limit): what the closure it
  holds returns isn't followed; the closure is judged where it is given to the
  wrapper. A holder
  the code names: its own, what a pointer parameter points to, what an owner
  of ``OwnerTypes`` owns, an element of a container whose elements hold
  collections the rule follows (``mp_Plain[1]``, ``*mp_Plain.f_FindEqual(1)``
  of a ``TCMap<int, CState>``: a holder wherever holders are judged, also given
  to generic code; of a class no list names, made with the holder's class, only
  when its layout can hold one: a data member, a base, an owner, an array, a
  pointer or reference to one, storage that can hold anything, a class
  declared only; a pointer of the
  ``pointer`` kind of ``OwnerTypes``, ``TCAutoClearPtr``, refers to one object
  it doesn't own: ending or clearing it removes nothing, and its ``*``, ``->``
  and listed accesses give the object it refers to, like a pointer member
  loaded, never the own object; an owner of any kind handed out whole, kept,
  given away or given to generic code, hands out what it refers to); one reached through a pointer loaded from
  memory and kept or returned was judged where its address was kept (given to
  generic code, to code that isn't known or to other code, it is judged at
  that call like a named one); an entry of a collection the rule follows
  (an inner collection of a nested annotated one, the stated limit) and the
  actor are no holders handed out so. An actor given whole to generic code: at the call,
  the members of the classes of its holders the callee is generic in; what
  generic code does to the whole actor (ending, destroying or deleting it) is
  judged on neither side (a stated limit: the framework's own lifetime of an
  actor, its deletion through the reference count), while a use of one of the
  actor's annotated members in it, ``_App.mp_Items.f_Clear()``, is judged in
  its body like in any function.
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
whose type holds or can refer to it; given to a free function it isn't
(a stated limit: a free function that keeps what it is given isn't seen); an object of the bound-call type outliving it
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
dangles, and the annotation vouches for the value only. The key exception of the pointer form of
``DMibActorEntriesOf`` is decided on the template as written: only the
argument given for a parameter its own ``value_type``, ``mapped_type`` or
``element_type`` is written as a pointer to. Annotated slots read through a
conditional are a load of each arm; a member of a declared owner is stepped
into alike through ``.`` and ``->``. A stated limit: a callee given a temporary bound call that keeps it
beyond the full expression. Every constructor clang makes, the inheriting
constructor of ``using Base::Base`` too, is verified for the members it
makes, reported at what declares it. The pointer form of
``DMibActorEntriesOf`` is a misuse, credited nowhere, on a collection that
holds copies of entries in its own storage, told by structure, never by a
template parameter's name: a template type argument of its class that is,
by value at the top level, the element type or related to it by
inheritance is a key, ``TCMap<CEntry, CEntry *>``, unless the class declares
that what it stores is a pointer to it (``value_type``, ``mapped_type`` or
``element_type``); a comparator or an allocator that mentions the element
type isn't one; and its fields and bases may hold no entry by value. A data member of a pointer form (a pointer or a reference, a collection of pointers) of a ``Member`` whose ``DMibActorEntries`` names ``Owner`` is a misuse too, credited nowhere: such a ``Member`` loses entries in normal operation, by the calls that added them, which leaves the pointer dangling; only the intrusive form, whose links unlink themselves (``DMibListLinkDS_*``), holds entries of it (a parameter or a result of a pointer form of it is, for now, as before). The entry credits (a lookup's result, an iterator or handle of ``Member``, a range-for element, a lookup kept in a local that a closure given to a ``DMibRunsGivenFunctionInPlace`` parameter uses) have no condition on what is called between the lookup and the store: every removal outside ``Member``'s phases is the phase rule's report where it is made, in whatever translation unit. The in-place credit, a declared owner's iterator or handle and a range-for element require that the function, with its in-place closures, is not one where the phase rule accepts a removal from ``Member`` (a function of its phases, a constructor or destructor of its class, a function that removes from it by its own fresh key), and that it gives no non-const view of the actor, of a holder of ``Member`` on its path or of ``Member`` to foreign code: a callee without a body declared in a system header, which no check verifies (a callee without a body that the checks own is compiled with them where its body is, which reports its removals there). A stated limit: a removal in a body the checks never compile, which a plain lookup kept in a local or an iterator dereferenced is credited across. The object and parameter forms of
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
  lambda is verified as a body of its own. An Objective-C block is a closure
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
  assumption that it isn't pointed elsewhere in the body), and a local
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
  of a class template are verified like any other. A report is made once for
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
judged as the base's, for ``DMibStaticStorage`` too. A range-for over an
annotated collection is accepted only when its loop variable holds by value
the stored ``T *`` (or ``T`` of the intrusive form), not a proxy. The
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
argument judged, also those past the parameters of a C-variadic one. The intrusive form (a
collection whose element type is ``T`` itself) is accepted only when the
collection's class is declared ``DMibIntrusiveCollection``, a class-level
axiom that it links the objects it
is given and never copies or owns them; otherwise the annotation is a misuse
reported at the declaration and credited nowhere (an owning container of
copies would otherwise pass for an intrusive one). A class-level annotation,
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
or a member initializer. The object a member function is called on is a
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
blocks and lambdas walked as in a function. ``DMibActorEntriesOf`` on a local
is a misuse (members, parameters and results of member functions only). The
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
the outer lambda is made, each non-mutable level resolved through the next. A
collection-shaped function result declared ``DMibActorEntriesOf`` is a
misuse at the declaration: collections are annotated as members only. A default argument is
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
Stated limit: linking an object into an intrusive collection through a link
member directly (``Other.m_Link.f_LinkAfter(&pEntry->m_Link)``), without
naming the collection, is not followed, like an entry carrying its links when
it is moved.
From a collection of ``T *`` annotated with the member only a stored ``T *``
is an entry (by the same predicate the credit uses); any other pointer or
reference to ``T`` it gives is a lookup, and a C-variadic accessor gives
nothing. A non-const member function of an annotated collection
must be an insert (a parameter declared a pointer or reference to the
element type itself, also a reference to such a pointer, given an argument,
each verified; an argument related to the element type by inheritance given
to a parameter of another type, a base, must be a proven entry but makes no
insert, ``f_AddCopyOf(CPlainBase const &)``), a removal (one of ``RemovingMethods``), or an accessor
(with a declared, callable const twin); any other, like ``f_Emplace(1)``,
could make entries of its own and is reported at the call. It may give back
nothing, a number, a ``T *``, a pointer or reference to ``T``,
or a reference to a slot that is loaded at once or assigned what is proven;
anything else it gives back (a view, a proxy, a pointer to a slot, an iterator
outside a range-for whose loop variable is by value) is reported at the call,
and so is an argument of the element type by value. A result that is a
non-const reference or pointer to the collection's own type, of
``operator=``, a compound assignment or a fluent member function, gives the
collection back and is judged as a use of it there. A const member function of
it is a read, also of a class with ``mutable`` members. The pointer form of
``DMibActorEntriesOf`` is a misuse at the declaration, credited nowhere, on a
collection whose class (bases included) has a const member function or
operator that gives a non-const SLOT, ``T *&`` or ``T **`` of the element type
(real collections give ``T *const &`` from their const members); nothing is
followed through it. Declaration-level misuse (of ``DMibReturnsPart`` and
``DMibActorEntriesOf``, the object form on what has no object, a member name
that names no member) is decided on the instantiation of a template by the
same rules as on a plain declaration, reported once at the written one. A class that declares a
``DMibActorEntriesOf`` member must have each copy and move constructor and
copy and move assignment it declares, every one of each kind, deleted or
user-provided (a copy's entries would be
the source's member's): an implicit one is reported at the class, a defaulted
one at its definition, in the class or out of line. Also reported: a non-const reference or pointer to an annotated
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
cast that removes const is followed only from a member that is const itself; a callee not
declared ``DMibKeepsArgument`` keeps nothing it is given; a collection made by
its default constructor is empty; what a constructor starts or gives ``this``
to isn't followed (its exemption covers its whole body); a pointer or owner
member isn't taken to be pointed elsewhere within a body; an entry moved by its
own move constructor carries its intrusive links with it; a member function of
the collection that destroys its entries isn't a removal from ``Member``.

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

A local pointer initialized or assigned the address of a collection, also
by ``std::addressof``, also through a cast or as either value of a
conditional, ``bMember ? pItems : &Local``, is followed (not the value a
constant condition doesn't select, ``(false ? mp_Items : Local).f_Clear()``),
and what a branch of an ``if constexpr`` that is discarded does
never runs, and so does what a constant condition never takes, ``if (false)``
or ``while (false)``, what comes after a return or a ``switch`` whose every case,
its ``default`` among them, returns, what a lambda made where code can't run does,
nor what isn't evaluated, like ``noexcept(Items.f_Clear())``; the ``default``
of a ``switch`` over each enumerator of an enum, and what follows one without
a ``default``, run, since an enum can hold a value no enumerator names,
also through a reference or iterator, and a pointer assigned the collection
on some paths, ``if (bActor) pItems = &mp_Items;``, is of it. Copies of an
iterator are followed however many there are. An iterator assigned another one on
every path is of what that one is of, also where it is returned, but one
assigned a conditional that can keep it, ``iEntry = bKeep ? iEntry :
iOther``, is still of the collection. A pointer to a collection put in an element of a local array,
``decltype(pItems) Aliases[] = {pItems}``, holds its value there: a read of
that element, ``Aliases[0]``, or of one whose index isn't a constant, is an
alias of the collection, and the array given or kept whole, like given to a
function, can change it, reported where the pointer is put in it; put in a
member of a record, or in a list of another kind, it is reported there when
what holds it is written, given or kept (by the shared forward walk), as the
address of the collection put there, ``{&mp_Items}``, is.

Nothing is reported in a translation unit with an error that stops it from
compiling: its control flow isn't built, and what the errors leave can't be
relied on.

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

``DMibNotGivenBack`` on a parameter says that the function never gives back
what it is given there: what it returns, by pointer, reference, view, iterator
or handle, is never that argument, a part of it, nor what is reached through
it, and it stores none of those where they can be read after the call (a
member, a global, the heap, an out parameter, a parameter declared
``DMibKeepsArgument``). It is verified in the annotated function's own body, at
each return and at each such store, and reported there; a callee given only a
view to const that isn't declared to keep it is trusted. A lookup whose key
parameter is declared so is credited where it is called: a key that holds or
points to an element doesn't make what the lookup gives unproven as an entry
of the collection.

.. code-block:: c++

  struct CHint { CEntry *m_pEntry = nullptr; };
  CEntry *f_FindHinted(DMibNotGivenBack CHint const &_Hint)
  {
    return _Hint.m_pEntry; // reported: what it returns is reached through _Hint
  }
  template <typename tf_CKey>
  CEntry *f_FindEqual(DMibNotGivenBack tf_CKey &&_Key); // fine where its body only compares _Key

``DMibActorEntryCleared(Member)`` on a pointer member says that it holds null
or an entry of ``Member``, a collection member of the same class that may lose
entries at any time, because every removal from ``Member`` clears the pointer
in the same synchronous step when it pointed to the removed entry. ``Member``
needs no ``DMibActorEntries``; if it has one, its phases still apply to the
rest. The name is provisional.

Every removal from ``Member`` that the phase rule above finds (a removing
member function, an iterator's removal, an assignment, a move out, a swap, a
change of what holds it), on any object and in any function, lambda or
coroutine but the constructor and destructor of its class acting on their
object, is checked: the pointer of the same object must be set to null with
nothing in between that can suspend, call other code, write memory or end an
object whose destructor isn't trivial, either before the removal on every way
to it or after it on every way out of it. The removal is of the object's
``Member`` also where the removing function is one ``Member``'s class
inherits (``TCSet`` and ``TCMapWithPool`` remove by ``TCMap``'s functions).
Constructing or ending an object of ``Member``'s own class, a class it
derives from, or its element type (the temporary of ``Member = {}``, an
element given to an insertion, ``m_Items.f_Insert(CEntry{})``) runs the
collection's own code and is no disturbance, nor is a move or forward
function (``fg_Move(Local)``), nor a function of ``Member``'s class called on
the same object's ``Member`` that no list names as removing and that is
given no callable, a lookup (``if (auto *p = I.m_Listen.f_FindEqual(Key))
I.m_Listen.f_Remove(p);`` after the clearing), also its ``operator[]`` and
``operator()``, a lookup or an insertion (``I.m_Listen[Key]``), whose code is
the collection's, trusted by the lists; nor a store into a member of a number
or enumeration type, also of an element a lookup gives
(``I.m_Listen[Key].m_Value = 1``), but not of a union that holds the
pointer, which writes the pointer's storage; and setting
another pointer
declared of the same ``Member`` on the same object to null is that pointer's
own clearing: two pointers cleared one after the other around one removal are
each cleared. Where the object that holds both ends as a whole (destroyed,
``std::destroy_at``, made again where it is by ``std::construct_at`` or
placement ``new``, or by what an owning pointer of it does), there is no
removal. A removal of one entry, given its
pointer or a reference to it held in a local that isn't changed in between,
may instead come after a test that the pointer isn't that entry (``==`` on the
way where it is false, ``!=`` where it is true). Anything else is reported at
the removal, also a removal the walk finds but no call or construction of
analysed code carries (a pointer to the member formed, code that isn't
analysed). A test kept in a local and checked after the removal, a removal by
key after a test of what the key finds, and a clearing done by a function the
removing body calls are not recognized and are reported.

What is put in the pointer is checked as for a pointer declared
``DMibActorEntriesOf(Member)``, and must also have been looked up in the same
synchronous step as the store: an entry looked up before a suspension may have
been removed during it. What is read from the pointer is an entry of
``Member`` where it is read; kept across a suspension it is reported by
malterlib-coroutine-actor-reference, as any pointer into the actor's data.

A class that declares such a pointer has each copy and move constructor and
assignment deleted or written, as for ``DMibActorEntriesOf``: a defaulted or
implicit one is reported (at it, or at the class), since a copy's pointer
would point into the source's member, cleared with the source's entries only.

The declaration is reported, and credits nothing, on anything but a non-static,
non-``mutable`` pointer member, when the class itself declares no one
non-static data member named so, when the pointer's type doesn't point to an
element of it, and together with ``DMibActorEntriesOf`` or
``DMibStaticStorage``.

.. code-block:: c++

  struct CInternal : CActorInternal
  {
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

Every view followed or reported
-------------------------------

The phase rule is complete by construction: every way a non-const view of a
``DMibActorEntries`` collection can come to exist is followed to its end, or
reported where it is formed ("is given away here ... where the check can't
follow it, so removals from it can't be checked"). The rule assumes that
phases only BEGIN: once a phase of a collection has begun, the actor stays in
it, so a removal accepted there can't be followed by a use that relies on the
entry. Nothing in the check models a phase that ends:

- the annotations name phases (``Destroy``, ``StopApp``; ``Owner`` is not a
  phase) and nothing names an end;
- where a removal is allowed (``removalsAllowedIn``) is decided by the
  function alone: the constructor or destructor of the collection's class, or
  a function whose ``DMibActorPhase`` / ``DMibActorPhaseEntry`` (on its first
  declaration) names only phases of the collection. No flag, guard or
  control flow allows or forbids a removal; a removal under
  ``if (f_IsDestroyed())`` in a normal function is still reported;
- a phase flag (``DMibActorPhaseFlag``) only ever becomes true: whatever can
  clear it is reported, and only a ``DMibActorPhaseEntry`` function begins a
  phase;
- a guard (``DMibActorPhaseGuard``, ``f_CheckDestroyedOnResume``) is not read
  by the phase rule. Its end, when it goes out of scope, ends only the
  protection malterlib-coroutine-actor-reference takes from it: an entry used
  after a later suspension is reported again there. It never ends a phase.

What would break if a phase could end (a phase such as ``Init`` that ends
when construction completes, or a flag that can be cleared): a callback kept
by a function of the phase, which may remove, could run after the phase ended
and remove an entry that a pointer is credited for; a removal accepted in a
function of the phase would no longer mean the actor stays in that phase; and
the entries rule, which promises nothing inside the collection's phases,
would credit a use after the end. Such a phase needs its own rule first: the
pointer forms (``DMibActorEntriesOf``) of a collection that loses entries in
it a misuse.

``DMibActorEntries`` is only for a member whose class is a container the
options file lists: a class of ``NodeStableContainers`` (``TCMap``,
``TCSet``, ``TCMapWithPool``, ``TCSetWithPool``, ``TCLinkedList``) or a
buffer owner of ``OwnerTypes`` (``TCVector``), the class itself, a
specialization of a listed template, also through an alias that names it, as
an array of them, or as a reference or pointer member that refers to one (an
alias of the collection, above). A class derived from a listed container, a
user's collection class (a struct with maps and member functions of its own)
and an intrusive list (``DMibListLinkDS_List``) are not: there the annotation
is a misuse reported at the declaration, and it credits nothing ("is declared
DMibActorEntries, but its type, 'CColl', is not a container the options file
lists, which is a misuse: it credits nothing; annotate the container members
inside it, or list the class (NodeStableContainers / OwnerTypes) if its
functions keep the lists' promises"). The same message is given at a
``DMibActorEntryCleared(Member)`` or ``DMibActorEntriesOf(Member)`` whose
``Member`` is of such a class. Listing a class is the owner's trust that its
functions keep the lists' promises (below): a listed container's own code,
and an owner's of ``OwnerTypes`` (their member functions, also static ones,
and the closures written in them), is never walked: the lists and the owner
facts decide what its calls give, store and convert, and the phase rule
doesn't judge its body; what the user's code gives it is judged at the
user's call. What such a pointer must point to
is the container's element, which its entry's kind says
(``NodeStableContainers``, ``Name=kind[,index]``: a map's mapped value, a
set's key, a list's data; MalterlibOptionsFile.rst): a
``DMibActorEntryCleared(m_Set) CStr const *`` of a
``TCSetWithPool<CStr>``. Of an entry without a kind the element is inferred
from the class's aliases or its template parameters' names, and of a buffer
owner it is its first template argument. A holder, a struct or pimpl that
contains annotated members (``CInternal`` with ``m_Listen``), stays what it is:
each removal is a named use of an annotated member, or of a view, alias or
iterator of it, in some body that is compiled somewhere, which the walk
follows where that body is compiled; a call of a holder's member function is
not a use of its members.

What the walk does with a call on (or given) a ``DMibActorEntries``
collection, a view or an iterator of it is decided by one closed list,
``listEffectOf`` (ListEffects.cpp), from the configuration's lists and the
callee's declaration alone, never from the walk's state: the definition of what
a listed container's function does. Each effect is the first that applies, in
this order, for a member function called (or only named) on the collection
itself:

========================  =============================================  ==================================================
Effect                    Decided by                                     Examples (Malterlib's containers)
========================  =============================================  ==================================================
Consumes                  the explicit object parameter of rvalue-       ``fg_Move(mp_Map).f_Xor(Other)``,
                          reference type, or a ``&&`` qualifier, given   ``static_cast<CMap &&>(mp_Set).f_Difference(O)``,
                          an rvalue (consumesObject)                     ``fg_Move(mp_Set).f_GetIteratorDestructive()``
ConstObject               a const object (hasConstObject)                ``f_GetLen()``, ``f_FindEqual(Key) const``,
                                                                         ``operator&(this CSet const &, ...)``
MovesElements             a buffer owner of OwnerTypes not of            ``TCVector::f_Insert``, ``f_SetLen``, ``+=``,
                          NodeStableContainers: a non-const function     ``f_Remove(Index)``
                          but element access and iteration
Removes                   an operator that isn't a lookup, addition or   ``mp_Map = {}``, ``mp_Map -= Other``,
                          value operator; the destructor; a function     ``mp_Map.~TCMap()``, ``f_Remove(Key)``,
                          RemovingMethods names or whose body calls one  ``f_Clear()``, ``TCLinkedList::f_Pop*``
                          on its object (given its key)
Lookup                    ``operator[]``, ``operator()``                 ``mp_Map[Key]``, ``mp_Map(Key)``
Adds                      ``+=``, ``|=``                                  ``mp_Map += Other``
MakesValue                a binary value operator                        ``mp_Map - Other``, ``mp_Set == Other``
MakesIterator             IteratorMethods                                ``f_GetIterator()``, ``begin()``
IsCollection              a result that is a non-const reference or      a function returning ``TCMap &``
                          pointer to the collection's class
MakesView                 a result of a class that holds a non-const     ``f_Entries() &``, ``f_Keys() &``
                          reference or pointer to the collection's
                          class
GivesUnfollowed           a result that is a pointer to a view, or a     a function returning ``CEntries *`` or a
                          non-const reference or pointer to a part it    reference to a member it holds by value
                          holds by value; an undeduced result
Virtual                   virtual and not final                          (none of Malterlib's containers)
GivenCallable             an argument that is a callable                 ``f_ForEach(Lambda)``
NotListed                 called on what a pointer or reference data     ``mp_Coll.m_pFirst->f_Clear()``
                          member of the collection refers to that
                          isn't the collection
ElementAccess             of a buffer owner, an element access name      ``TCVector::f_GetFirst``, ``f_GetArray``
Harmless                  anything else: the lists' trust                ``f_FindEqual(Key)``, ``f_Insert(...)`` of a
                                                                         ``TCMap``
========================  =============================================  ==================================================

Whether the result of a Lookup, ConstObject or Harmless function is an entry
is list data too: of ``EntryGivingMethods``, of ``EntryAddingMethods`` of the
kind ``entry``, of ``IteratorMethods``, or a buffer owner's element access (its
names and ``operator[]`` / ``operator()``); else a reference or pointer it
gives is a view of the collection's representation.

A view's member function (``mp_Map.f_Entries().f_GetIterator()``) is decided
by MovesElements first, then by the rows from Removes on of a named function
(a removing name, or a body that calls one on its object), a view's
destructor being Harmless; an iterator's (``It.f_Remove()``) by Removes (a
removing name), MakesIterator (a result of its own class by value) or
Harmless. A function given the collection as an argument: UnlinksEntry (the
parameter EntryUnlinkingMethods names), Lookup (a function of
FreshKeyFunctions, which only reads it to make a key), MakesIterator (a free
``begin(Container)``), Copies (a listed container's constructor or assignment
given it as an lvalue for an lvalue reference, ``auto Copy = mp_Map``), or
NotListed (decided by the parameter's declaration: given by a non-const
reference to an ordinary declared function, with or without a body, a change
where it is given; to code that isn't known, a virtual function that isn't
final, a function pointer or a pointer to a member function the call doesn't
resolve to one function, or a type-erased callable, given away in every
function).

The walk then does one thing per effect: Consumes, MovesElements and Removes
are a change where called (allowed only where removals are); MakesIterator,
IsCollection and MakesView follow what the call gives (only named, not
called, it is given away); GivesUnfollowed, Virtual and GivenCallable report
it given away, and NotListed as its parameter says (above); the rest do
nothing.

Of a collection that can move its elements (MovesElements): a buffer owner of
``OwnerTypes`` (``TCVector``) that isn't of ``NodeStableContainers``.
Growing, shrinking, reordering or reserving it moves its elements, so a
pointer to one dangles as after a removal: every non-const member function of
it (or of a view of it), also an adding operator (``<<``, ``+=``), is a
change, decided by its name and kind whatever its body shows, except element
access and iteration: ``operator[]``, ``operator()``, a value operator, the
names of ``IteratorMethods`` and the built-in element access names
``f_GetFirst``, ``f_GetLast``, ``f_GetArray``, ``front``, ``back``, ``data``,
``at``. What a function of a listed container does is decided by the lists
and its name, never by a proof of its body, except a body that calls a
removing name on its object: lookups, insertions and the container's other
functions that no list names neither remove nor are followed into.

``DMibActorPhase``, ``DMibActorPhaseEntry`` and ``DMibActorPhaseGuard`` are
read from a function's first declaration, which every caller sees, also for
its body and for the entries rule's question whether a function may remove
(``removalsAllowedIn``): one answer for both rules. One written on a later
declaration that isn't on the first, or that differs from it, is a misuse
reported there ("declare it so there, the same on every declaration"), and
its body runs in the first declaration's phases.

``DMibActorPhaseEntry`` is the framework's: only a non-static member function
of the class that holds the flag of each phase it names (``DMibActorPhaseFlag``
declared in that class, on a member function or a data member, or in what it
holds by value, not inherited from a base), like ``CActor::fp_DestroyInternal``
(``f_IsDestroyed``) and ``CDistributedAppActor::f_StopApp``
(``mp_State.m_bStoppingApp``), begins a phase. On any other function, a user's
function of a class derived from an actor among them, it is a misuse reported
at the written declaration and credits nothing: the function runs in no phase
(its removals are reported), and the coroutine rule treats a call of it as a
normal one. ``DMibActorEntries`` on a static data member, a variable or a
local is a misuse (the kind table): only a non-static data member is the
actor's. A phase annotation (``DMibActorEntries``, ``DMibActorPhase``,
``DMibActorPhaseEntry``, ``DMibActorPhaseFlag``, ``DMibActorPhaseGuard``)
written twice on one declaration with different phases is a misuse: only the
first is read.

A local alias, iterator or view declared in a lambda is followed in the body
that declares it: of a generic or template lambda, each instantiation's call
operator, which holds that instantiation's variable (the outer function holds
the pattern). A stated limit: a generic lambda that is never called is never
instantiated, so its body, which never runs, isn't checked.

A non-const pointer or reference to the collection kept where it outlives
the function, in a member (also a member of a member held by value, an array
element, a slot reached through a member), a reference member's initializer
(``mr_Items(mp_Items)``, also a default member initializer
``TCMap<...> &mr_Items = mp_Items;``), the braces of a class holding a
reference, or an object made from it, is a change where it is formed. A
constructor, destructor or default member initializer, which may remove
themselves, report it as given away: what keeps it can use it after they
end; so is a pointer to the collection given by a reference to the pointer or
a pointer to it (``T *&``, ``T **``), which the callee can keep or re-point,
and an iterator or a view given to a function by value, or to one whose body
isn't seen, which it can keep.
A ``co_return`` or ``co_yield`` of the collection's address in a coroutine
lambda made there is the closure's, which leaves: a return there, a change.
A closure that leaves and captures a local by reference leaves with what the
stores that reach the capture put into the local (also into an element of a
local array): a view of the collection there is kept where the closure is
made; a store of one into the local that such a capture reaches is a change
where it is stored (the closure may see it), as a store into a member of a
local struct always is. A closure's captures are what its maker gave them (a
by-copy pointer's value, what a captured reference designates, what a captured
local holds anywhere in the maker); a local a closure only reads stays the
maker's. A stated limit: what a by-reference capture refers to
after the frame of the function that made the closure ends isn't followed (a
use of it then dangles: malterlib-coroutine-reference-capture's domain). A
function of the collection's phases may keep one (the phases only begin). A member declared ``DMibActorEntries`` with the same phases may keep
one of its own object anywhere: its own uses are checked as that collection's,
in every unit; keeping another object's collection in it is a change of that
collection where it is kept.
Three hand-outs are changes where they are made, whatever is done with them
after: returning a non-const reference or pointer to the collection, an
accessor ``TCMap<...> &fp_Items() { return mp_Items; }``, is a change at its
``return`` (its caller can remove anywhere); a pointer or reference to it
stored into a member of a struct, also of a local struct
(``struct { CMap *m_p; } Kept{&mp_Items};``), is a change where it is stored;
its address converted to ``void *``, to another unrelated pointer or to an
integer is a view of its representation, a change where the conversion is
formed, also when the result is only kept in a local and cast back.
Converted to a pointer to const (``const void *`` included, as ``memcpy``'s
source), the address of the collection, of a holder or of the actor is only
read; a stated limit: the copy of its bytes that makes is outside this rule.
Made a pointer to its own class again (a cast back, ``static_cast<CMap *>(
const_cast<void *>(pRaw))``), it designates the collection, as the pointer it
was made from did: no conversion of its address; what is done through it is
judged where it is done (only read, a read; a change, a change there). So
is the collection taken as a class derived from its own or a base of it
(``static_cast<CMapDerived &>(mp_Items)``): the same object, judged as it (a
class unrelated to its own takes it only through a conversion of its
address, judged where that is formed).
A view of the collection is any pointer or reference from which its storage
(the collection itself, or a data member of its class: its implementation)
is reached through pointers and references at any depth: a pointer to a
local pointer to it, a reference to one (``CMap *const &``, also a generic
``T const &`` given such a pointer), the address of its data member
(``&mp_Pool.mp_pFirst``); it can change the collection when no level it is
reached through is const. Given, kept or returned so, it is the change above;
a ``co_return`` or ``co_yield`` of one is a return. What a function of the
collection gives of an entry, by the lists alone (``EntryGivingMethods``,
``f_FindEqual``; ``EntryAddingMethods`` of the kind ``entry``,
``operator[]``; an iterator ``IteratorMethods`` makes and what that gives; a
buffer owner's element access; an element's key or value, anything inside
them), is not a view of the collection. An entry designates its element
wherever a type is read: of a container of owners, the owner, and what that
owns is reached through it (``*mp_SharedVec[0] = {}``, ``fg_Reset(
*mp_SharedVec[0])`` replace and give the actor's own holder). The lists decide
what a listed container's function does to the container (its object and a
listed container given); anything else it is given, a holder, is given to
code like any other's (to a member template generic in it: a change at the
call, ``mp_Pool.f_ResetOther(mp_State)``). A reference or pointer that any other
function of it gives (a lookup, a const function or a harmless one by the
table below) is a view of its representation, whatever its type: also a
reference to its own number (``int &f_CountRef()``) or a pointer to its own
pointer member. A write through such a view, also one that is neither given,
kept nor returned (``*mp_Map.f_Unlisted() = {}``), is a change where it is
written. What a function with a body in the unit
returns of its object and of what it is given is followed
(``std::ref(It).get()`` is ``It``).
A stated limit: a holder of the collection (or the actor) given by a
non-const reference to a free function without a body in the unit that isn't
generic in it is not followed there; the removal is reported in the unit that
defines the callee, whose uses of its parameter name the annotated member (a
removal through a holder parameter is a removal of that member, whatever
object the holder is part of). Given to generic code without a body in the
unit (a template whose parameter's type depends on its template parameters
and is made of the holder's class), it is a change at the call, as of generic
code with a body: that body is exempt in every unit. A non-const member
function of a holder without a body is a change at the call.

Replacing, clearing, detaching or moving the pointer that owns an object
holding the collection ends it, also when that object is the actor's pimpl
struct deriving from ``CActorInternal``: the actor's own state, not another
actor (only a class derived from the framework's
``NMib::NConcurrency::CActor`` is, by its qualified name), so it is a removal outside
the constructor, the destructor and the collection's phases.

A data member of the collection named from outside its member functions,
``mp_List.mp_pFirst = nullptr``, is its implementation: a change where it is
named, unless it is only read (its value loaded or discarded, also through
the members it holds by value, bound to a reference to const, a const member
function called on it, or of a const type). A pointer or reference member
only read is followed to what it refers to: to the collection itself, as the
collection; to anything else (a node it links, another object), a change
through it, ``mp_Coll.m_pSelf->f_Clear()`` or ``delete mp_Coll.m_pFirst``,
can't be followed and is reported as given away. A pointer to the collection
given to ``delete`` is a change, and one cast to an integer is kept where it
can't be followed, a change where it is cast.

A view of the representation of an object that holds the collection by value
(a holder, or the actor through ``this``) is a change of each collection it
holds where it is formed: a cast of its address to an unrelated object
pointer that isn't to const (``void *``, ``unsigned char *``, ``char *``,
``std::byte *``, another class) or to an integer, or of the object itself to
an unrelated type that isn't const (``reinterpret_cast<CBytes &>(mp_State)``).
The casts are clang's cast kinds by one closed list, whatever the class of the
cast expression (implicit, C-style, functional, ``static_cast``,
``reinterpret_cast``, ``const_cast``, ``dynamic_cast``, an address space
cast, ``__builtin_bit_cast``): a bit cast of a pointer, of an object's value
or of a glvalue, a pointer to an integer, an address space conversion, to a
union, to an Objective-C or block pointer, ``dynamic_cast<void *>`` (the
address of the most derived object, untyped) make a view; the conversions
that keep the address (no-op, to a base or derived class, ``dynamic_cast`` to
a class, a load, an array's decay, atomic, ARC) are looked through; the others (numbers,
nulls, member pointers, tests, ``void``, conversions by a function) give
none. ``std::bit_cast`` is the builtin's form at its call, as is any function
whose body makes such a view of what it is given (judged at the call, of the
argument). The holder's
address, ``&E``, ``std::addressof(E)``, ``this``, or what an owning pointer
gives of what it owns (``f_Get()``, ``*p``, ``p->``), is followed by the walk
that follows the collection's own aliases, one walk: through the conversions
that keep it, a conditional, an offset (``p + 0``, the same object, also for
the collection itself), a local, also one pointed
elsewhere on some paths only (it may still be the holder), a pointer to that
local, a local array's element, and a function given it that gives back a
pointer of its class (``std::to_address``, ``std::launder``). Where an address
that may be the holder's (not only a local holder's own) reaches a view, or
what writes its bytes, makes an object there or ends it (``memset``,
``memcpy``, ``memmove``, ``bzero``, ``std::construct_at``,
``std::destroy_at``, placement ``new``, ``delete``, ``fg_MemClear``,
``fg_MemCopy``, ``fg_MemMove``), that is a change of each collection it holds,
reported there (the call, not a cast given to it); the holder's other uses are
its members' own walks. The cast to a class it derives from or that derives
from it is the same object, followed as before. A stated limit: the bytes of a
pointer copied, ``memcpy(&Kept, &pSelf, sizeof pSelf)``, are no cast and
aren't followed. The collection's own address in such a cast was already
a change.

``operator[]`` and ``operator()`` stay lookups, and the other operators are
decided by their kind, as before. A stated limit: an inner collection of a
nested annotated collection, ``mp_Nested["a"].f_Clear()``, is a value of an
entry, not a view of the outer collection (its type can't refer to the outer
class), so it isn't followed; nothing credits an entry of the inner
collection.

Stated limits
-------------

What the rules above leave, in one place (each is also said where its rule
is):

- An object a constructor or member function with a body in the unit stores
  a view of a followed collection into, of a class whose places don't each
  have one name (a union member, a virtual or repeated base, an anonymous
  struct or union), or one too large to name: the function is not analysed
  for the phase rule and says so (a copy assignment of a class of named places
  copies them, as a copy construction does, also of an array of such
  objects).

- A function whose analysis for the phase rule does more work, or makes more
  places, than its budget allows (the options `PhaseWorkBudget` and
  `PhasePlaceBudget`; a function it calls whose analysis passes its own budget
  counts too) is not analysed for the phase rule and says so, naming the
  budget; the walk's reports of it stay, and the other rules analyse it as
  without the phase rule.

- The phase rule trusts the configuration's lists for the containers they
  name: a function of a ``NodeStableContainers`` class removes only by the
  names of ``RemovingMethods``, and one of a buffer owner moves its elements
  unless it is element access or iteration; a function of theirs that
  removes by another name isn't seen. A list entry is matched by the name of
  the class template or class (``matchesTypeName``): an entry with a
  namespace, ``NMib::NContainer::TCMap``, only the class of that qualified
  name; one without, ``TCMap``, a class of that name in any namespace, so a
  user's ``NMine::TCMap`` would be trusted as the framework's. Qualify the
  entries to rule that out. A function of ``EntryUnlinkingMethods``, which
  unlinks the entry it is given from whatever list holds it
  (``mp_Other.f_InsertAfter(pEntry, ...)``, ``mp_Other.f_Remove(Entry)``),
  removes from the walked member the entry is obtained from in the same
  expression or through unchanged locals; where that can't be told (a
  parameter, a member), it is taken by type as a removal from every walked
  member of the receiving list's class, also when the entry is in fact of an
  unannotated list of that class, but the receiving list itself when it is a
  member of the own object (an entry unlinked into the same list is moved
  within it).
- A removal in a body the checks never compile (another unit's function
  without a visible body is given away where it is called); a generic lambda
  that is never instantiated; a generic lambda given to a template without a
  body.
- The bytes of a pointer copied, ``memcpy(&Kept, &pSelf, sizeof pSelf)``,
  are no cast of an address and aren't followed; a write of an object's
  representation outside the views and placement functions above.
- An inner collection of a nested annotated collection (above).
- Generic code given a whole actor: what it does to the whole actor (above).
- A pointer to a collection's entry, its key or its value is not a view of the
  collection, whatever is done with it (above).
- ``DMibActorEntryCleared``: a test kept in a local and checked after the
  removal, a test after the removal, a removal by key after a test of what
  the key finds, a clearing done by a function the removing body calls, an
  iterator's ``f_Remove()``, a removal through a local reference or pointer
  alias of the holder whose clearing names the holder another way, a store
  from an iterator or a range-for element: reported though correct. The
  constructor and destructor of the member's class acting on their object
  aren't checked: a pointer the constructor sets and a removal after it in
  the same constructor leave it dangling unseen. A written copy constructor
  or assignment that looks the entry up again through the source's pointer,
  ``m_pCur(_Other.m_pCur ? m_Items.f_FindEqual(_Other.m_pCur->m_Key) :
  nullptr)``, is reported as a store of what may not be an entry looked up in
  its step; copy the key into a local first (``auto Key = _Other.m_pCur ?
  _Other.m_pCur->m_Key : ...;`` then look it up), which is accepted.
- ``DMibOwnActor``: an actor parameter of a static or free function given on
  through ``fg_Construct``'s forwarding reference, or as ``&_App`` of a
  reference parameter, is reported at that construction inside the function,
  not at the function's callers; a forwarding template that constructs with
  what it is given and isn't of ``ConstructionFunctions`` is reported inside
  the template, so in a library's header, where the report isn't shown, not
  at all: list such a function (Malterlib's ``TCMap::operator[](Key,
  Params...)`` constructs in ``TCMapNode``'s constructor, which isn't the
  listed function's own body, and stays reported there).

Options
-------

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

   The work the phase rows may do for one function (or for the summary of one
   function they call), its verification included: the instructions the
   analysis applies, the targets the summaries it applies give, the targets
   it stores, the steps of the paths of the places it reaches, and every
   target each value it joins or extends holds, each counted the same on every
   platform. Past it, the function is not analysed for the phase rule and says
   so. Default `250000000`, about ten times the most any function of Malterlib
   needs; `0` means no budget.

.. option:: PhasePlaceBudget

   The places (objects, members, elements the analysis names) the phase rows
   may make for one function, as `PhaseWorkBudget`. Default `300000`, about
   twenty times the most any function of Malterlib makes; `0` means no budget.

.. option:: DebugPhaseRows

   Which of the phase rule's two analyses report a change or a hand-out of a
   collection declared ``DMibActorEntries``: the walk over the code that
   names it, or the phase rows of the flow engine, which follow every place
   it is reached through. `off` (the default): the walk alone. `union`
   (the candidate for the default): both run;
   a report of the rows is shown unless the walk makes a report of the same
   kind (a change, given away, a removal nothing verifies the cleared
   pointers at) about the same member on the same source line in the same
   innermost function (a closure written on its maker's line is a function of
   its own; the walk's report stands alone; two reports of one kind about one
   member name on one line, also of two objects, show as one: the second
   shows when the first is fixed), a function only the
   rows refuse to analyse is reported, the pointers declared
   ``DMibActorEntryCleared`` are verified at the removals either analysis
   finds, and an entry credit holds only where neither finds a removal.
   `on`: the rows alone. `both` (each report of the rows prefixed
   "phase rows: "), `dump` (as `union`, the lowering printed) and `reasons`
   (as `on`) are for the checks' tests; `dump` and `reasons` also list why
   each judgement of the rows that ends without a report ends so, one line
   each: ``silent-reason FILE:LINE:COL REASON bBLOCK.INDEX FUNCTION``, the
   reason a name of the rows' closed list of silent outcomes, each with the
   proof its silence needs. `union` becomes the default when it reports no
   more false reports than the walk on real code; `off` and `on` go with the
   walk.

The options `Engine` and `NewEngineRules`, which chose between the
annotation rules' old and new engines, were removed with the old engine: every
rule is verified by one engine. A configuration that still sets either is
reported as a configuration error naming the option, and the check runs as it
does without it; remove the option from the configuration.
