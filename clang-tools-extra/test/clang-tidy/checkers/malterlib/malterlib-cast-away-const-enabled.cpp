// The check is off unless enabled: the framework's .clang-tidy files enable
// malterlib-*, and the option `malterlib-cast-away-const.Enabled` (the
// configuration or the Malterlib options file) turns it on.
// RUN: clang-tidy %s '-checks=-*,malterlib-cast-away-const' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 2>&1 | not grep "warning:"
// RUN: clang-tidy %s '-checks=-*,malterlib-cast-away-const' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: false}}" -- -std=c++23 2>&1 | not grep "warning:"
// RUN: clang-tidy %s '-checks=-*,malterlib-cast-away-const' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -std=c++23 2>&1 | FileCheck %s
// RUN: echo "malterlib-cast-away-const.Enabled: true" > %t.yaml
// RUN: clang-tidy %s '-checks=-*,malterlib-cast-away-const' -config="{CheckOptions: {malterlib.OptionsFile: '%t.yaml'}}" -- -std=c++23 2>&1 | FileCheck %s
// RUN: clang-tidy %s '-checks=-*,malterlib-cast-away-const' -config="{CheckOptions: {malterlib.OptionsFile: '%t.yaml', malterlib-cast-away-const.Enabled: false}}" -- -std=c++23 2>&1 | not grep "warning:"

void fg_Write(int const *_p)
{
	*const_cast<int *>(_p) = 1;
// CHECK: :[[@LINE-1]]:3: warning: {{.*}}[malterlib-cast-away-const]
}
