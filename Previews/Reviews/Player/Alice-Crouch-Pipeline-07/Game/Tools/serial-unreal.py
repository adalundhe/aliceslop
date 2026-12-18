"""Serialize project builds, art tools and engine sessions on macOS."""
import fcntl
import os
import re
from pathlib import Path
import subprocess
import sys


def check_other_editors():
    # Launching through Epic or Finder doesn't take our advisory lock.
    # Read only process names. Never signal someone else's editor.
    try:
        names = subprocess.check_output(
            ["/bin/ps", "-Ac", "-o", "comm="], text=True, errors="replace"
        ).splitlines()
    except (OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit("Could not check for other Unreal processes. No job started.") from exc
    editors = {"UnrealEditor", "UnrealEditor-Cmd", "UnrealBuildTool"}
    active = sorted({name.strip() for name in names} & editors)
    if active:
        raise SystemExit("Project job not started. Already running: " + ", ".join(active))


def check_memory():
    # Optional conservative guard for long capture sessions on a shared Mac.
    # Count only free pages, excluding caches and unused swap.
    minimum = int(os.environ.get('ORRA_FREE_GIB', 0))
    if minimum <= 0:
        return
    vm = subprocess.check_output(['/usr/bin/vm_stat'], text=True)
    pages = int(re.search(r'Pages free:\s+(\d+)', vm)[1])
    size = int(re.search(r'page size of (\d+) bytes', vm)[1])
    available = pages*size / (1 << 30)
    print(f'Project memory check. {available:.1f} GiB free physical RAM', flush=True)
    if available < minimum:
        raise SystemExit(f'Project job not started. Need {minimum} GiB free.')


# Keep the descriptor over exec, including when the launcher invokes the
# build script. The kernel releases it on exit, even after interruption.
lock = Path(__file__).resolve().parents[1] / 'AliceSlop/Saved/UnrealJob.lock'
lock.parent.mkdir(parents=True, exist_ok=True)
with lock.open('a') as job:
    if 'ORRA_JOB_FD' in os.environ:
        inherited = int(os.environ['ORRA_JOB_FD'])
        if not os.path.samestat(os.fstat(inherited), lock.stat()):
            raise RuntimeError('Lost the shared project lock')
        fd = inherited
    else:
        fd = job.fileno()
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        print('Waiting for the current project job to finish.', file=sys.stderr, flush=True)
        fcntl.flock(fd, fcntl.LOCK_EX)
    if sys.platform == 'darwin':
        check_other_editors()
        check_memory()
    os.set_inheritable(fd, True)
    os.environ['ORRA_JOB_FD'] = str(fd)
    os.execvp(sys.argv[1], sys.argv[1:])
