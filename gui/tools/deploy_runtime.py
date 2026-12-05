#!/usr/bin/env python3
"""Complete a windeployqt directory with recursively imported MSYS2 runtime DLLs."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess


def complete(bundle, runtime, system):
    available = {p.name.casefold(): p for p in runtime.glob('*.dll')}
    system_names = {p.name.casefold() for p in system.iterdir()}
    queue = list(bundle.rglob('*.dll')) + list(bundle.glob('*.exe'))
    seen, missing, copied = set(), set(), []
    while queue:
        path = queue.pop()
        if path.name.casefold() in seen:
            continue
        seen.add(path.name.casefold())
        details = subprocess.check_output(['objdump', '-p', str(path)], text=True)
        for name in re.findall(r'DLL Name: (\S+)', details):
            key = name.casefold()
            if key in seen:
                continue
            destination = bundle / name
            if key in available:
                if not destination.exists():
                    shutil.copy2(available[key], destination)
                    copied.append(name)
                queue.append(destination)
            elif key not in system_names and not key.startswith(('api-ms-', 'ext-ms-')):
                missing.add(name)
    if missing:
        raise RuntimeError('Unresolved runtime DLLs: ' + ', '.join(sorted(missing)))
    print(f'Runtime closure complete: {len(copied)} additional DLLs copied.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bundle', type=Path)
    parser.add_argument('--runtime', type=Path, required=True)
    parser.add_argument('--system', type=Path, required=True)
    arguments = parser.parse_args()
    complete(arguments.bundle, arguments.runtime, arguments.system)
