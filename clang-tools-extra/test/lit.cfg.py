# -*- Python -*-

import os
import shlex

import lit.formats

from lit.llvm import llvm_config

# Configuration file for the 'lit' test runner.

# name: The name of this test suite.
config.name = "Clang Tools"

# testFormat: The test format to use to interpret tests.
# We prefer the lit internal shell which provides a better user experience on
# failures and is faster unless the user explicitly disables it with
# LIT_USE_INTERNAL_SHELL=0 env var.
use_lit_shell = True
lit_shell_env = os.environ.get("LIT_USE_INTERNAL_SHELL")
if lit_shell_env:
    use_lit_shell = lit.util.pythonize_bool(lit_shell_env)

config.test_format = lit.formats.ShTest(not use_lit_shell)

# suffixes: A list of file extensions to treat as test files.
config.suffixes = [
    ".c",
    ".cpp",
    ".cppm",
    ".hpp",
    ".m",
    ".mm",
    ".cu",
    ".ll",
    ".cl",
    ".s",
    ".modularize",
    ".module-map-checker",
    ".test",
]

# Test-time dependencies located in directories called 'Inputs' are excluded
# from test suites; there won't be any lit tests within them.
config.excludes = ["Inputs"]

# test_source_root: The root path where tests are located.
config.test_source_root = os.path.dirname(__file__)

# test_exec_root: The root path where tests should be run.
config.test_exec_root = os.path.join(config.clang_tools_binary_dir, "test")

# Set up clang for use in tests. Makes %clang substitution available.
llvm_config.use_clang()

# Whether LLVM is built with assertions, for tests of what clang asserts on.
llvm_config.feature_config([("--assertion-mode", {"ON": "asserts"})])

if config.clang_tidy_staticanalyzer:
    config.available_features.add("static-analyzer")
if config.clang_tidy_custom_check:
    config.available_features.add("custom-check")
python_exec = shlex.quote(config.python_executable)
config.substitutions.append(("%python", python_exec))
check_clang_tidy = os.path.join(
    config.test_source_root, "clang-tidy", "check_clang_tidy.py"
)
# `--param clang_tidy_check_options='key: value, ...'` adds check options to the
# --config of every %check_clang_tidy RUN line (a key the line names keeps its
# value): to run the suite with another value of an option.
check_clang_tidy_options = lit_config.params.get("clang_tidy_check_options", "")
if check_clang_tidy_options:
    check_clang_tidy += " -extra-check-options=" + shlex.quote(check_clang_tidy_options)
config.substitutions.append(
    ("%check_clang_tidy", "%s %s" % (python_exec, check_clang_tidy))
)
clang_tidy_diff = os.path.join(
    config.test_source_root, "..", "clang-tidy", "tool", "clang-tidy-diff.py"
)
config.substitutions.append(
    ("%clang_tidy_diff", "%s %s" % (python_exec, clang_tidy_diff))
)
run_clang_tidy = os.path.join(
    config.test_source_root, "..", "clang-tidy", "tool", "run-clang-tidy.py"
)
config.substitutions.append(
    ("%run_clang_tidy", "%s %s" % (python_exec, run_clang_tidy))
)
clang_tidy_headers = os.path.join(
    config.test_source_root, "clang-tidy", "checkers", "Inputs", "Headers"
)
config.substitutions.append(("%clang_tidy_headers", clang_tidy_headers))

# Plugins (loadable modules)
if config.has_plugins and config.llvm_plugin_ext:
    config.available_features.add("plugins")

# The plugin that runs the Malterlib checks in clang
if config.has_malterlib_plugin:
    config.available_features.add("malterlib-plugin")

# It is not realistically possible to account for all options that could
# possibly be present in system and user configuration files, so disable
# default configs for the test runs.
config.environment["CLANG_NO_DEFAULT_CONFIG"] = "1"
