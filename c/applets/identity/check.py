#!/usr/bin/env python3
from pathlib import Path
import hashlib
b=Path('identity48_applet.bin').read_bytes()
assert len(b)==629, len(b)
h=hashlib.sha256(b).hexdigest(); assert h=='466f0ad659941051578d7e5cb597acb05b455d382f6517e00b4c989254c399b0',h
print(f'OK size={len(b)} sha256={h}')
