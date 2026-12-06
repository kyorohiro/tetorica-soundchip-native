"""Ensure component credits remain discoverable when copying vendor directories."""
from pathlib import Path
import re
import unittest

VENDOR = Path(__file__).resolve().parents[1] / "vendor"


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
                record = component / match[1]
                self.assertTrue(record.is_file(), record)
                # A record may link to a second file in the same copied directory.
                notes = [record, *component.glob("*UPSTREAM*.md"), *component.glob("*NOTICE*")]
                self.assertTrue(any("https://" in path.read_text() for path in notes if path.is_file()),
                                "Include a source URL in the component's documentation")
