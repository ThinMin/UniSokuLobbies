#!/usr/bin/env python3
"""Run one manual-start, offline AI duel on Linux with Wine."""
import sys

sys.dont_write_bytecode = True
from sokutest.duel import main

if __name__ == '__main__':
    sys.exit(main())
