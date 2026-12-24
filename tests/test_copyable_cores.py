"""Compile and link a plain C caller against each copied component in isolation."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CopyableCores(unittest.TestCase):
    def test_isolated_cmake_consumers(self):
        inventory = json.loads((ROOT / "catalog/native_inventory.json").read_text())
        names = {"t6w28", "mea8000", "namco_pcm", "okim6295", "mikey", "upd7759", "k007232", "ga20", "multipcm", "k053260", "k054539", "ymz280b", "x1_010", "mp2k_pcm"}
        records = {r["id"]: r for r in inventory["instruments"] if r["id"] in names}
        self.assertEqual(set(records), names)
        with tempfile.TemporaryDirectory() as temp:
            for name, record in records.items():
                with self.subTest(name=name):
                    project = Path(temp) / name
                    core = Path(record["sourceFiles"][0]).parent
                    shutil.copytree(ROOT / core, project / "component")
                    for path in record["licenseFiles"]:
                        self.assertTrue((project / "component" / Path(path).relative_to(core)).is_file())
                    header = Path("tetorica") / Path(record["publicHeader"]).name
                    # Refer to an exported function so that the linker loads the core.
                    symbol = {"okim6295": "okim6295_init", "mikey": "mikey_init", "upd7759": "upd7759_init", "k007232": "k007232_init", "ga20": "ga20_init", "multipcm": "multipcm_init", "namco_pcm": "namco_pcm_create", "mp2k_pcm": "mp2k_pcm_reverb_create"}.get(name, name + "_create")
                    (project / "main.c").write_text(
                        f'#include <{header.as_posix()}>\n'
                        f'void (*volatile entry)(void) = (void (*)(void)){symbol};\n'
                        'int main(void) { return entry == 0; }\n')
                    (project / "CMakeLists.txt").write_text(
                        'cmake_minimum_required(VERSION 3.20)\nproject(copy_test LANGUAGES C)\n'
                        'add_subdirectory(component)\nadd_executable(consumer main.c)\n'
                        f'target_link_libraries(consumer PRIVATE {record["cmakeAlias"]})\n')
                    for args in (["-S", ".", "-B", "build"], ["--build", "build"]):
                        subprocess.run(["cmake", *args], cwd=project, check=True, stdout=subprocess.DEVNULL)
