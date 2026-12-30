"""Exercise the browser's CSV converter with the same PSR fixtures as Windows."""
import json
import pathlib
import shutil
import subprocess
import unittest
import csv
import io
from test_pi_csv_export import row, exp

class BrowserCsvTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "Node.js unavailable; optional browser conversion test")
    def test_csv_matches_windows(self):
        script = (pathlib.Path(__file__).resolve().parents[1] / "circle-app/web_page.h").read_text().split("<script>", 1)[1].split("</script>", 1)[0]
        subprocess.run(["node", "--check", "-"], input=script, text=True, check=True)
        converter = script[script.index("const csvHeader="):script.index("async function download(")]
        valid = row(exp.MIN_EPOCH)
        corrupt = bytearray(valid)
        corrupt[24] ^= 1
        day = exp.MIN_EPOCH // exp.DAY_MS
        machine = "1" * 32
        js = converter + "\nconst b=Uint8Array.from(" + json.dumps(list(valid + corrupt)) + ");console.log(JSON.stringify(convertCsv(b.buffer," + json.dumps(machine) + "," + str(day) + ")));"
        out = json.loads(subprocess.check_output(["node", "-"], input=js, text=True))
        self.assertEqual((out["good"], out["bad"]), (1, 1))
        decoded = list(csv.reader(io.StringIO("".join(out["parts"]))))
        self.assertEqual(decoded[0], exp.HEADER)
        self.assertEqual(decoded[1], [str(v) for v in exp.decode(bytes(valid), machine, day)])

if __name__ == "__main__":
    unittest.main()
