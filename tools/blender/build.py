"""Builds ship models: blender --background --factory-startup --python-exit-code 1 --python tools/blender/build.py -- <ship>..."""
import importlib, os, sys, time
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
for ship in sys.argv[sys.argv.index("--") + 1:]:
    start = time.time()
    print("model:", ship)
    importlib.import_module(ship).build()
    print(f"  {time.time() - start:.1f} s")
