"""Replacing and removing files, the way each system needs it. learner.py uses it and need not know the system."""
import os
import sys

if sys.platform == "win32":
    import time

    def patiently(change, *files):
        """Windows refuses to change a file while Boron reads it, which takes a moment at most."""
        for _ in range(40):
            try:
                return change(*files)
            except PermissionError:
                time.sleep(0.025)
        return change(*files)

    def replace(new, old):
        patiently(os.replace, new, old)

    def remove(file):
        patiently(os.remove, file)

else:
    replace = os.replace
    remove = os.remove
