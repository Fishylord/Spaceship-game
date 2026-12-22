"""Builds ship models: blender --background --factory-startup --python-exit-code 1 --python tools/blender/build.py -- <ship>...
Each ship is a folder in data/ships. Its model comes from its own model.py, or from a file made elsewhere (source.glb and others)."""
import importlib.util, os, sys, time
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shape import SHIPS
for ship in sys.argv[sys.argv.index("--") + 1:]:
    start = time.time()
    print("model:", ship)
    recipe = os.path.join(SHIPS, ship, "model.py")
    if os.path.exists(recipe):
        spec = importlib.util.spec_from_file_location("model_" + ship, recipe)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module.build()
    else:
        import foreign
        foreign.build(ship)
    print(f"  {time.time() - start:.1f} s")
