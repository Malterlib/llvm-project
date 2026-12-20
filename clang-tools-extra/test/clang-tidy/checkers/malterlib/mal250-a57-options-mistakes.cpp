// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/mal250-a57-options-mistakes/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 2>&1 | FileCheck %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase,malterlib-no-zero-bit-scan,malterlib-conceptual-prefix' %s -- -std=c++23 2>&1 | FileCheck --allow-empty --check-prefix=CHECK-NONE %s

// Assignment 57 item 6: the options file must not fail silently. An option no check reads (a misspelled name, an
// option of a check that has none of that name) and a malformed entry of a `Name=...` list (OwnerTypes,
// ConstructionFunctions, EntryUnlinkingMethods, EntryGivingMethods, EntryAddingMethods, NodeStableContainers) are each a configuration error naming the file, its line and the option
// or entry, reported once; the check runs on with the entry ignored. The lit options file gives none.
// CHECK-DAG: error: the option 'NodeStableContainer' in '{{.*}}ClangTidyOptions.yaml' (line 6) is unknown: no check reads it, so it changes nothing; correct its name (MalterlibOptionsFile.rst names every option) or remove it [clang-tidy-config]
// CHECK-DAG: error: the option 'malterlib-actor-phase.IteratorMethod' in '{{.*}}' (line 8) is unknown: {{.*}} [clang-tidy-config]
// CHECK-DAG: error: the option 'malterlib-actor-phase.Functions' in '{{.*}}' (line 11) is unknown: {{.*}} [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMib::fg_Construct=bogus' of 'ConstructionFunctions' in '{{.*}}' (line 14) is malformed: the kind 'bogus' is none of class, template, pointee, alias:Name; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMib::fg_ConstructObject=template,x' of 'ConstructionFunctions' in '{{.*}}' (line 15) is malformed: the skip 'x' is not a number; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'fg_Make' of 'ConstructionFunctions' in '{{.*}}' (line 16) is malformed: a construction function is 'Name=kind[,skip]'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'TCOdd=strange' of 'OwnerTypes' in '{{.*}}' (line 19) is malformed: the kind 'strange' is none of shared, weak, unique, buffer, sharedbuffer, pointer; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'TCPlain' of 'OwnerTypes' in '{{.*}}' (line 20) is malformed: an owner is 'Type=kind'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMib::NContainer::TCLinkedList::f_Remove=a,reference' of 'EntryUnlinkingMethods' in '{{.*}}' (line 21) is malformed: the index 'a' is not a number; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'f_Unlink=0,pointer' of 'EntryUnlinkingMethods' in '{{.*}}' (line 21) is malformed: an unlinking function is 'Class::Name=Index,kind'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMib::NContainer::TCLinkedList::f_InsertAfter=0,value' of 'EntryUnlinkingMethods' in '{{.*}}' (line 21) is malformed: the kind 'value' is neither pointer nor reference; it is ignored [clang-tidy-config]
// Assignment 58 item 1: NodeStableContainers `Name[=kind[,index]]`.
// CHECK-DAG: error: the entry 'TCBag=bag' of 'NodeStableContainers' in '{{.*}}' (line 26) is malformed: the kind 'bag' is none of map, set, list; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'TCIndexed=set,first' of 'NodeStableContainers' in '{{.*}}' (line 27) is malformed: the index 'first' is not a number; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry '=list' of 'NodeStableContainers' in '{{.*}}' (line 28) is malformed: a container is 'Name' or 'Name=kind[,index]'; it is ignored [clang-tidy-config]
// Assignment 68 item 1: EntryGivingMethods `Class::Name`, EntryAddingMethods `Class::Name=kind[,index]`.
// CHECK-DAG: error: the entry 'f_FindEqual' of 'EntryGivingMethods' in '{{.*}}' (line 31) is malformed: an entry-giving function is 'Class::Name[=key]'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMine::TCMap::f_Find=entry' of 'EntryGivingMethods' in '{{.*}}' (line 31) is malformed: an entry-giving function is 'Class::Name[=key]'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMine::TCMap::f_Add' of 'EntryAddingMethods' in '{{.*}}' (line 32) is malformed: an adding function is 'Class::Name=kind[,index]'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMine::TCMap::f_Put=value' of 'EntryAddingMethods' in '{{.*}}' (line 32) is malformed: the kind 'value' is neither entry nor none; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'std::apply=x' of 'InPlaceCallees' in '{{.*}}' (line 34) is malformed: the index 'x' is not a number; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry '=1' of 'InPlaceCallees' in '{{.*}}' (line 34) is malformed: a function that runs a callable in place is 'Name[=Index[,Index]]'; it is ignored [clang-tidy-config]
// CHECK-DAG: error: the entry 'NMine::TCMap::f_Hinted=entry,x' of 'EntryAddingMethods' in '{{.*}}' (line 32) is malformed: the index 'x' is not a number; it is ignored [clang-tidy-config]
// CHECK-NOT: 'NMine::TCMap::f_Lookup'
// CHECK-NOT: 'NMine::TCMap::f_Good=none,1'
// CHECK-NOT: 'TCGood=map,2'
// CHECK-NOT: 'MoveFunctions'
// CHECK-NOT: 'malterlib-no-zero-bit-scan.Functions'
// CHECK-NOT: 'TCShared=shared'
// CHECK-NONE-NOT: error:
int g_I;
