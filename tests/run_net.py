#!/usr/bin/env python3
"""Runs the parts of tests/net.cpp at the same time, against a stand-in server started for them: python3 -I tests/run_net.py <program>"""
import os, subprocess, sys
mock = subprocess.Popen([sys.executable, '-I', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mock_lichess.py')], stdout=subprocess.PIPE, text=True)
try:
    env = dict(os.environ, APP_TEST_API=f'http://127.0.0.1:{mock.stdout.readline().strip()}')
    parts = {p: subprocess.Popen([sys.argv[1], p], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) for p in ('requests', 'ends', 'quiet', 'silent', 'again', 'refused', 'held')}
    bad = 0
    for p, r in parts.items():
        out, err = r.communicate(timeout=60)
        print(out, end='')
        if r.returncode: print(p, 'ended with', r.returncode, err); bad = 1
finally: mock.kill()
sys.exit(bad)
