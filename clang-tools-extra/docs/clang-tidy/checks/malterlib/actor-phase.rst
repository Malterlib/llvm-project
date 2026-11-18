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
  is named for it, like ``pThis`` or ``m_pThis``, a parameter of a static or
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
  calling a member
  function of it through a pointer to it, passing it on by
  a non-const reference, like to
  ``fg_Move``, or a non-const pointer or reference to it that does so (also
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
  ``fg_RandomID(mp_Downloads)``, and added the entry with, also through
  unchanged copies of the key and in a lambda it made, like a cleanup.
  Assigning an object that holds annotated collections or a phase flag
  replaces each of them, and is checked the same way, and so is moving it
  out, like ``CState Old = fg_Move(mp_State)``, also either of a conditional,
  ``fg_Move(bChoose ? mp_First : mp_Second)``, or through any number of local
  references to it, also through an owning
  pointer, ``fg_Move(*mp_pState)``, or a local pointer to it,
  ``fg_Move(*pState)`` of ``auto *pState = &mp_State``, which takes the phase flags
  it holds, also through an owning pointer; a local copy of it, ``auto Copy =
  mp_State``, has collections of its own; so is replacing or moving out
  an owning pointer, like ``mp_pState = nullptr`` of a
  ``TCSharedPointer<CState>`` (an owner of ``OwnerTypes`` of the ``shared`` or
  ``unique`` kind; any other class holds only its by-value members, whatever
  its destructor does, so clearing a ``TCAutoClearPtr<CState>`` destroys
  nothing of the ``CState``), which destroys the collections and the phase
  flags of what it owns, but not a handle to an actor, and so is swapping, like
  ``std::swap(mp_State, Other)``, also ``std::ranges::swap``, also of an array
  of them,
  ``std::swap(mp_States, Empty)``, destroying it, ``mp_State.~CState()``, also
  ``std::destroy_at(&mp_State)``, making it again where it is, ``new
  (&mp_State) CState{}`` or ``std::construct_at(&mp_State)``, also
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
How the annotations below are verified, like Rust's borrow checker: one
function body at a time, against declarations.

- Inside a function an annotated thing is followed: through locals (each
  value that can reach a use), local references, pointers and iterators,
  branches, loops, conditionals, casts that keep designating the same object,
  and lambdas called where they are made.
- At a boundary only the declaration on the other side decides, never its
  body, seen or not: an argument given to a parameter (by value, or by
  reference or pointer to const, is fine for a member that is set in its
  constructor; anything else is a change), what a call gives back (its
  declared type and annotations), a store into a member, a global or a
  static, a ``return``, ``co_return``, ``co_yield`` or ``throw``, and a
  capture by a lambda that isn't called where it is made. A const member
  function, or one with a declared and callable const twin, is a read.
- What crosses a boundary without the declaration vouching for it is reported
  there. When correct code is reported, say it in the declaration: make the
  parameter or the view ``const``, annotate the helper's parameter or result
  (``DMibActorEntriesOf``, ``DMibStaticStorage``, ``DMibKeepsArgument``), or
  write the direct form in the function (the lookup, the address of the static
  object) instead of a helper that hands it on.
- A defaulted operation of a holder (wherever it is defaulted) is judged at
  the call by what it does memberwise; a user-provided one is verified in its
  own body. A move or a forward is known as clang knows the standard's, and
  Malterlib's by name.
- One exception reads no declaration either: a collection made by a default
  constructor that the user provides is taken to be empty, as a collection's
  is; one that isn't provided is told by its members' declarations.
- An actor call gives the member function a copy: ``DMibStaticStorage`` on a
  reference parameter of a non-static member function of an actor is reported
  at the declaration and credited nowhere (a static member function, and a
  member function of another class, aren't affected), and what is converted to
  a pointer parameter by a conversion function can't be told.

- What a collection member, a pointer member, or a pointer or reference
  parameter of a member function declared ``DMibActorEntriesOf(Member)``
  holds or points to is an entry of ``Member`` (see
  :doc:`malterlib-coroutine-actor-reference <coroutine-actor-reference>`):
  each argument it is given that is or points to its element type, each value
  a pointer member is assigned, and each argument of a parameter declared so,
  is shown to be null or an entry of ``Member`` of the same object, step by
  step: a call on ``Member`` declared to give a pointer or a reference to its
  element type, ``&mp_Pool.f_InsertLast()``, one on another member declared
  of it that is declared to give one, ``mp_Free.f_Pop()``, what a pointer
  member or a parameter declared so holds, of a local each value that can
  reach it, of a capture what it is made with, ``[pEntry = _pEntry]``, else
  it is reported. Its uses are followed as those of a member declared
  ``DMibSetInConstructor`` are (below): given where it isn't followed, ``fg_TakeAll(mp_Free)``,
  stepped, ``++m_pCurrent``, or replaced as a whole, what is put in it can't
  be told, which is reported. Taking from it removes nothing from
  ``Member``.

  What can be declared so, with T an element type of ``Member`` (its
  ``value_type``, ``mapped_type`` or ``element_type``, else the types its
  template is given but its policies, a comparator, an allocator, a hash or
  traits, and its keys when it is also given values): a pointer or a
  reference to T; a collection whose elements are ``T *``, an index or a map
  of pointers to entries (of a map its values, never its keys), whose
  entries are the pointers it gives, by value or loaded from the slot it
  gives a reference to, never the slot, which it can lose; a collection whose
  elements are T threaded through them, like an intrusive list. Reported at
  the declaration: anything else, a collection that holds T by value (one
  declared ``DMibActorEntries`` itself, or of the ``buffer`` or
  ``sharedbuffer`` kind of ``OwnerTypes``), which makes entries of its own, a
  ``Member`` that member lookup in the class doesn't find as one non-static
  data member, one that isn't declared ``DMibActorEntries``, which nothing
  is kept by, and a parameter of a static member function or one with an
  explicit object parameter, which has no implicit object for ``Member`` to
  be a member of. Verified also: the default arguments a call is given,
  default member initializers (null, also value-initialized, ``{}``, and an
  empty collection, are fine), what is assigned to a slot of the collection,
  ``mp_Index.f_Get(0) = pEntry``, whose loads are only reads, what each
  assignment of a chain gives, ``(m_pCurrent = pEntry) = pOther``, an object
  made by aggregate initialization, whose own member no entry here is (only
  null is), a replacement of the whole collection whatever it is given, a
  member function given no entry that isn't a removal (``RemovingMethods``)
  and gives no entry (``f_Emplace(1)``), a const member function of a
  collection with ``mutable`` members, as one that isn't const, and the
  collection given by reference to what isn't const also where a const
  overload exists; a copy of an entry, ``CEntry(*pEntry)``, isn't one; an override,
  which a virtual call verified against the function it names reaches, must
  declare its parameters as what it overrides does, and a pointer to a
  member function with a parameter declared so, or to a member declared so
  that isn't to const, which can put in what isn't verified, is reported.

  Limits, decided: an entry moved by its own move constructor carries its
  intrusive links to the new object; a member function of the collection
  that destroys the entries it holds, ``f_DeleteAll()``, isn't a removal from
  ``Member``; and calls through function pointers the binder doesn't model
  aren't verified.
- What a pointer or reference parameter, member or variable declared
  ``DMibStaticStorage`` points or refers to, and what a function declared so
  returns, is shown to be null or of static storage duration, step by step,
  wherever the translation unit gives it a value: call arguments (direct
  calls, constructors, aggregate and designated initialization, actor calls,
  closures and bind forms through the one binder), initializers, also
  default member initializers, assignments, and the returns of a function
  declared so. Static: the address of a variable of static storage duration
  (not ``thread_local``), a member or an element of one, what a declaration
  declared so holds, null, a string literal, and what a function declared so
  gives (a call gives what its declaration says, never what its body does);
  anything else, the
  address of a local, of a member of ``this``, of a heap object, the value of
  a parameter that isn't declared so, a pointer member of a static object, or
  what an opaque function returns, is reported. Giving the slot's view that
  isn't const away is reported as a change, also through a structured
  binding or a pointer to the member. The annotation is reported at the
  declaration, and credited nowhere, where it isn't for a pointer or a
  reference to the static data: on a reference to a pointer, a view or
  another value (also a variable or a function result of one), a catch
  parameter, a member of a union (also of an anonymous struct in one), or a
  reference parameter of a non-static member function of an actor. It counts
  as the first declaration states it (one only a later declaration states is reported and
  credits nothing), and an override must state it as what it overrides
  does, of its result and its parameters. Limits: only the bodies the
  translation unit shows are followed, flows the binder doesn't model aren't
  verified, and casts that remove const aren't followed.
- A member declared ``DMibSetInConstructor`` is verified as ``const`` would
  be, no more: outside a constructor or the destructor of its class, while
  they make or end it, what the compiler would reject for a const member is
  reported, so that :doc:`malterlib-coroutine-actor-reference
  <coroutine-actor-reference>` keeps what a coroutine looks up in it across
  suspensions, as in a member that is const itself (which the compiler
  verifies, and this check doesn't). Reported: writing it, a member function
  or an operator of it that isn't const without a const twin that is
  callable there (not deleted, not constrained, not less accessible but
  where it can be called, in a member or a friend, for an rvalue only on
  one, never through a pointer, volatile when the object is, needing no more
  arguments than the call gives, also by a const explicit object parameter, in
  a named call too; a free function's twin that takes it by reference to
  const counts, like ``begin(TCVector<t_CValue> const &)``, when it is
  declared before the call, not deleted and not constrained further), also
  called through a pointer to a member function, ``(m_Value.*pClear)()``, a
  move from it, also by ``return``, ``co_return`` or ``throw`` of it as an
  xvalue, ``co_return fg_Move(m_State)``, a reference, a pointer or an
  iterator to it declared as what isn't const, ``int &rValue = m_Value``, and
  giving a view of it that isn't const to what isn't followed: a parameter
  that isn't by value or to const, a member, a global, a ``return``,
  ``co_return``, ``co_yield`` or ``throw``, or a closure given away that
  captures it. What each step gives is classified by what it is in in turn:
  a local declared with ``auto`` that refers or points to it, each use the
  value reaches, also in lambdas, ``*pValue++ = 1``, ``*(pValue = &m_Value) =
  1``, a conditional, a comma, a braced initializer, the result of a const
  twin, a proxy, an iterator moved on, ``*++iValue = 1``, or removing through
  it, ``iValue.f_Remove()``. A handle is told by what it is, a class that
  can be dereferenced (an ``operator*`` or ``operator->``) obtained from the
  member, not by its name: what dereferencing it gives is classified by its
  use, moving it on, arithmetic, comparing and copying it read the member,
  and any other member function of it is judged as one of the member (const,
  or with a callable const twin), else as a change, ``f_Next()`` too; a
  local pointer to
  a local pointer to it is followed through ``*ppValue``. Tested or read, it
  changes nothing, and
  compared only by a const member operator or a free one that takes it by
  value or by reference to const. A
  change that never runs, in a branch that is discarded, or an arm a constant
  condition never chooses, isn't one.

  Where it runs: a constructor or the destructor changes it only on the
  object it makes or ends (``this`` there, also through ``auto &Self =
  *this`` or a local pointer that only holds ``this``, not another object of
  the class, also not through a pointer to the member applied to one), with
  its member initializers and the default member initializers of its class,
  a lambda called where it is made, ``[&] { m_Values.f_Insert(1); }()`` or
  ``.operator()()``, but for a coroutine lambda only what is sure to run
  before it first suspends (in a statement of its body before any that can
  suspend, not in one that can, which a loop can come back to, and nothing of
  one that jumps with ``goto``; a coroutine whose start suspends is taken to
  run there too, which ``TCFuture`` doesn't), and capture
  initializers, which run where the lambda is made; a lambda stored to run
  later doesn't, nor does a view of it that isn't const given there to what
  outlives the call, ``g_pValue = &m_Value``, or to a call or a constructor
  that is declared to keep it (``DMibKeepsArgument``),
  ``fg_Save(&m_Value)``, which is reported; a local
  declared with its type that refers or points to it is followed through
  its uses, ``int *pValue = &m_Value; g_pValue = pValue;``. Taking a pointer to it as a member that isn't to const is
  reported, but applied right away to the object a constructor makes there.

  A defaulted or implicit assignment of an object that holds one by value,
  also in such a member, and a defaulted move from one, ``mp_State =
  CState{}`` or ``CState Taken(fg_Move(_State))`` (also of an rvalue
  reference parameter or an element of an array), which a const member
  would delete or turn into a copy, is reported where it is, by what the
  defaulted operation runs: a member whose own assignment or move is provided
  by the user is checked where its body is, and a member a move copies, a
  trivially copyable one, isn't changed. Also a pointer to such an
  assignment. Not of the function's own object, a temporary, a local or a
  parameter held by value, or a member or an element of one, also a
  structured binding of a copy, ``CState State;
  ...; mp_State(fg_Move(State))``, nor of an object of a type that generic
  code is given, as a template parameter or made of one, like a container
  moving its elements (an exemption, not as for ``const``: the object given
  to such code, ``m_Queue.f_Insert(fg_Move(m_Holder))``, isn't followed into
  it); swapping and exchanging run the assignment of the
  class, and a swap written for the class is checked where its body is.

  Not followed, as ``const`` doesn't stop them either: a const view of it
  (a pointer or a reference to const, what a const member function or a
  const twin gives) whose const is cast away, also through an alias, a callee
  or a pointer to a member; ending it or making it again in place, an
  explicit destructor call, placement new, ``std::destroy_at``,
  ``std::construct_at`` and their ranges forms; and writing its bytes.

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
   of a collection has. None are built in; the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds `fg_RandomID`.
