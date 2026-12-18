"""Run a signed Foundry Maya driver in standalone without the MtoA GUI badge.

MtoA 2027 asks for a Qt network event loop during renderer registration,
including for offline processes. Do not affect a desktop Maya process,
licensing, plugin versions, rendering, scene content or installed code.
"""
from importlib.machinery import PathFinder
from pathlib import Path
import runpy
import sys

menu = "mtoa.ui.arnoldmenu"
register = "mtoa.cmds.registerArnoldRenderer"


class MenuLoader:
    def __init__(self, original):
        self.original = original

    def create_module(self, spec):
        return self.original.create_module(spec)

    def exec_module(self, module):
        self.original.exec_module(module)
        from maya import cmds
        if not cmds.about(batch=True):
            raise RuntimeError("Batch launcher in interactive session")
        actual = getattr(module, "updateAvailable", None)
        if actual is None:
            return

        def no_badge():
            if not cmds.about(batch=True):
                return actual()
            print("MtoA standalone, omitted GUI update badge", flush=True)
            return False, None

        # This import is shared with the registration callback. Keep both
        # symbols available for restoration on either exit path.
        changes.append((actual, no_badge))
        module.updateAvailable = no_badge


class StandaloneMenu:
    def find_spec(self, fullname, path=None, target=None):
        if fullname != menu:
            return None
        spec = PathFinder.find_spec(fullname, path, target)
        if spec is not None and spec.loader is not None:
            spec.loader = MenuLoader(spec.loader)
        return spec


if __name__ == "__main__":
    if Path(sys.executable).name != "mayapy" or menu in sys.modules:
        raise RuntimeError("Use a fresh mayapy batch process")
    if sys.argv[1:2] == ["-B"]:
        del sys.argv[1]
    sys.argv.pop(0)
    script = Path(sys.argv[0]).resolve(strict=True)
    sys.path.insert(0, str(script.parent))
    changes = []
    hook = StandaloneMenu()
    sys.meta_path.insert(0, hook)
    try:
        runpy.run_path(str(script), run_name="__main__")
    finally:
        if hook in sys.meta_path:
            sys.meta_path.remove(hook)
        for current, temporary in reversed(changes):
            for name in (menu, register):
                loaded = sys.modules.get(name)
                if loaded is not None and getattr(loaded, "updateAvailable", None) is temporary:
                    loaded.updateAvailable = current
