"""#159: 2D donusum gizmosu (W/E/R, Snap, Undo/Redo, iptal, kilit/katman/arac/Shift/Alt, parent/prefab) ve Camera Bounds kabul testi."""
import sys

sys.dont_write_bytecode = True

from studio_ui_check import main


if __name__ == "__main__":
    sys.exit(main("gizmo"))
