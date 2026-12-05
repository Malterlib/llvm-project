// UNSUPPORTED: system-windows
// RUN: rm -rf %t && mkdir -p %t
// RUN: %python %S/Inputs/default-summaries-units.py %t
// RUN: clang-tidy %t/a.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/b0.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/b1.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/b2.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/b3.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/c0.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/c1.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/c2.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: clang-tidy %t/c3.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' >> %t/alone.txt
// RUN: sort -u %t/alone.txt > %t/alone-sorted.txt
// RUN: clang-tidy %t/a.cpp %t/b0.cpp %t/a.cpp %t/b1.cpp %t/a.cpp %t/b2.cpp %t/a.cpp %t/b3.cpp %t/a.cpp %t/c0.cpp %t/a.cpp %t/c1.cpp %t/a.cpp %t/c2.cpp %t/a.cpp %t/c3.cpp %t/b0.cpp %t/c0.cpp %t/b1.cpp %t/c1.cpp '-checks=-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | grep 'warning:' | sort -u > %t/together.txt
// RUN: diff %t/alone-sorted.txt %t/together.txt
// RUN: grep -c 'warning:' %t/together.txt | FileCheck %s

// One process, twenty translation units (clang-tidy a.cpp b0.cpp ..., as clangd parses a file again and again on
// one thread). What a default hands to its use (`defaultSummary`) was kept by the default's address, cleared only
// when the address of the ASTContext changed: the context of a translation unit is often made at the address of
// the one before, so the summaries of the earlier one stayed, and a default made at the address of one of them got
// its summary, whose temporaries' expressions and types were the freed nodes of the earlier AST (on Linux the
// 19th unit crashed in destructorOf). The class answers of the cells pass (CClassMemo: simple aggregate, cell
// depth, runs code of its own) were kept the same way. Both are kept for the AST now (astIdentity), and every
// unit gives the same reports together as alone: a.cpp's 200 (each of its eight runs the same), and 200 of each
// of the eight others.

// CHECK: 1800
