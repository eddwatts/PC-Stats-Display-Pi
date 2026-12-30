import csv
import pathlib
import struct
import sys
import tempfile
import unittest
import zlib
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
import export_pi_csv as exp

def row(utc,kind=0):
    data=bytearray(100);data[:4]=b"PSR4"
    struct.pack_into("<QII8H",data,4,utc,1000,42,600,123,300,50,500,100,0,0)
    data[36:40]=bytes([63 if kind==0 else 0,0,kind,1 if utc else 0])
    data[40:48]=bytes.fromhex("0123456789abcdef")
    struct.pack_into("<II",data,48,100,50)
    data[56]=3 if kind==0 else 0
    data[60:63]=b"Lab"
    struct.pack_into("<I",data,96,zlib.crc32(data[:96])&0xffffffff)
    return data

class CsvTest(unittest.TestCase):
    def test_valid_and_partial(self):
        with tempfile.TemporaryDirectory() as folder:
            base=pathlib.Path(folder);sd=base/"sd";host=sd/"pcstats-log"/("1"*32)
            host.mkdir(parents=True);day=exp.MIN_EPOCH//exp.DAY_MS
            (host/f"D{day:07}.psr").write_bytes(row(exp.MIN_EPOCH)+b"Torn")
            (host/"undated.psr").write_bytes(row(0,1))
            out=base/"csv"
            self.assertEqual(exp.export(sd,out),2)
            with next(out.glob("*.csv")).open(newline="") as f: rows=list(csv.DictReader(f))
            self.assertEqual(len(rows),2)
            self.assertEqual(rows[0]["cpu_temp_c"],"60.0")
            self.assertEqual(rows[0]["cpu_load_pct"],"12.3")
            self.assertEqual(rows[0]["cable1_temp_c"],"")
            self.assertEqual(rows[1]["event"],"telemetry_lost")
            self.assertEqual(rows[1]["utc_epoch_ms"],"")
            self.assertEqual(rows[1]["cpu_temp_c"],"")
            self.assertEqual((host/f"D{day:07}.psr").stat().st_size,104)
    def test_invalid(self):
        data=row(exp.MIN_EPOCH);data[25]^=1
        with self.assertRaises(ValueError):exp.decode(data,"1"*32,exp.MIN_EPOCH//exp.DAY_MS)

if __name__=="__main__":unittest.main()
