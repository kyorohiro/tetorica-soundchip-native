"""Ensure component credits remain discoverable when copying vendor directories."""
from pathlib import Path
import re
import unittest

VENDOR = Path(__file__).resolve().parents[1] / "cores"


class VendorCredits(unittest.TestCase):
    def test_index_links_to_local_source_records(self):
        index = (VENDOR / "README.md").read_text()
        for component in VENDOR.iterdir():
            if not component.is_dir():
                continue
            with self.subTest(component=component.name):
                match = re.search(r"\[" + re.escape(component.name) + r"\]\("
                                  + re.escape(component.name) + r"/([^/)]+)\)", index)
                self.assertIsNotNone(match, "Add this component to the origins and credits index")
                row = next(line for line in index.splitlines() if match[0] in line)
                license_names = [path.name for path in component.glob("LICENSE*")]
                self.assertTrue(any(f"({component.name}/{name})" in row
                                    for name in [*license_names, "COPYING"]),
                                "Link the bundled license beside the source credits")
                for notice in [*component.glob("NOTICE*"), *component.glob("LICENSE-*")]:
                    self.assertIn(f"({component.name}/{notice.name})", row)
                record = component / match[1]
                self.assertTrue(record.is_file(), record)
                # A record may link to a second file in the same copied directory.
                notes = [record, *component.glob("*UPSTREAM*.md"), *component.glob("*NOTICE*")]
                self.assertTrue(any("https://" in path.read_text() for path in notes if path.is_file()),
                                "Include a source URL in the component's documentation")

    def test_native_imports_link_to_files_at_immutable_revisions(self):
        import json
        sources = json.loads((VENDOR.parent / "bindings/native/imported/SOURCES.json").read_text())
        for entry in sources["entries"]:
            with self.subTest(path=entry["file"]):
                repo = entry.get("originRepository", sources["originRepository"])
                path = entry["origin"].removeprefix(f"w/{repo}/")
                rev = entry.get("originCommit", "[a-f0-9]{40}")
                self.assertRegex(entry["sourceUrl"],
                                 rf"^https://github\.com/kyorohiro/{re.escape(repo)}/blob/{rev}/{re.escape(path)}$")

    def test_relative_links_in_component_docs_and_fixture_index(self):
        index = VENDOR.parent / "tests/reference/README.md"
        for directory in index.parent.iterdir():
            if directory.is_dir():
                self.assertIn(f"]({directory.name}/)", index.read_text())
        root = VENDOR.parent
        for record in [index, root / "README.md", root / "bindings/native/README.md", root / "bindings/wasm/README.md", VENDOR / "README.md", *VENDOR.glob("*/*.md")]:
            for link in re.findall(r"\]\(([^ )]+)\)", record.read_text()):
                if link.startswith(("#", "https:", "http:", "mailto:")):
                    continue
                with self.subTest(record=record, link=link):
                    self.assertTrue((record.parent / link.split("#")[0]).exists())
