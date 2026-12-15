# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path as P
import re,struct,collections,hashlib,subprocess
import os
sdk=P(r'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64')
def dump(b):
 P('shader.bin').write_bytes(b)
 return subprocess.check_output([sdk/'dxc.exe','-dumpbin','shader.bin']).decode()
