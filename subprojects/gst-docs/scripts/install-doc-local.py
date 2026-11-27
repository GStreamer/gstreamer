#!/usr/bin/env python3
# Install the GStreamer devhelp book into the user's data directory.

import os
import shutil
import sys
from pathlib import Path

src = Path(sys.argv[1])
data_home = Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local' / 'share')
dest = data_home / 'devhelp' / 'books' / 'GStreamer'

if dest.is_symlink() or dest.is_file():
    dest.unlink()
elif dest.exists():
    shutil.rmtree(dest)
dest.parent.mkdir(parents=True, exist_ok=True)
shutil.copytree(src, dest)
print(f'Installed {src} to {dest}')
