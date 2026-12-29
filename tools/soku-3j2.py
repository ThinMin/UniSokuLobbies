#!/usr/bin/env python3
"""Linux entry point for observed offline selections and repeat matches."""
import sys

sys.dont_write_bytecode = True
from sokutest.series import main

if __name__ == '__main__':
    sys.exit(main())
