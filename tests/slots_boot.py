"""Cold start the private client with distinct disposable SDL profile roots."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path("work").resolve(strict=True)
with tempfile.TemporaryDirectory(prefix="cold-slots-",dir=root) as profile:
    env = dict(os.environ, HOME=profile, XDG_DATA_HOME=profile, XDG_CONFIG_HOME=profile,
               XDG_CACHE_HOME=profile, TMPDIR=profile, SDL_AUDIODRIVER="dummy",
               SDL_VIDEODRIVER="offscreen", SLIPSTREAM_DISABLE_UPDATES="1",
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0xffff/0xffff")
    env.pop("SLIPSTREAM_LAN_ROOM",None)
    def saves():
        return {p:p.read_bytes() for pattern in ("bko*.save","campaign-slot*.txt")
                for p in Path(profile).rglob(pattern)}
    for stage in ("start","load"):
        for kind in ("story","standalone","preview"):
            subprocess.run([root/"slots",kind,stage],check=True,env=env)
        if stage=="start":
            initial=saves()
            assert len([p for p in initial if p.suffix==".save"])==3
        else:
            assert initial==saves()
    print("PASS three independent profiles over six processes, no resume writes")
