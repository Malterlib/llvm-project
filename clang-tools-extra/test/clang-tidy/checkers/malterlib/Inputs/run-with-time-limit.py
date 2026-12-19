# Runs a command and fails it when it takes longer than Seconds of wall
# time: `ulimit -t` doesn't stop clang-tidy, whose signal handlers take
# SIGXCPU. Usage: run-with-time-limit.py Seconds command arguments...
import subprocess
import sys

Seconds = float(sys.argv[1])
try:
    Done = subprocess.run(sys.argv[2:], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=Seconds)
except subprocess.TimeoutExpired:
    print('run-with-time-limit: more than %g seconds' % Seconds)
    sys.exit(124)
sys.stdout.write(Done.stdout.decode(errors='replace'))
sys.exit(Done.returncode)
