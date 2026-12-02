#!/bin/bash
# Thin Cursor adapter. Project hook; calls the shared guard.
exec python3 "$HOME/dev/standards/hooks/guard.py" --format cursor
