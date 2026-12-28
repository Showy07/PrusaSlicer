"""Verify the packaged French catalogue with Python's independent GNU MO reader."""
import gettext
import io
import json
from pathlib import Path
import runpy

root = Path(__file__).resolve().parents[2]
tools = root / "tools" / "xl-sync"
original = (root / "resources/localization/fr/PrusaSlicer.mo").read_bytes()
strings = json.loads((tools / "fr.json").read_text(encoding="utf-8"))
merge = runpy.run_path(str(tools / "merge-fr.py"))["merge"]
result = merge(original, strings)
before = gettext.GNUTranslations(io.BytesIO(original))
after = gettext.GNUTranslations(io.BytesIO(result))
# Include plurals, contexts and metadata as well as ordinary strings.
assert before._catalog.items() <= after._catalog.items()
for key, value in strings.items():
    expected = before._catalog.get(key, value)
    assert after.gettext(key) == expected, key
assert merge(result, strings) == result
for invalid in (b"BAD!" + original[4:], original[:50]):
    try:
        merge(invalid, strings)
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid catalogue accepted")
print(f"{len(before._catalog)} French entries preserved, {len(strings)} XL messages checked")
