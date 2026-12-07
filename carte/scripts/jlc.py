# Lance la CLI du plugin JLCImport hors de KiCad, sans enregistrer le plugin pcbnew
import sys, importlib.util, runpy, os
sys.modules['pcbnew'] = None  # force ImportError -> pas de register()
D = os.path.expanduser(r"~\Documents\KiCad\10.0\3rdparty\plugins\com_github_jvanderberg_kicad-jlcimport")
spec = importlib.util.spec_from_file_location("kicad_jlcimport", os.path.join(D, "__init__.py"), submodule_search_locations=[D])
m = importlib.util.module_from_spec(spec); sys.modules["kicad_jlcimport"] = m; spec.loader.exec_module(m)
sys.argv = ["jlcimport"] + sys.argv[1:]
runpy.run_module("kicad_jlcimport.cli", run_name="__main__")
