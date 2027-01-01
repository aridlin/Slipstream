"""Use Clang binary directives to keep exactly one copy of each resource in Wasm."""
from pathlib import Path
import os
import re

root = Path(os.environ["ROOT"])
for source in sorted((root / "src").glob("*.cpp")):
    for kind, name, filename in re.findall(r'^(INCLUDE_ASSET|MESH_DATA|STREAM)\((\w+), "([^"]+)"\);', source.read_text(), re.M):
        # runner.cpp embeds its optional web data under the C++ feature
        # guard. The regex also sees the disabled native import.
        if name == "runnerRig":
            continue
        base = "assets" if kind == "INCLUDE_ASSET" else "work/banks"
        if kind == "MESH_DATA":
            name += "_compressed"
        path = Path(base, filename)
        if not path.is_file():
            raise FileNotFoundError(path)
        print(f'extern "C" alignas(16) const unsigned char {name}[] = {{')
        print(f'#embed "{path.as_posix()}"')
        print('};')
        print(f'extern "C" const unsigned char *const {name}_end = {name} + sizeof({name});')
