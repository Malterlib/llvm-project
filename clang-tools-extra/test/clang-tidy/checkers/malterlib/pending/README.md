# Tests that wait for the check

Each file pins what the definition of the `malterlib-*` checks requires (the numbered rule in brackets on each line) and what the checks don't do yet. They are no part of the default run (`lit.local.cfg`); run them with `llvm-lit --param malterlib_pending=1 <this directory>`.

Each file holds the lines that fail; the lines of the same rule that hold are in the file of the same name one directory up. An expectation is not changed to what a binary prints. When a rule is implemented, move its lines to the file above, replace `{{[0-9]+}}` by the column and `{{.*}}` by the message, and remove the row here. A text in an expectation (such as the name of the local) is what the message must name; the rest of it is free. The `Inputs` directory is one level nearer there: `%S/../Inputs` becomes `%S/Inputs`.

| File | Rules | Waits for |
| --- | --- | --- |
| `mal250-pin-actor-call-overload-cast.cpp` | 4.2.1 | R31 |
| `mal250-pin-atomic-pointer-plain.cpp` | 2.3.5 | R56 (B7) |
| `mal250-pin-atomic-pointer.cpp` | 2.3.5 | R56 (B7) |
| `mal250-pin-awaiter-keeps-view.cpp` | 7.5.5 | R56 (B12) |
| `mal250-pin-cast-to-void-takes-const.cpp` | 9.2.1 | g2 M3 |
| `mal250-pin-class-by-value-holds-view.cpp` | 6.4.9, 6.4.13 | R29 |
| `mal250-pin-closure-given-to-const-parameter.cpp` | 3.2.4, 5.3.2 | R55 (C3) |
| `mal250-pin-closure-held-by-result.cpp` | 3.2.8 | R42 |
| `mal250-pin-closure-in-place-entries.cpp` | 3.3.2, 3.3.3, 3.3.4, 6.3.2, 6.3.3 | R32, R39 |
| `mal250-pin-closure-in-place-static.cpp` | 2.1.5, 2.2.1, 2.3.2, 3.1.2, 3.2.4, 3.2.9, 3.3.3, 3.3.4 | R28, R32, R39, R40, R41 and a defect of 2.3.2 |
| `mal250-pin-closure-kept-by-local-holder.cpp` | 3.2.11 | R55 (C15) |
| `mal250-pin-co-yield-local.cpp` | 7.5.1 | R56 (B11) |
| `mal250-pin-const-cast-in-closure.cpp` | 9.2.4 | R58 (c) |
| `mal250-pin-const-member-in-constructor.cpp` | 6.3.6 | N6, a defect |
| `mal250-pin-container-declarations-verified.cpp` | 5.4.7 | R53 |
| `mal250-pin-contradicting-declarations.cpp` | 1.5.2 | a defect of 1.5.2 |
| `mal250-pin-conversion-reported-by-default.cpp` | 4.4.7 | R50, R55 (C2) |
| `mal250-pin-destroy-family.cpp` | 5.1.3, 5.5.9 | N1, R57 |
| `mal250-pin-destroy-function-body.cpp` | 5.5.9 | N10, a defect |
| `mal250-pin-entry-handle-after-removal.cpp` | 6.2.12 | N7, a defect |
| `mal250-pin-exception-object.cpp` | 7.5.9 | R56 (B10) |
| `mal250-pin-flag-holder-own-storage.cpp` | 8.3.3 | N9, a defect |
| `mal250-pin-flag-holder-replaced-in-phase.cpp` | 8.3.3 | N9, a defect of 8.3.3 |
| `mal250-pin-formation-in-template-argument.cpp` | 0.4.5 | g2 M1 |
| `mal250-pin-holder-content-leaves.cpp` | 7.5.3 | a defect of 7.5.3 |
| `mal250-pin-holder-declared-before.cpp` | 7.5.2 | R35, R46 |
| `mal250-pin-in-place-callee-arguments.cpp` | 3.3.3 | R58 (b) |
| `mal250-pin-in-place-callee-results.cpp` | 3.3.4 | R39, R56 (B14) |
| `mal250-pin-initializer-list-array.cpp` | 7.5.7 | a defect of 7.5.7 |
| `mal250-pin-kept-needs-cast-away-const.cpp` | 7.1.3 | R30 |
| `mal250-pin-launder-keeps-designation.cpp` | 2.4.1 | R56 (B6) |
| `mal250-pin-local-shares.cpp` | 7.6.3 | a defect of 7.6.3 |
| `mal250-pin-member-order.cpp` | 7.5.4 | R56 (B4) |
| `mal250-pin-module-declarations.cpp` | 1.1.1 | R56 (B1) |
| `mal250-pin-owned-part-stores.cpp` | 6.4.8 | R54, R56 (B5) |
| `mal250-pin-owner-ended-by-function.cpp` | 7.6.5 | a defect of 7.6.5 |
| `mal250-pin-owner-key-default-made.cpp` | 5.7.8 | R56 (B15) |
| `mal250-pin-owner-key-other-types.cpp` | 5.7.4 | N8 and a defect of 5.7.4 |
| `mal250-pin-part-beside-reachable.cpp` | 6.5.3 | a defect of 6.5.3 |
| `mal250-pin-part-reaching-stores.cpp` | 2.1.2, 2.1.3, 3.3.2, 3.3.3, 3.3.4 | g1 C-2, C-3; R39 |
| `mal250-pin-phase-function-given-own.cpp` | 2.1.9, 5.3.5, 8.2.1 | N2 (R57), N11, N12 and a defect of 5.3.6 |
| `mal250-pin-phase-function-parameter-undeclared.cpp` | 5.2.8 | a defect of 5.2.8 |
| `mal250-pin-pointer-reset-before-end.cpp` | 7.5.2 | R55 (C28) |
| `mal250-pin-shared-part-copies-leave.cpp` | 6.4.7, 7.6.2 | R2 |
| `mal250-pin-slot-consumed-in-conditional.cpp` | 6.1.8 | N13, a defect |
| `mal250-pin-this-of-coroutine-lambda-in-actor.cpp` | 12.5.4 | R56 (B13) |
| `mal250-pin-thread-local-class-by-value.cpp` | 2.1.5, 3.3.2, 3.3.3, 3.3.4, 6.7.2 | R29, R39, R40 |
| `mal250-pin-union-member-made-active.cpp` | 5.5.2 | R56 (B2) |
| `mal250-pin-unverified-takes-const.cpp` | 9.3.3 | R19 |
| `mal250-pin-ways-of-exceptions.cpp` | 2.1.3, 7.5.2, 7.6.2 | R56 (B8), R55 (C28) |
| `mal250-pin-xvalue-of-set-in-constructor.cpp` | 2.3.2, 6.3.2 | N3, N4 (R57) |
